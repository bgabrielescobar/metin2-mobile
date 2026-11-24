    static constexpr float AuraPi=3.14159265358979323846f;
    static constexpr double AuraSmokeSectionSeconds=10.;
    static constexpr unsigned AuraWhiteTexture=2;
    using AuraPoint=m2::world::TerrainPoint;
    using AuraVertexColor=std::array<float,4>;
    using AuraHeight=std::function<float(AuraPoint)>;
    EffectView darkAuraView;
    std::array<m2::effects::BakedEffect,4> darkAuraSmoke;
    std::string darkAuraError;
    bool darkAuraAiming=false;
    int darkAuraPointer=-1;
    std::optional<AuraPoint> darkAuraPoint;
    struct AuraSurface {
        std::uint32_t appearsMs;
        AuraPoint origin;
        unsigned side;
        std::vector<float> heights;
        std::vector<std::array<float,3>> smoke;
        float Height(AuraPoint p)const{
            const float maxIndex=float(side-1)-.001f;
            const float x=std::clamp((p.x-origin.x)/100.f,0.f,maxIndex);
            const float y=std::clamp((p.y-origin.y)/100.f,0.f,maxIndex);
            const unsigned i=unsigned(x),j=unsigned(y);
            const auto* row=&heights[j*side+i];
            const float u=x-i,v=y-j;
            const float a=row[0]+(row[1]-row[0])*u,b=row[side]+(row[side+1]-row[side])*u;
            return a+(b-a)*v;
        }
    };
    std::map<std::uint32_t,AuraSurface> darkAuraSurfaces;

    bool LoadDarkAuraEffects(){
        constexpr const char* root="effects/dark-aura/";
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> textures;
        for(const char* name:{"smoke01.dds","smoke04.dds"}){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(std::string(root)+name,bytes,darkAuraError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,darkAuraError,2*1024*1024))return false;
            textures.push_back(std::move(image));
        }
        textures.push_back({1,1,{255,255,255,255}});
        for(unsigned i=0;i<darkAuraSmoke.size();++i){
            auto& clip=darkAuraSmoke[i];
            const auto name=std::string(root)+"smoke"+std::to_string(i)+".m2effect";
            if(!AssetBytes(name,bytes,darkAuraError,2*1024*1024)||
               !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),clip,darkAuraError,true))return false;
            if(clip.framesPerSecond!=30||clip.frames.size()!=301||clip.textureCount!=AuraWhiteTexture){
                darkAuraError="Secuencia de humo incompatible";return false;
            }
        }
        return darkAuraView.Load(textures,darkAuraError);
    }

    void CancelDarkAuraAim(){
        if(!darkAuraAiming)return;
        darkAuraAiming=false;darkAuraPointer=-1;darkAuraPoint.reset();movementMessage.clear();
    }
    bool BeginDarkAuraAim(){
        if(darkAuraAiming){CancelDarkAuraAim();return true;}
        using namespace m2::net;
        constexpr auto id=DarkAuraSkillId;
        const auto* rule=SelfSkill(id);
        const auto level=game.Skills().levels[id].level;
        const auto& world=game.World();
        if(!level||world.race>=8||world.race%4!=rule->job||world.skillGroup!=rule->group)return false;
        if(!darkAuraView.Ready()||!characterView.HasAnimation("dark_aura")||game.SkillCastMs()||game.Skills().pending||
           world.mountVnum||world.appearanceRace!=world.race||game.Combat().dead||game.Combat().stunned)return false;
        if(game.SkillCooldownMs(id)||world.points[7]<int(SkillMana(*rule,level))){
            skillMessage=movementMessage=game.SkillCooldownMs(id)?"La habilidad sigue recargando":"No tienes suficiente maná";
            WorldReport();Report();return false;
        }
        CloseSkills();CancelQuestTravel();CancelCombat();CancelNpcApproach();CancelLootApproach();StopMovement();
        darkAuraAiming=true;
        movementMessage="Toca el suelo para lanzar Aura oscura";
        WorldReport();Report();return true;
    }
    void UpdateDarkAuraAim(){
        if(darkAuraAiming&&(!ManualEligible()||moving||game.World().mountVnum||
           game.World().appearanceRace!=game.World().race||WorldMenuOpen()||journalOpen||characterOpen||lootOpen))
            CancelDarkAuraAim();
    }
    static unsigned DarkAuraReach(){return m2::net::SelfSkill(m2::net::DarkAuraSkillId)->aimRange;}
    bool DarkAuraInReach(AuraPoint point)const{
        return std::hypot(point.x-localPosition.x,point.y-localPosition.y)<=DarkAuraReach();
    }
    void ConfirmDarkAuraAim(){
        if(!darkAuraPoint)return;
        const auto point=*darkAuraPoint;
        if(!DarkAuraInReach(point)){
            movementMessage="Fuera del alcance de Aura oscura";
            WorldReport();Report();return;
        }
        const auto& cell=terrainScene.Center();
        const auto x=cell.baseX+std::int32_t(point.x),y=cell.baseY+std::int32_t(point.y);
        float angle=heading;
        if(x!=GlobalX()||y!=GlobalY()){
            angle=std::atan2(float(x-GlobalX()),float(y-GlobalY()))*180.f/AuraPi;
            if(angle<0)angle+=360.f;
        }
        if(!game.UseAimedSkill(m2::net::DarkAuraSkillId,x,y,cell.baseY,angle))return;
        CancelDarkAuraAim();CancelMobileControls();heading=angle;
        StartOriginalClassSkillMotion("dark_aura");
        classSkillMotionEnds=modelSeconds+m2::net::SelfSkill(m2::net::DarkAuraSkillId)->castMs/1000.;
        WorldReport();Report();
    }
    bool DarkAuraTouch(m2::input::TouchAction action,int changedId,const std::vector<m2::input::TouchPoint>& touches){
        using m2::input::TouchAction;
        if(!darkAuraAiming)return false;
        if(action==TouchAction::Cancel){CancelDarkAuraAim();return true;}
        const auto find=[&](int id){
            return std::find_if(touches.begin(),touches.end(),[id](const auto& touch){return touch.id==id;});
        };
        if(action==TouchAction::Down||action==TouchAction::PointerDown){
            if(darkAuraPointer>=0)return true;
            const auto touch=find(changedId);
            if(touch==touches.end()||WorldUiHit((touch->x-originX)/scale,(touch->y-originY)/scale))return false;
            darkAuraPointer=changedId;
        }
        if(darkAuraPointer<0)return false;
        const auto touch=find(darkAuraPointer);
        if(touch!=touches.end()){
            AuraPoint point;
            if(!WorldUiHit((touch->x-originX)/scale,(touch->y-originY)/scale)&&
               terrainScene.Pick(terrainView.WorldToClip(),touch->x/width,touch->y/height,point))darkAuraPoint=point;
            else darkAuraPoint.reset();
        }
        if((action==TouchAction::Up||action==TouchAction::PointerUp)&&changedId==darkAuraPointer){
            darkAuraPointer=-1;
            ConfirmDarkAuraAim();
        }
        return true;
    }

    struct AuraMesh {
        const AuraHeight& height;
        std::vector<EffectOverlayVertex> vertices;
        static AuraPoint Polar(AuraPoint p,float radius,float angle){
            return {p.x+radius*std::cos(angle),p.y-radius*std::sin(angle)};
        }
        EffectOverlayVertex At(AuraPoint point,AuraVertexColor color)const{
            return {{point.x,-point.y,height(point)},color};
        }
        void Quad(const EffectOverlayVertex& a,const EffectOverlayVertex& b,
                  const EffectOverlayVertex& c,const EffectOverlayVertex& d){
            vertices.insert(vertices.end(),{a,b,c,c,b,d});
        }
        void Band(AuraPoint p,float inner,float outer,unsigned steps,AuraVertexColor low,AuraVertexColor high){
            inner=std::max(0.f,inner);
            auto a=At(Polar(p,inner,0),low),b=At(Polar(p,outer,0),high);
            for(unsigned i=1;i<=steps;++i){
                const float angle=2*AuraPi*i/steps;
                auto c=At(Polar(p,inner,angle),low),d=At(Polar(p,outer,angle),high);
                Quad(a,b,c,d);a=c;b=d;
            }
        }
        template<class Color>
        void Disc(AuraPoint p,float radius,unsigned steps,unsigned rings,Color color){
            for(unsigned i=0;i<rings;++i){
                const float low=float(i)/rings,high=float(i+1)/rings;
                Band(p,low*radius,high*radius,steps,color(low),color(high));
            }
        }
        void Segment(AuraPoint a,AuraPoint b,float half,AuraVertexColor color){
            const float dx=b.x-a.x,dy=b.y-a.y,dist=std::hypot(dx,dy);
            if(dist<.001f)return;
            const float x=-dy*half/dist,y=dx*half/dist;
            Quad(At({a.x-x,a.y-y},color),At({a.x+x,a.y+y},color),
                 At({b.x-x,b.y-y},color),At({b.x+x,b.y+y},color));
        }
        void Triangle(AuraPoint a,AuraPoint b,AuraPoint c,AuraVertexColor color){
            vertices.insert(vertices.end(),{At(a,color),At(b,color),At(c,color)});
        }
        void Glyph(AuraPoint p,float inner,float outer,float angle,float spread,unsigned index,float half,AuraVertexColor color){
            const float middle=(inner+outer)/2,h=(outer-inner)/2;
            const auto point=[&](float radius,float offset){return Polar(p,radius,angle+spread*offset);};
            switch(((index+1)*2654435761u>>13)&3){
            case 0:
                Segment(point(inner+4,0),point(outer-4,0),half,color);
                Segment(point(middle,-.45f),point(middle,.45f),half*.7f,color);break;
            case 1:
                for(float sign:{-1.f,1.f}){
                    Segment(point(inner+4,sign*.4f),point(middle,0),half,color);
                    Segment(point(middle,sign*.4f),point(outer-4,0),half,color);
                }break;
            case 2:
                Segment(point(middle-h*.6f,0),point(middle+h*.6f,0),half,color);
                for(float sign:{-1.f,1.f})
                    Disc(point(middle-h*.8f,sign*.3f),half*1.5f,4,1,[color](float){return color;});
                break;
            default:
                Triangle(point(inner+5,0),point(middle,-.8f),point(outer-5,0),color);
                Triangle(point(inner+5,0),point(middle,.8f),point(outer-5,0),color);break;
            }
        }
    };

    float GroundFloorHeight(AuraPoint p,float fallback)const{
        float terrain=0,floor=0;
        if(!terrainScene.Height(p.x,p.y,terrain))return fallback;
        return WorldHeight(p.x,p.y,floor)&&floor>=terrain&&floor-terrain<=150.f?floor:terrain;
    }
    AuraSurface CaptureAuraSurface(const m2::net::GameDarkAura& aura,AuraPoint center,float ground)const{
        const unsigned side=unsigned(std::ceil(2.f*aura.radius/100.f))+3;
        const float half=50.f*(side-1);
        AuraSurface result{aura.appearsMs,{center.x-half,center.y-half},side,{},{}};
        result.heights.reserve(side*side);
        for(unsigned y=0;y<side;++y)for(unsigned x=0;x<side;++x)
            result.heights.push_back(GroundFloorHeight({result.origin.x+100*x,result.origin.y+100*y},ground)+12.f);
        result.smoke.push_back({center.x,-center.y,ground});
        for(float fraction:{.6f,.95f}){
            const float ring=aura.radius*fraction;
            const int count=std::clamp(int(2*AuraPi*ring/230.f),3,12);
            for(int i=0;i<count;++i){
                const auto point=AuraMesh::Polar(center,ring,-2*AuraPi*i/count);
                float z=ground;WorldHeight(point.x,point.y,z);
                result.smoke.push_back({point.x,-point.y,z});
            }
        }
        return result;
    }
    void DrawAuraSmoke(const AuraSurface& surface,double age){
        const double sectionTime=AuraSmokeSectionSeconds;
        const double length=darkAuraSmoke.size()*sectionTime;
        if(age>=length)age=length-sectionTime+std::fmod(age-length,sectionTime);
        const auto section=unsigned(age/sectionTime);
        const auto smoke=m2::effects::SampleBakedEffect(darkAuraSmoke[section],age-section*sectionTime);
        if(smoke.empty())return;
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        std::vector<m2::effects::FlatParticle> batch;
        batch.reserve(m2::effects::MaxEffectParticles);
        const auto draw=[&]{
            darkAuraView.Draw(batch,terrainView.WorldToClip(),{0,0,0},0,identity,width,height);
            batch.clear();
        };
        for(unsigned i=0;i<surface.smoke.size();++i){
            const auto& spot=surface.smoke[i];
            const float angle=i*2.39996323f,s=std::sin(angle),c=std::cos(angle);
            for(auto q:smoke){
                const float x=q.x,y=q.y;
                q.x=spot[0]+c*x-s*y;q.y=spot[1]+s*x+c*y;q.z+=spot[2];
                batch.push_back(q);
                if(batch.size()==m2::effects::MaxEffectParticles)draw();
            }
        }
        if(!batch.empty())draw();
    }
    void DrawDarkAuras(){
        const auto& auras=game.DarkAuras();
        for(auto i=darkAuraSurfaces.begin();i!=darkAuraSurfaces.end();){
            const auto found=auras.find(i->first);
            if(found==auras.end()||found->second.appearsMs!=i->second.appearsMs)i=darkAuraSurfaces.erase(i);
            else ++i;
        }
        if(auras.empty()||!darkAuraView.Ready()||!terrainScene.Ready())return;
        const auto& cell=terrainScene.Center();
        unsigned visible=0;
        for(auto i=auras.rbegin();i!=auras.rend()&&visible<16;++i){
            const auto& [id,aura]=*i;
            const auto ageMs=std::int32_t(frameActorTime-aura.appearsMs);
            if(ageMs<0)continue;
            const AuraPoint center{float(double(aura.x)-cell.baseX),float(double(aura.y)-cell.baseY)};
            if(std::hypot(center.x-localPosition.x,center.y-localPosition.y)>2600.f+aura.radius)continue;
            float ground=0;
            if(!WorldHeight(center.x,center.y,ground))continue;
            auto found=darkAuraSurfaces.find(id);
            if(found==darkAuraSurfaces.end())found=darkAuraSurfaces.emplace(id,CaptureAuraSurface(aura,center,ground)).first;
            const auto& surface=found->second;
            const AuraHeight surfaceHeight=[&surface](AuraPoint point){return surface.Height(point);};
            const float age=ageMs/1000.f,left=std::int32_t(aura.expiresMs-frameActorTime)/1000.f;
            const float fade=std::clamp(std::min(age/.5f,left),0.f,1.f);
            const float pulse=.5f+.5f*std::sin(age*2.4f);
            const float radius=aura.radius*std::max(.02f,1.f-std::pow(1.f-std::min(1.f,age/.6f),3.f));
            const float thickness=std::clamp(aura.radius*.07f,20.f,40.f),line=std::max(10.f,thickness*.45f);
            AuraMesh mesh{surfaceHeight,{}};
            mesh.Disc(center,radius,64,6,[=](float f){return AuraVertexColor{.02f,0,.07f,(.58f-.26f*f+.06f*pulse)*fade};});
            mesh.Band(center,radius-thickness,radius,96,{.58f,.20f,1,0},{.58f,.20f,1,.60f*fade});
            const AuraVertexColor edge{.769f,.56f,1,.95f*fade};
            mesh.Band(center,radius-line,radius,96,edge,edge);
            darkAuraView.DrawOverlay(mesh.vertices,AuraWhiteTexture,terrainView.WorldToClip(),width,height,true);
            DrawAuraSmoke(surface,ageMs/1000.);
            ++visible;
        }
    }
    void DrawDarkAuraAim(){
        if(!darkAuraAiming||!darkAuraView.Ready())return;
        constexpr AuraVertexColor violet{.72f,.42f,1,1};
        const auto tint=[](AuraVertexColor color,float alpha){color[3]=alpha;return color;};
        const auto light=[&](AuraVertexColor color,float alpha){
            return AuraVertexColor{(color[0]+1)/2,(color[1]+1)/2,(color[2]+1)/2,alpha};
        };
        const auto terrain=[&](AuraPoint center)->AuraHeight{
            float base=localHeight;terrainScene.Height(center.x,center.y,base);
            const float delta=GroundFloorHeight(center,base)-base;
            return [this,base,delta](AuraPoint p){float z=base;terrainScene.Height(p.x,p.y,z);return z+delta+12.f;};
        };
        const auto draw=[&](const AuraMesh& mesh){
            darkAuraView.DrawOverlay(mesh.vertices,AuraWhiteTexture,terrainView.WorldToClip(),width,height,false);
        };
        constexpr float band=64.f;
        const float reach=float(DarkAuraReach()),time=(frameActorTime%600000)/1000.f,spin=time*.04f;
        const auto rangeHeight=terrain(localPosition);
        AuraMesh range{rangeHeight,{}};
        const auto edge=light(violet,.95f),mark=light(violet,.80f);
        range.Band(localPosition,reach+3.5f,reach+34.f,96,tint(violet,.28f),tint(violet,0));
        range.Band(localPosition,reach-band,reach,96,tint(violet,.10f),tint(violet,.22f));
        range.Band(localPosition,reach-band-3.5f,reach-band+3.5f,96,edge,edge);
        range.Band(localPosition,reach-3.5f,reach+3.5f,96,edge,edge);
        const unsigned marks=std::clamp(unsigned(reach/17.f),48u,120u);
        for(unsigned i=0;i<marks;++i)
            range.Glyph(localPosition,reach-band+9,reach-9,spin+2*AuraPi*i/marks,2*AuraPi/marks*.65f,i,
                        std::clamp(reach*.0035f,3.f,6.f),mark);
        for(unsigned i=0;i<8;++i){
            const float angle=spin+2*AuraPi*i/8,radius=reach-band-8;
            const auto p=AuraMesh::Polar(localPosition,radius,angle);
            const float x=14*std::sin(angle),y=14*std::cos(angle);
            range.Triangle({p.x-x,p.y-y},{p.x+x,p.y+y},AuraMesh::Polar(localPosition,radius-46,angle),mark);
        }
        if(darkAuraPoint){
            const auto point=*darkAuraPoint;
            const float dx=point.x-localPosition.x,dy=point.y-localPosition.y,dist=std::hypot(dx,dy);
            for(unsigned i=0;i<unsigned(dist/70.f);i+=2){
                const auto at=[&](float d){return AuraPoint{localPosition.x+dx*d/dist,localPosition.y+dy*d/dist};};
                range.Segment(at(70.f*i),at(70.f*(i+1)),3.f,{1,1,1,.55f});
            }
        }
        draw(range);
        if(!darkAuraPoint)return;
        const auto point=*darkAuraPoint;
        const auto targetHeight=terrain(point);
        AuraMesh target{targetHeight,{}};
        const AuraVertexColor theme=DarkAuraInReach(point)?violet:AuraVertexColor{1,.25f,.20f,1};
        const auto border=light(theme,.95f),glyph=light(theme,.85f);
        const float radius=float(game.DarkAuraAimRadius()),inner=radius*.80f,half=std::clamp(radius*.012f,2.6f,5.f);
        target.Disc(point,radius,48,3,[&](float f){return tint(theme,.06f+.16f*f);});
        target.Band(point,radius,radius+24.f,64,tint(theme,.30f),tint(theme,0));
        target.Band(point,radius-7,radius,64,border,border);
        target.Band(point,inner-4.5f,inner,64,border,border);
        const unsigned glyphs=std::clamp(unsigned(radius/12.f),14u,28u);
        for(unsigned i=0;i<glyphs;++i)
            target.Glyph(point,inner+6,radius-8,-time*.5f+2*AuraPi*i/glyphs,2*AuraPi/glyphs*.6f,i+5,half,glyph);
        for(unsigned t=0;t<2;++t)for(unsigned j=0;j<3;++j){
            const float angle=time*.35f+t*AuraPi/3+2*AuraPi*j/3;
            target.Segment(AuraMesh::Polar(point,radius*.42f,angle),
                           AuraMesh::Polar(point,radius*.42f,angle+2*AuraPi/3),half*.8f,glyph);
        }
        target.Disc(point,14,4,1,[](float){return AuraVertexColor{1,1,1,.95f};});
        draw(target);
    }
