    using PresentationClock=std::chrono::steady_clock;
    PresentationClock::time_point introStarted{},entryStarted{},selectionStarted{},selectionChanged{};
    enum class EntryPhase {Idle,Cover,Loading,Reveal};
    EntryPhase entryPhase=EntryPhase::Idle;
    int previousPreviewSlot=-1;
    float uiOpacity=1.f;
    struct RosterPreview {
        CharacterView view;
        float floor=0,height=1,radius=1;
    };
    std::map<std::uint32_t,RosterPreview> rosterPreviews;
    std::string selectionError;

    static float Ease(float t){
        t=std::clamp(t,0.f,1.f);
        return t*t*(3.f-2.f*t);
    }
    static float Seconds(PresentationClock::time_point start){
        return std::chrono::duration<float>(PresentationClock::now()-start).count();
    }
    void ShowLogin(){
        if(page!=0)return;
        page=2;acceptEdits=true;++pythonVisits;++transitions;
        Report();GameReport();
    }
    void FillScreen(d3dlite::Device& dev,std::uint32_t color)const{
        const Sprite solid{{0,1,1},0,0,1,1};
        Blit(dev,solid,{-originX/scale,-originY/scale,width/scale,height/scale},color);
    }
    // Original "Metin" + "2" logo from intro/login, with an additive glow pass.
    void DrawLogo(d3dlite::Device& dev,float cx,float cy,float s,float opacity,float glow=0)const{
        if(!sprites.count("logo_metin")||!sprites.count("logo_two")||opacity<=0)return;
        const float w1=429*s,w2=142*s,h=170*s,overlap=26*s;
        const float x0=cx-(w1+w2-overlap)/2;
        const auto alpha=std::uint32_t(255*std::clamp(opacity,0.f,1.f))<<24;
        const auto draw=[&](float grow,std::uint32_t color){
            const float gw1=w1*grow,gw2=w2*grow,gh=h*grow,dx=(gw1-w1)/2,dy=(gh-h)/2;
            Blit(dev,sprites.at("logo_metin"),{x0-dx,cy-h/2-dy,gw1,gh},color);
            Blit(dev,sprites.at("logo_two"),{x0+w1-overlap-dx,cy-h/2+8*s-dy,gw2,gh},color);
        };
        draw(1,alpha|0x00ffffff);
        if(glow>0){
            AdditiveBlend(dev,true);
            draw(1.035f,(std::uint32_t(110*std::clamp(glow*opacity,0.f,1.f))<<24)|0x00ffd48a);
            AdditiveBlend(dev,false);
        }
    }
    // Original 24-frame loading animation (intro/loading/00..23).
    void DrawLoadingSpinner(d3dlite::Device& dev,float cx,float cy)const{
        const unsigned frame=unsigned(Seconds(introStarted)*24.f)%24;
        const std::string key=std::string("loading_")+(frame<10?"0":"")+std::to_string(frame);
        const auto found=sprites.find(key);
        if(found!=sprites.end())Blit(dev,found->second,{cx-49,cy-52,98,104});
    }
    void DrawLoginTitle(d3dlite::Device& dev,float baseline,float size,float opacity)const{
        if(!sprites.count("logo_metin")){
            const auto alpha=std::uint32_t(255*std::clamp(opacity,0.f,1.f))<<24;
            Text(dev,"Metin2 Mobile",512,baseline,size,alpha|0x00f4d48e);
            return;
        }
        const float s=size*.21f;
        const float shimmer=.35f+.35f*std::sin(float(Seconds(introStarted))*1.7f);
        DrawLogo(dev,512,baseline-62*s,s,opacity,shimmer);
    }
    // Full-screen background with a slow zoom towards the centre.
    void BackgroundZoom(d3dlite::Device& dev,const std::string& key,float zoom,float shiftY=0.f)const{
        auto image=sprites.at(key);
        const float cu=(image.l+image.r)/2,cv=(image.t+image.b)/2,hu=(image.r-image.l)/2/zoom,hv=(image.b-image.t)/2/zoom;
        image.l=cu-hu;image.r=cu+hu;image.t=cv-hv;image.b=cv+hv;
        const float w=static_cast<float>(width),h=static_cast<float>(height);
        // Pan behind the keyboard without stretching the artwork or moving touch targets.
        const Vertex vertices[]={{0,shiftY,0,1,0xffffffff,image.l,image.t},{w,shiftY,0,1,0xffffffff,image.r,image.t},
                                 {0,h+shiftY,0,1,0xffffffff,image.l,image.b},{w,h+shiftY,0,1,0xffffffff,image.r,image.b}};
        dev.SetTexture(0,image.texture.id);dev.DrawPrimitiveUP(d3dlite::D3DPT_TRIANGLESTRIP,2,vertices,sizeof(Vertex));
    }
    // Soft dark edges that keep the eye on the centre of the screen.
    void Vignette(d3dlite::Device& dev,float strength)const{
        if(!hudVignette.texture.id)return;
        const auto alpha=std::uint32_t(255*std::clamp(strength,0.f,1.f))<<24;
        Blit(dev,hudVignette,{-originX/scale,-originY/scale,width/scale,height/scale},alpha|0x00ffffff);
    }
    // Warm embers rising over the menus (additive, deterministic per index).
    void DrawEmbers(d3dlite::Device& dev,float time,float opacity,unsigned count=26)const{
        const Sprite& ember=experienceArtReady?experienceGlow:experienceOrb;
        if(!ember.texture.id||opacity<=0||scale<=0)return;
        const float left=-originX/scale,top=-originY/scale,w=width/scale,h=height/scale;
        AdditiveBlend(dev,true);
        for(unsigned i=0;i<count;++i){
            const auto hash=[&](unsigned k){std::uint32_t v=i*2654435761u+k*40503u;v^=v>>13;v*=0x5bd1e995u;v^=v>>15;return (v&0xffff)/65535.f;};
            const float speed=26.f+34.f*hash(1),size=7.f+11.f*hash(2);
            const float cycle=(h+60.f)/speed;
            const float phase=std::fmod(time+hash(3)*cycle,cycle)/cycle;
            const float y=top+h+30.f-phase*(h+60.f);
            const float x=left+w*hash(4)+std::sin(time*(.6f+hash(5))+i)*18.f;
            const float flicker=.55f+.45f*std::sin(time*(3.f+3.f*hash(6))+i*1.7f);
            const float life=std::sin(3.1415926f*phase);
            const auto alpha=std::uint32_t(170*opacity*flicker*life);
            Blit(dev,ember,{x-size/2,y-size/2,size,size},(alpha<<24)|0x00ffb070);
        }
        AdditiveBlend(dev,false);
    }
    void DrawIntro(d3dlite::Device& dev){
        const float t=Seconds(introStarted);
        const float background=Ease((t-.72f)/.58f);
        if(background>0.f){
            BackgroundZoom(dev,"python_background",1.12f-.10f*Ease(t/1.6f));
            Vignette(dev,.85f);
            FillScreen(dev,std::uint32_t(255*(1.f-background))<<24);
        }
        DrawEmbers(dev,t,Ease((t-.3f)/.8f));
        uiOpacity=Ease((t-1.04f)/.5f);
        if(uiOpacity>0)DrawLogin(dev);
        uiOpacity=1;
        // The login artwork already includes the title. Finish the standalone logo before revealing it.
        if(background>0.f)return;
        const float reveal=Ease(t/.42f),up=Ease((t-.42f)/.30f);
        DrawLoginTitle(dev,410.f-184.f*up,(4.10f+.36f*reveal)-1.53f*up,reveal*(1.f-up));
    }
    bool EntryBusy()const{return entryPhase!=EntryPhase::Idle;}
    void UpdateStartPresentation(){
        if(page==0&&Seconds(introStarted)>=1.55f)ShowLogin();
        if(entryPhase==EntryPhase::Cover&&Seconds(entryStarted)>=.28f){
            CommitWorldEntry();
            entryPhase=page==4?EntryPhase::Loading:EntryPhase::Idle;
        }
        if(entryPhase==EntryPhase::Loading&&
           (game.GetState()==m2::net::GameState::World||!game.Connected()||!terrainError.empty()||!modelError.empty()||!actorError.empty())){
            entryPhase=EntryPhase::Reveal;entryStarted=PresentationClock::now();
        }
        if(entryPhase==EntryPhase::Reveal&&Seconds(entryStarted)>=.48f)entryPhase=EntryPhase::Idle;
    }
    void DrawEntryTransition(d3dlite::Device& dev)const{
        if(entryPhase==EntryPhase::Idle)return;
        float amount=1;
        if(entryPhase==EntryPhase::Cover)amount=Ease(Seconds(entryStarted)/.28f);
        if(entryPhase==EntryPhase::Reveal)amount=1-Ease(Seconds(entryStarted)/.48f);
        FillScreen(dev,std::uint32_t(255*amount)<<24);
        if(entryPhase==EntryPhase::Loading){
            const float t=float(Seconds(entryStarted));
            Background(dev,"python_background");
            DrawLoadingSpinner(dev,512,560);
            const unsigned dots=unsigned(t*2.5f)%4;
            Text(dev,"Entrando al mundo"+std::string(dots,'.'),512,430,.95f,0xfff0dcb0);
            // Three pulsing beads as a loading indicator.
            const Sprite solid{{0,1,1},0,0,1,1};
            for(unsigned i=0;i<3;++i){
                const float p=.5f+.5f*std::sin(t*5.f-i*.9f);
                const float sz=7.f+5.f*p;
                Blit(dev,hudRound.texture.id?hudRound:solid,{512-30+i*30-sz/2,462-sz/2,sz,sz},(std::uint32_t(120+120*p)<<24)|0x00ffcf7a);
            }
        }
    }

    void PrepareRosterLayout(){
        slotButtons={};
        const auto& characters=game.Characters();
        const auto count=std::count_if(characters.begin(),characters.end(),[](const auto& character){return character.id!=0;});
        if(!count)return;
        const float step=std::min(410.f,880.f/count);
        unsigned column=0;
        for(unsigned i=0;i<characters.size();++i){
            if(!characters[i].id)continue;
            const float center=512.f+step*(float(column++)-.5f*float(count-1));
            slotButtons[i]={center-step/2,146,step,474};
        }
    }
    bool BuildRosterArmor(const m2::net::GameCharacter& character,m2::model::ModelData& model,
                          std::vector<bool>& cutouts,std::string& error){
        if(!character.armor)return false;
        const auto item=armorItems.find(character.armor);
        const auto shape=item==armorItems.end()?character.armor:item->second;
        const auto appearance=armorAppearances.find({character.job,shape});
        if(appearance==armorAppearances.end())return false;
        const auto& set=appearance->second;
        std::vector<std::uint8_t> bytes;
        m2::model::SkinMesh mesh;
        m2::model::BoneAnimation pose;
        if(!AssetBytes("armors/models/"+set.key+".m2skin",bytes,error,8*1024*1024)||
           !m2::model::DecodeSkinMesh(bytes.data(),bytes.size(),mesh,error)||
           !AssetBytes("armors/race"+std::to_string(character.job)+"/idle.m2bones",bytes,error,32*1024*1024)||
           !m2::model::DecodeBoneAnimation(bytes.data(),bytes.size(),pose,error)||
           !m2::model::BakeSkinAnimation(mesh,pose,model,error))return false;
        for(auto& material:model.materials){
            const auto skin=set.skins.find(material.texture);
            if(skin==set.skins.end())return false;
            material.texture=skin->second;
        }
        cutouts=set.cutouts;
        return true;
    }
    bool LoadRosterPreview(RosterPreview& preview,const m2::net::GameCharacter& character){
        m2::model::ModelData model;
        std::vector<bool> cutouts;
        std::string error;
        std::vector<std::uint8_t> bytes;
        const bool armored=BuildRosterArmor(character,model,cutouts,error);
        const auto textures=CharacterTextures();
        if(!armored||!preview.view.Load(model,textures,error,cutouts)){
            const auto path="models/race"+std::to_string(character.job)+"/idle.m2model";
            if(!AssetBytes(path,bytes,error,32*1024*1024)||
               !m2::model::DecodeModel(bytes.data(),bytes.size(),model,error))return false;
            const auto base=armorAppearances.find({character.job,0});
            cutouts.clear();
            if(base!=armorAppearances.end()&&base->second.cutouts.size()==model.materials.size())
                cutouts=base->second.cutouts;
            if(!preview.view.Load(model,textures,error,cutouts))return false;
        }
        preview.floor=model.minZ;
        preview.height=std::max(1.f,model.maxZ-model.minZ);
        preview.radius=std::max(1.f,std::hypot(std::max(std::abs(model.minX),std::abs(model.maxX)),
                                               std::max(std::abs(model.minY),std::abs(model.maxY))));
        m2::world::TerrainShadowLight key;
        key.enabled=true;key.direction={.22f,.58f,-.786f};
        key.ambient={.67f,.65f,.62f};key.diffuse={.49f,.48f,.47f};
        return preview.view.SetLighting(key);
    }
    void DrawRosterModel(d3dlite::Device& dev,RosterPreview& preview,float center,float base,float availableWidth,
                         float targetHeight,float weight,float elapsed){
        if(!preview.view.Ready()){Text(dev,"Vista no disponible",center,base-100,.66f);return;}
        const float magnification=std::min(targetHeight/preview.height,availableWidth*.68f/(2*preview.radius));
        const float xScale=2*magnification*scale/width,zScale=2*magnification*scale/height;
        const float x=2*(originX+center*scale)/width-1;
        const float y=1-2*(originY+base*scale)/height-zScale*preview.floor;
        const m2::model::Matrix4 camera{xScale,0,0,0,0,.09f*zScale,.0022f,0,
                                       0,zScale,0,0,x,y,0,1};
        const float shade=.71f+weight*.29f;
        preview.view.DrawAnimation("idle",camera,{0,0,0},-12+weight*16,elapsed,
                                   width,height,true,{shade,shade,shade});
    }
    static const char* ClassName(unsigned job){
        constexpr std::array<const char*,8> names{{"Guerrero","Ninja","Sura","Chamán","Guerrera","Ninja","Sura","Chamán"}};
        return job<names.size()?names[job]:"";
    }
    // Glowing pedestal under a roster model (original click art, squashed).
    void DrawPedestal(d3dlite::Device& dev,float center,float base,float width,float weight,float time)const{
        const Sprite solid{{0,1,1},0,0,1,1};
        Blit(dev,hudRound.texture.id?hudRound:solid,{center-width*.42f,base-width*.07f,width*.84f,width*.14f},0x80000000);
        if(!clickArtReady)return;
        AdditiveBlend(dev,true);
        const float pulse=.8f+.2f*std::sin(time*2.4f);
        Blit(dev,clickBurst,{center-width*.5f,base-width*.11f,width,width*.22f},(std::uint32_t((40+140*weight)*pulse)<<24)|0x00ffc878);
        Blit(dev,clickRing,{center-width*.4f,base-width*.075f,width*.8f,width*.15f},(std::uint32_t(60+170*weight)<<24)|0x00ffd890);
        AdditiveBlend(dev,false);
    }
    void DrawRoster(d3dlite::Device& dev){
        const float elapsed=Seconds(selectionStarted),blend=Ease(Seconds(selectionChanged)/.24f);
        for(unsigned i=0;i<slotButtons.size();++i){
            const auto& character=game.Characters()[i];
            const auto& box=slotButtons[i];
            if(!character.id||box.w<=0)continue;
            const bool selected=selectedSlot==int(i);
            const float weight=selected?blend:previousPreviewSlot==int(i)?1-blend:0;
            const float center=box.x+box.w/2;
            const auto [item,inserted]=rosterPreviews.try_emplace(character.id);
            auto& preview=item->second;
            if(inserted&&character.job<8&&!LoadRosterPreview(preview,character))
                __android_log_print(ANDROID_LOG_WARN,"M2Assets","Character selection preview unavailable for race %u",unsigned(character.job));
            DrawPedestal(dev,center,540,std::min(260.f,box.w*.9f),weight,elapsed);
            DrawRosterModel(dev,preview,center,540,box.w,320.f+weight*48.f,weight,elapsed+i*.32);
            // Name card: the selected one gets a framed board.
            const float cardW=std::min(270.f,box.w-12);
            if(weight>.01f){
                const auto a=std::uint32_t(230*weight)<<24;
                if(hudRound.texture.id){
                    NineSlice(dev,hudRound,{center-cardW/2,553,cardW,74},12,a|0x00100b08);
                    NineSlice(dev,hudRing,{center-cardW/2,553,cardW,74},12,a|0x00d9b46a);
                }
            }
            const auto measured=TextWidth(character.name,.88f);
            const float fontScale=.88f*std::min(1.f,(cardW-20)/std::max(1.f,measured));
            Text(dev,character.name,center,584,fontScale,selected?0xffffd582:0xffe1ddd5);
            const std::string detail=std::string(ClassName(character.job))+" · Nivel "+std::to_string(character.level);
            Text(dev,detail,center,614,.62f,selected?0xfff0e2c4:0xffbfb5a3);
        }
    }
