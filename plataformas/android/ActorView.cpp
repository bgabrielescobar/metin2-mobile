#include "ActorView.h"
#include <EGL/egl.h>
#include <algorithm>
#include <set>
#include <stdexcept>

namespace {
bool Key(const std::string& name){
    return !name.empty()&&name.size()<=64&&name.front()>='a'&&name.front()<='z'&&
        std::all_of(name.begin(),name.end(),[](unsigned char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_';});
}
void Need(bool okay,const char* message){if(!okay)throw std::runtime_error(message);}
}
struct ActorView::Impl {
    struct ResidentModel {
        std::unique_ptr<CharacterView> view;
        std::uint64_t lastDraw=0;
        std::uint64_t lastDrawFrame=0;
    };
    // Keep the linked shader across model evictions for this view's GL lifetime.
    std::shared_ptr<const CharacterView::Program> program;
    std::map<std::string,ResidentModel> models;
    std::weak_ptr<Reservation> pendingReservation;
    std::uint64_t drawOrder=0;
    std::uint64_t frame=1;
    ActorViewStats stats;
    m2::world::FogEnvironment fog;
    m2::world::TerrainShadowLight light;bool lightingReady=false;
    std::size_t budget;
    explicit Impl(std::size_t value):budget(std::min(value,DefaultGpuBudget)){}
    void RecordDraw(ResidentModel& model){model.lastDraw=++drawOrder;model.lastDrawFrame=frame;}
    using ModelIterator=decltype(models.begin());
    void Evict(ModelIterator it){
        const auto& gpu=it->second.view->Stats();
        const auto released=gpu.poseBytes+gpu.textureBytes+gpu.geometryBytes;
        --stats.models;
        ++stats.evictions;
        stats.evictedBytes+=released;
        stats.animations-=gpu.animations;
        stats.poseBytes-=gpu.poseBytes;
        stats.textureBytes-=gpu.textureBytes;
        stats.geometryBytes-=gpu.geometryBytes;
        stats.totalBytes-=released;
        stats.clips.erase(it->first);
        models.erase(it);
    }
};
ActorView::ActorView(std::size_t gpuBudget):impl_(new Impl(gpuBudget)){}
ActorView::~ActorView()=default;
bool ActorView::HasModel(const std::string& key)const{
    const auto found=impl_->models.find(key);return found!=impl_->models.end()&&found->second.view->Ready();
}
bool ActorView::HasAnimation(const std::string& key,const std::string& clip)const{
    const auto found=impl_->models.find(key);return found!=impl_->models.end()&&found->second.view->HasAnimation(clip);
}
bool ActorView::CanAddModel(const std::string& key,std::string& error,const std::set<std::string>* keep,bool* retryable)const{
    const auto& a=*impl_;
    error.clear();
    if(retryable)*retryable=false;
    Need(Key(key)&&a.models.find(key)==a.models.end()&&(keep||a.models.size()<MaxResidentModels),
         "Nombre o cantidad de modelos de actor inválidos.");
    if(!a.pendingReservation.expired()){
        if(retryable)*retryable=true;
        error="Hay una subida parcial reservando espacio en esta caché.";
        return false;
    }
    if(eglGetCurrentContext()==EGL_NO_CONTEXT){
        if(retryable)*retryable=true;
        error="No hay contexto gráfico para cargar el actor.";
        return false;
    }
    Need(a.lightingReady,"Falta la luz Character original del actor.");
    return true;
}
bool ActorView::AddModel(const std::string& key,const Clips& clips,const TextureReader& reader,std::string& error,std::uint64_t expectedBytes,
                         const std::vector<bool>& cutouts,const std::set<std::string>* keep,bool* retryable){
    try{
        if(!CanAddModel(key,error,keep,retryable))return false;
        const auto occupied=keep?0:impl_->stats.totalBytes;
        Need(expectedBytes<=impl_->budget,"El tamaño declarado del actor excede el presupuesto GPU.");
        Need(occupied<=impl_->budget,"Los modelos de actores exceden el presupuesto GPU.");
        PreparedModel prepared;
        if(!PrepareModelData(clips,reader,prepared,error,expectedBytes,impl_->budget-occupied,cutouts))return false;
        return UploadModel(key,clips,prepared,error,cutouts,keep,retryable);
    }catch(const std::exception& cause){error=cause.what();return false;}
}
bool ActorView::PrepareModel(Clips&& clips,const TextureReader& reader,PreparedModel& output,
                             std::string& error,std::uint64_t expectedBytes,const std::atomic_bool& cancelled,
                             std::uint64_t budget,const std::vector<bool>& cutouts){
    error.clear();
    try{
        PreparedModel prepared;
        if(!PrepareModelData(clips,reader,prepared,error,expectedBytes,std::min<std::uint64_t>(budget,DefaultGpuBudget),cutouts,&cancelled))return false;
        // Every clip uses idle's validated geometry. Keep only its pose stream.
        for(auto& [name,data]:clips){
            if(name=="idle")continue;
            std::vector<m2::model::TexCoord>{}.swap(data.texCoords);
            std::vector<std::uint32_t>{}.swap(data.indices);
            std::vector<m2::model::MaterialRange>{}.swap(data.materials);
        }
        prepared.clips=std::move(clips);
        output=std::move(prepared);
        return true;
    }catch(const std::exception& cause){error=cause.what();return false;}
}
bool ActorView::PrepareModelData(const Clips& clips,const TextureReader& reader,PreparedModel& prepared,
                                 std::string& error,std::uint64_t expectedBytes,std::uint64_t budget,
                                 const std::vector<bool>& cutouts,const std::atomic_bool* cancelled){
    const auto stopping=[cancelled]{return cancelled&&cancelled->load(std::memory_order_relaxed);};
    if(stopping())return false;
    Need(!clips.empty()&&clips.size()<=m2::model::AnimationSet::MaxClips,"Cantidad de animaciones de actor inválida.");
    const auto idleClip=std::find_if(clips.begin(),clips.end(),[](const auto& clip){return clip.first=="idle";});
    Need(idleClip!=clips.end(),"El actor necesita su reposo original.");
    const auto& idle=idleClip->second;
    prepared.idleIndex=static_cast<std::size_t>(idleClip-clips.begin());
    Need(cutouts.empty()||cutouts.size()==idle.materials.size(),"Opacidad de material incompatible.");
    if(!prepared.animations.Reset(idle,error,cancelled))return false;
    for(const auto& [name,data]:clips){
        if(stopping())return false;
        Need(prepared.counters.emplace(name,ActorClipDrawStats{}).second,"Animación de actor duplicada.");
        if(name!="idle"&&!prepared.animations.Add(name,data,error,cancelled))return false;
    }
    prepared.geometry=idle.texCoords.size()*sizeof(m2::model::TexCoord)+idle.indices.size()*sizeof(std::uint32_t);
    const auto meshBytes=prepared.geometry+prepared.animations.PoseBytes();
    const auto limit=expectedBytes?std::min(budget,expectedBytes):budget;
    Need(meshBytes<=limit,"Los modelos de actores exceden el presupuesto GPU.");
    const auto remaining=limit-meshBytes;
    std::uint64_t encodedBytes=0;
    std::set<std::string> measured;
    for(const auto& material:idle.materials)if(measured.insert(material.texture).second){
        if(stopping())return false;
        const auto available=static_cast<std::size_t>(remaining-prepared.textures);
        std::size_t imageBytes=4;
        if(!material.texture.empty()){
            Need(bool(reader),"No hay lector de texturas de actor.");
            std::vector<std::uint8_t> bytes;
            if(!reader(material.texture,bytes,error)){if(error.empty())error="No se pudo leer la textura original del actor.";return false;}
            Need(bytes.size()<=MaxTextureBytes&&encodedBytes+bytes.size()<=DefaultGpuBudget,"Datos de texturas de actor demasiado grandes.");
            encodedBytes+=bytes.size();
            m2::assets::DecodedTexture image;
            if(!m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error,std::min(MaxTextureBytes,available),cancelled))return false;
            imageBytes=image.rgba.size();
            prepared.images.emplace(material.texture,std::move(image));
        }
        Need(imageBytes<=available,"Las texturas de actores exceden el presupuesto GPU.");
        prepared.textures+=imageBytes;
    }
    Need(!expectedBytes||expectedBytes==meshBytes+prepared.textures,"Tamaño gráfico del modelo distinto del catálogo.");
    return !stopping();
}
bool ActorView::AddPreparedModel(const std::string& key,PreparedModel prepared,std::string& error,
                                 const std::set<std::string>& keep,bool* retryable,const std::vector<bool>& cutouts){
    try{
        if(!CanAddModel(key,error,&keep,retryable))return false;
        Need(!prepared.clips.empty(),"No hay datos preparados del actor.");
        Need(prepared.geometry+prepared.animations.PoseBytes()+prepared.textures<=impl_->budget,
             "El tamaño del actor excede el presupuesto GPU.");
        return UploadModel(key,prepared.clips,prepared,error,cutouts,&keep,retryable);
    }catch(const std::exception& cause){error=cause.what();return false;}
}
std::uint64_t ActorView::AvailableModelBytes(const std::set<std::string>& keep)const{
    const auto& a=*impl_;
    if(keep.size()>=MaxResidentModels||!a.pendingReservation.expired())return 0;
    std::uint64_t protectedBytes=0;
    for(const auto& key:keep){
        const auto found=a.models.find(key);
        if(found==a.models.end())continue;
        const auto& stats=found->second.view->Stats();
        protectedBytes+=stats.geometryBytes+stats.poseBytes+stats.textureBytes;
    }
    return a.budget-protectedBytes;
}
bool ActorView::UploadModel(const std::string& key,const Clips& clips,PreparedModel& prepared,std::string& error,
                            const std::vector<bool>& cutouts,const std::set<std::string>* keep,bool* retryable){
    const auto poseBytes=prepared.PoseBytes();
    auto view=UploadModelResources(clips,prepared,error,cutouts,keep,retryable,false);
    if(!view)return false;
    PublishModel(key,std::move(view),prepared,poseBytes);
    return true;
}
std::unique_ptr<CharacterView> ActorView::UploadModelResources(const Clips& clips,PreparedModel& prepared,
    std::string& error,const std::vector<bool>& cutouts,const std::set<std::string>* keep,bool* retryable,bool deferResources){
    auto& a=*impl_;
    const auto cached=[&images=prepared.images](const std::string& name,m2::assets::DecodedTexture& image,std::string& failure){
        const auto found=images.find(name);
        if(found==images.end()){failure="Textura de actor fuera del catálogo validado.";return false;}
        image=std::move(found->second);
        images.erase(found);
        return true;
    };
    auto candidate=std::make_unique<CharacterView>();
    if(keep&&!MakeRoom(prepared.geometry+prepared.PoseBytes()+prepared.textures,*keep)){
        if(retryable)*retryable=true;
        error="No hay espacio gráfico para este modelo de actor.";
        return {};
    }
    if(!candidate->LoadDecoded(clips[prepared.idleIndex].second,cached,error,cutouts,
                               std::move(prepared.animations),clips,&a.program,deferResources))return {};
    Need(candidate->SetLighting(a.light),"Falta la luz Character original del actor.");
    return candidate;
}
void ActorView::PublishModel(const std::string& key,std::unique_ptr<CharacterView> candidate,PreparedModel& prepared,
                             std::size_t poses){
    auto& a=*impl_;
    const auto geometry=prepared.geometry,textures=prepared.textures;
    const auto clipCount=prepared.counters.size();
    const auto& gpu=candidate->Stats();
    Need(candidate->Ready()&&gpu.poseBytes==poses&&gpu.textureBytes==textures&&gpu.geometryBytes==geometry,
         "Los datos GPU del actor no coinciden con el presupuesto validado.");
    const auto model=a.models.emplace(key,Impl::ResidentModel{std::move(candidate)});
    Need(model.second,"Modelo de actor duplicado al publicar.");
    try{
        Need(a.stats.clips.emplace(key,std::move(prepared.counters)).second,"Contadores de actor duplicados.");
    }catch(...){
        a.models.erase(model.first);
        throw;
    }
    ++a.stats.models;
    a.stats.animations+=std::uint32_t(clipCount);
    a.stats.poseBytes+=poses;
    a.stats.textureBytes+=textures;
    a.stats.geometryBytes+=geometry;
    a.stats.totalBytes+=poses+textures+geometry;
}
std::unique_ptr<ActorView::PendingUpload> ActorView::BeginPreparedUpload(const std::string& key,PreparedModel&& prepared,
    const std::set<std::string>& keep,std::string& error,bool* retryable,const std::vector<bool>& cutouts){
    try{
        if(!CanAddModel(key,error,&keep,retryable))return {};
        Need(!prepared.clips.empty(),"No hay datos preparados del actor.");
        auto pending=std::make_unique<PendingUpload>();
        pending->key=key;
        const auto bytes=prepared.TransferBytes();
        pending->reservation=std::make_shared<Reservation>(Reservation{bytes,bytes});
        pending->poseBytes=prepared.PoseBytes();
        pending->cutouts=cutouts;
        pending->model=std::move(prepared);
        auto& model=pending->model;
        const auto& materials=model.clips[model.idleIndex].second.materials;
        if(std::any_of(materials.begin(),materials.end(),[](const auto& material){return material.texture.empty();}))
            model.images.emplace("",m2::assets::DecodedTexture{1,1,{255,255,255,255}});
        pending->view=UploadModelResources(model.clips,model,error,pending->cutouts,&keep,retryable,true);
        if(!pending->view)return {};
        impl_->pendingReservation=pending->reservation;
        return pending;
    }catch(const std::exception& cause){error=cause.what();return {};}
}
ActorView::UploadProgress ActorView::StepPreparedUpload(PendingUpload& pending,std::size_t maxBytes,std::string& error){
    try{
        Need(pending.view&&pending.reservation&&impl_->pendingReservation.lock()==pending.reservation,
             "La subida parcial ya no pertenece a esta caché.");
        const auto consume=[&](std::size_t bytes){
            Need(bytes<=pending.reservation->transferRemaining,"El bloque supera los bytes reservados del modelo.");
            maxBytes-=bytes;
            pending.reservation->transferRemaining-=bytes;
        };
        auto& model=pending.model;
        auto& clips=model.clips;
        constexpr std::size_t MaxBlocks=8;
        std::size_t blocks=0;
        for(;pending.geometryOffset<model.geometry&&maxBytes&&blocks<MaxBlocks;++blocks){
            auto& idle=clips[model.idleIndex].second;
            const auto uvBytes=idle.texCoords.size()*sizeof(m2::model::TexCoord);
            const bool indices=pending.geometryOffset>=uvBytes;
            const auto end=indices?model.geometry:uvBytes;
            const auto bytes=std::min<std::size_t>(maxBytes,end-pending.geometryOffset);
            const auto offset=indices?pending.geometryOffset-uvBytes:pending.geometryOffset;
            const auto kind=indices?CharacterView::GeometryBuffer::Indices:CharacterView::GeometryBuffer::TexCoords;
            if(!pending.view->UploadGeometryChunk(kind,idle,offset,bytes,error))return UploadProgress::Failed;
            pending.geometryOffset+=bytes;
            consume(bytes);
            if(pending.geometryOffset==model.geometry){
                std::vector<m2::model::TexCoord>{}.swap(idle.texCoords);
                std::vector<std::uint32_t>{}.swap(idle.indices);
            }
        }
        if(pending.geometryOffset<model.geometry)return UploadProgress::Pending;
        for(;!model.images.empty()&&blocks<MaxBlocks;++blocks){
            const auto next=model.images.begin();
            const auto& image=next->second;
            const auto rowBytes=std::size_t(image.width)*4;
            Need(rowBytes>0,"La textura del actor no tiene filas válidas.");
            const auto rows=static_cast<unsigned>(std::min(maxBytes/rowBytes,std::size_t(image.height-pending.textureRow)));
            if(!rows)return UploadProgress::Pending;
            if(!pending.view->UploadTextureRows(image,pending.textureRow,rows,pending.texture,error))
                return UploadProgress::Failed;
            pending.textureRow+=rows;
            consume(rows*rowBytes);
            if(pending.textureRow==image.height){
                pending.textures.emplace(next->first,pending.texture);
                model.images.erase(next);
                pending.texture=0;
                pending.textureRow=0;
            }
        }
        if(!model.images.empty())return UploadProgress::Pending;
        if(!pending.materialsReady){
            const auto& materials=clips[model.idleIndex].second.materials;
            if(!pending.view->FinishPreparedMaterials(materials,pending.textures,pending.cutouts,error))return UploadProgress::Failed;
            pending.materialsReady=true;
        }
        for(;maxBytes&&pending.clip<clips.size()&&blocks<MaxBlocks;++blocks){
            auto& [name,data]=clips[pending.clip];
            const auto size=data.poses.size()*sizeof(m2::model::PoseVertex);
            const auto bytes=std::min(maxBytes,size-pending.offset);
            if(!pending.view->UploadPoseChunk(name,data,pending.offset,bytes,error))return UploadProgress::Failed;
            pending.offset+=bytes;
            consume(bytes);
            if(pending.offset==size){
                std::vector<m2::model::PoseVertex>{}.swap(data.poses);
                pending.offset=0;
                ++pending.clip;
            }
        }
        if(pending.clip<clips.size())return UploadProgress::Pending;
        Need(pending.reservation->transferRemaining==0,"La subida parcial no cubrió todos los datos del modelo.");
        PublishModel(pending.key,std::move(pending.view),pending.model,pending.poseBytes);
        pending.reservation.reset();
        return UploadProgress::Complete;
    }catch(const std::exception& cause){error=cause.what();return UploadProgress::Failed;}
}
bool ActorView::MakeRoom(std::uint64_t bytes,const std::set<std::string>& protectedModels){
    auto& a=*impl_;
    if(bytes>a.budget)return false;
    const auto maximum=a.budget-bytes;
    auto remaining=a.stats.totalBytes;
    auto modelsRemaining=a.models.size();
    if(remaining<=maximum&&modelsRemaining<MaxResidentModels)return true;

    std::vector<decltype(a.models.begin())> candidates;
    candidates.reserve(a.models.size());
    for(auto it=a.models.begin();it!=a.models.end();++it)
        if(!protectedModels.count(it->first))candidates.push_back(it);
    std::stable_sort(candidates.begin(),candidates.end(),[](const auto& left,const auto& right){
        return left->second.lastDraw<right->second.lastDraw;
    });
    std::size_t evictions=0;
    for(const auto it:candidates){
        if(remaining<=maximum&&modelsRemaining<MaxResidentModels)break;
        const auto& stats=it->second.view->Stats();
        remaining-=stats.poseBytes+stats.textureBytes+stats.geometryBytes;
        --modelsRemaining;
        ++evictions;
    }
    if(remaining>maximum||modelsRemaining>=MaxResidentModels)return false;
    for(std::size_t i=0;i<evictions;++i)a.Evict(candidates[i]);
    return true;
}
std::optional<CharacterView::PreparedPose> ActorView::PrepareAnimation(const std::string& key,const std::string& clip,
    double seconds,bool loop,const m2::model::ActorPoseBlend* previous)const{
    const auto found=impl_->models.find(key);
    if(found==impl_->models.end())return std::nullopt;
    return found->second.view->PrepareAnimation(clip,seconds,loop,previous);
}
bool ActorView::DrawPrepared(const std::string& key,const CharacterView::PreparedPose& pose,
                             const std::array<float,16>& worldToClip,const std::array<float,3>& position,
                             float heading,int width,int height,const std::array<float,3>& tint,
                             const std::array<float,16>* local,const CharacterView::DrawPass* pass){
    auto& a=*impl_;const auto found=a.models.find(key);if(found==a.models.end())return false;
    auto& model=found->second;
    model.view->SetFog(a.fog);
    if(!model.view->DrawPrepared(pose,worldToClip,position,heading,width,height,tint,local,pass))return false;
    a.RecordDraw(model);
    const auto& draw=model.view->Stats();auto& counter=a.stats.clips.at(key).at(pose.Clip());
    if(!counter.draws||counter.sampledFrame!=draw.sampledFrame)++counter.frameChanges;
    ++counter.draws;counter.sampledFrame=draw.sampledFrame;counter.interpolation=draw.interpolation;++a.stats.draws;++a.stats.lightingDraws;if(a.fog.mode!=m2::world::FogMode::Disabled)++a.stats.fogDraws;return true;
}
bool ActorView::DrawAttached(const std::string& key,const std::array<float,16>& camera,
                             const std::array<float,3>& position,float heading,const std::array<float,16>& local,
                             int width,int height,const std::array<float,3>& tint,const CharacterView::DrawPass* pass){
    auto& a=*impl_;
    const auto found=a.models.find(key);
    if(found==a.models.end())return false;
    auto& model=found->second;
    model.view->SetFog(a.fog);
    if(!model.view->DrawAttached(camera,position,heading,local,width,height,tint,pass))return false;
    a.RecordDraw(model);
    return true;
}
bool ActorView::DrawShadowAttached(const std::string& key,const DynamicShadowPass& pass,
                                   const std::array<float,3>& position,float heading,const std::array<float,16>& local){
    auto& a=*impl_;
    const auto found=a.models.find(key);
    if(found==a.models.end()||!found->second.view->DrawShadowAttached(pass,position,heading,local))return false;
    a.RecordDraw(found->second);
    return true;
}
const ActorViewStats& ActorView::Stats()const{return impl_->stats;}
const CharacterViewStats* ActorView::ModelStats(const std::string& key)const{
    const auto& a=*impl_;
    const auto found=a.models.find(key);
    return found==a.models.end()?nullptr:&found->second.view->Stats();
}
ActorViewMemory ActorView::Memory()const{
    const auto& a=*impl_;
    const auto pending=a.pendingReservation.lock();
    return {a.budget,a.stats.totalBytes,pending?pending->bytes:0,pending?pending->transferRemaining:0};
}
bool ActorView::DrawShadow(const std::string& key,const CharacterView::PreparedPose& pose,const DynamicShadowPass& pass,
                           const std::array<float,3>& position,float heading,const std::array<float,16>* local){
    auto& a=*impl_;
    const auto found=a.models.find(key);
    if(found==a.models.end()||!found->second.view->DrawShadow(pass,position,heading,pose,local))return false;
    a.RecordDraw(found->second);
    ++a.stats.shadowDraws;
    return true;
}
void ActorView::SetFog(const m2::world::FogEnvironment& f){if(m2::world::ValidFog(f))impl_->fog=f;}
bool ActorView::SetLighting(const m2::world::TerrainShadowLight& light){
    if(!m2::world::ValidTerrainShadow(light))return false;impl_->light=light;impl_->lightingReady=true;
    for(auto& model:impl_->models)if(!model.second.view->SetLighting(light))return false;return true;
}
void ActorView::Destroy(){
    auto& a=*impl_;
    a.models.clear();
    a.pendingReservation.reset();
    a.program.reset();
    a.drawOrder=0;
    a.frame=1;
    a.stats={};
    a.fog={};
    a.light={};
    a.lightingReady=false;
}
void ActorView::BeginFrame(){++impl_->frame;}
std::uint64_t ActorView::TrimUnusedModels(){
    auto& a=*impl_;
    const auto before=a.stats.totalBytes;
    for(auto it=a.models.begin();it!=a.models.end();){
        const auto candidate=it++;
        if(candidate->second.lastDrawFrame!=a.frame)a.Evict(candidate);
    }
    return before-a.stats.totalBytes;
}
