    std::uint64_t seenDamageFeedback=0;
    unsigned receivedDamageDraws=0;
    using DamageOffset=std::array<float,2>;
    std::map<std::uint64_t,DamageOffset> damageOffsets;

    void SyncDamageFeedback(){
        const auto& hits=game.DamagePopups();
        if(hits.empty()||hits.back().sequence==seenDamageFeedback)return;
        const auto last=seenDamageFeedback;
        seenDamageFeedback=hits.back().sequence;
        if(!combatHaptics||!WorldToolbarAvailable()||chatOpen)return;

        const auto now=m2::net::GameClient::ActorTimeMs();
        bool recent=false,critical=false;
        for(auto hit=hits.rbegin();hit!=hits.rend()&&hit->sequence>last;++hit){
            if(std::uint32_t(now-hit->receivedMs)>200)break;
            if(hit->received||(hit->damage.flags&m2::net::AvoidedDamageFlags))continue;
            recent=true;
            critical|=(hit->damage.flags&m2::net::CriticalDamageFlag)!=0;
        }
        if(!recent)return;
        m2::android::JavaCall java(activity);
        if(!java.type)return;
        const auto method=java.env->GetMethodID(java.type,"playCombatHaptic","(Z)V");
        if(method)java.env->CallVoidMethod(activity->clazz,method,static_cast<jboolean>(critical));
        java.Result("playCombatHaptic");
    }

    std::uint32_t seenTargetDefeats=0;
    std::optional<std::uint32_t> targetDefeatStarted;

    struct SwingWithoutContact {
        std::uint32_t vid,generation,started;
    };
    std::optional<SwingWithoutContact> swingWithoutContact;
    static constexpr unsigned NoContactDurationMs=950;

    void UpdateSwingContact(bool queued){
        const auto* target=SelectedActor();
        if(queued||!target||!m2::net::IsAttackableMeleeTarget(*target,game.Target())){
            swingWithoutContact.reset();
            return;
        }
        const auto now=m2::net::GameClient::ActorTimeMs();
        if(swingWithoutContact&&swingWithoutContact->vid==target->vid&&
           swingWithoutContact->generation==target->generation&&
           std::uint32_t(now-swingWithoutContact->started)<NoContactDurationMs)return;
        swingWithoutContact=SwingWithoutContact{target->vid,target->generation,now};
    }

    void ResetTargetDefeatFeedback(){
        seenTargetDefeats=game.Combat().selectedEnemyDeaths;
        targetDefeatStarted.reset();
    }

    void SyncTargetDefeatFeedback(){
        const auto count=game.Combat().selectedEnemyDeaths;
        if(count==seenTargetDefeats)return;
        if(count<seenTargetDefeats){
            ResetTargetDefeatFeedback();
            return;
        }
        seenTargetDefeats=count;
        targetDefeatStarted=m2::net::GameClient::ActorTimeMs();
    }

    void DrawCombatNoticeLabel(d3dlite::Device& dev,const char* text,float opacity,std::uint32_t color)const{
        const auto target=TargetRect();
        const Rect notice{target.x+(target.w-258)/2,target.y+target.h+8,258,38};
        const Sprite solid{{0,1,1},0,0,1,1};
        Blit(dev,solid,notice,std::uint32_t(174.f*opacity)<<24);
        Text(dev,text,notice.x+notice.w/2,notice.y+25,.80f,(std::uint32_t(255.f*opacity)<<24)|color);
    }

    void DrawCombatNotice(d3dlite::Device& dev){
        if(!WorldToolbarAvailable()||chatOpen||game.Combat().dead)return;
        if(darkAuraAiming){
            const bool out=darkAuraPoint&&!DarkAuraInReach(*darkAuraPoint);
            DrawCombatNoticeLabel(dev,out?"Fuera de alcance":"Toca el suelo para lanzar",1.f,out?0x00ffa099:0x00e3caff);
            return;
        }
        if(targetDefeatStarted){
            constexpr unsigned durationMs=1550;
            const auto age=std::uint32_t(frameActorTime-*targetDefeatStarted);
            if(age<durationMs){
                DrawCombatNoticeLabel(dev,"Objetivo derrotado",std::min(1.f,float(durationMs-age)/380.f),0x00ffdb8c);
                return;
            }
            targetDefeatStarted.reset();
        }
        if(!swingWithoutContact)return;
        const auto age=std::uint32_t(frameActorTime-swingWithoutContact->started);
        const auto* target=SelectedActor();
        if(age>=NoContactDurationMs||!target||target->vid!=swingWithoutContact->vid||
           target->generation!=swingWithoutContact->generation||
           !m2::net::IsAttackableMeleeTarget(*target,game.Target())){
            swingWithoutContact.reset();
            return;
        }
        DrawCombatNoticeLabel(dev,"Sin contacto",std::min(1.f,float(NoContactDurationMs-age)/240.f),0x00d5dce6);
    }

    static Rect OffsetDamageBox(Rect box,DamageOffset offset){
        box.x+=offset[0];box.y+=offset[1];
        return box;
    }
    static DamageOffset FindDamageOffset(Rect box,const std::vector<Rect>& occupied,Rect safe){
        constexpr std::array<int,5> columns{0,-1,1,-2,2};
        constexpr std::array<int,5> rows{0,-1,1,-2,2};
        const float horizontal=std::max(46.f,box.w+6);
        for(int row:rows){
            for(int column:columns){
                const DamageOffset offset{column*horizontal,std::max(50.f,box.h*.92f)*row};
                const auto candidate=OffsetDamageBox(box,offset);
                if(candidate.x<safe.x||candidate.y<safe.y||
                   candidate.x+candidate.w>safe.x+safe.w||candidate.y+candidate.h>safe.y+safe.h)continue;
                const auto overlaps=[&](Rect other){
                    return candidate.x<other.x+other.w&&other.x<candidate.x+candidate.w&&
                           candidate.y<other.y+other.h&&other.y<candidate.y+candidate.h;
                };
                if(std::none_of(occupied.begin(),occupied.end(),overlaps))return offset;
            }
        }
        return {};
    }
    // Original Metin2 floating digits: yellow for damage dealt (target_N),
    // red for damage received (damage_N), and their "Miss" images.
    struct DamageGlyph {Sprite sprite;float width=0;};
    std::array<DamageGlyph,22> damageGlyphs{};
    bool damageDigitsReady=false;
    std::string damageDigitsError;
    static constexpr unsigned DamageMissGlyph=20;

    void PrepareDamageDigits(d3dlite::Device& dev){
        damageDigitsReady=false;damageDigitsError.clear();
        constexpr unsigned cellW=128,cellH=64,atlasW=1024,atlasH=256;
        DecodedTexture atlas;atlas.width=atlasW;atlas.height=atlasH;atlas.rgba.assign(atlasW*atlasH*4,0);
        std::array<Rect,22> placed{};
        for(unsigned i=0;i<damageGlyphs.size();++i){
            const std::string name=i<20?std::string(i<10?"target_":"damage_")+std::to_string(i%10):
                                         std::string(i==DamageMissGlyph?"target_miss":"damage_miss");
            std::vector<std::uint8_t> bytes;DecodedTexture decoded;std::string failure;
            if(!AssetBytes("damage/"+name+".dds",bytes,failure,64*1024)||
               !DecodeTexture(bytes.data(),bytes.size(),decoded,failure,cellW*cellH*8)||
               !decoded.width||!decoded.height||decoded.width>cellW||decoded.height>cellH){
                damageDigitsError=name+": "+failure;
                __android_log_print(ANDROID_LOG_WARN,"M2Damage","original digits unavailable: %s",damageDigitsError.c_str());
                return;
            }
            // Trim the transparent columns so digits sit as tightly as on PC.
            unsigned left=decoded.width,right=0;
            for(unsigned y=0;y<decoded.height;++y)for(unsigned x=0;x<decoded.width;++x)
                if(decoded.rgba[(y*decoded.width+x)*4+3]>20){left=std::min(left,x);right=std::max(right,x+1);}
            if(right<=left){left=0;right=decoded.width;}
            const unsigned ox=(i%8)*cellW,oy=(i/8)*cellH;
            for(unsigned y=0;y<decoded.height;++y)
                std::copy_n(decoded.rgba.data()+(y*decoded.width+left)*4,(right-left)*4,atlas.rgba.data()+((oy+y)*atlasW+ox)*4);
            placed[i]={float(ox),float(oy),float(right-left),float(decoded.height)};
        }
        auto& texture=textures["damage-digits"]=Upload(dev,atlas);
        for(unsigned i=0;i<damageGlyphs.size();++i){
            const auto& r=placed[i];
            damageGlyphs[i]={{texture,r.x/atlasW,r.y/atlasH,(r.x+r.w)/atlasW,(r.y+r.h)/atlasH},r.w/r.h};
        }
        damageDigitsReady=true;
    }
    // Width of a run of glyphs drawn at the given height (logical units).
    float DamageGlyphWidth(const std::vector<unsigned>& glyphs,float height)const{
        float w=0;for(auto g:glyphs)w+=damageGlyphs[g].width*height-height*.06f;
        return std::max(0.f,w+height*.06f);
    }
    void DrawDamageGlyphs(d3dlite::Device& dev,const std::vector<unsigned>& glyphs,float center,float baseline,float height,std::uint32_t color)const{
        float x=center-DamageGlyphWidth(glyphs,height)/2;
        for(auto g:glyphs){
            const float w=damageGlyphs[g].width*height;
            Blit(dev,damageGlyphs[g].sprite,{x,baseline-height,w,height},color);
            x+=w-height*.06f;
        }
    }

    // Numbers stay readable during crowded fights: each victim shows at most
    // three stacked numbers (newest at the bottom, older ones smaller and
    // fainter), area hits on non-selected enemies are smaller, and the whole
    // screen shows at most nine at once.
    unsigned damagePopupsDrawn=0,damagePopupsCulled=0;
    void DrawDamagePopups(d3dlite::Device& dev){
        const auto& hits=game.DamagePopups();
        if(hits.empty()){damageOffsets.clear();return;}
        damageOffsets.erase(damageOffsets.begin(),damageOffsets.lower_bound(hits.front().sequence));
        if(damageNumberMode==DamageNumberMode::Hidden||!terrainScene.Ready()||scale<=0)return;
        constexpr char criticalLabel[]="¡Crítico!";
        constexpr unsigned MaxPerVictim=3,MaxVisible=9;
        struct Label {
            std::string text;
            std::vector<unsigned> glyphs;
            float x,baseline,size,glyphHeight;
            std::uint32_t tint;
            bool received,critical;
        };
        std::vector<Label> labels;
        const auto& center=terrainScene.Center();
        const auto tick=m2::net::GameClient::ActorTimeMs();
        const std::uint32_t selected=game.Target().requestedVid;
        const auto safe=HudSafeArea();
        const Rect bounds{(safe[0]-originX)/scale,(safe[1]-originY)/scale,(safe[2]-safe[0])/scale,(safe[3]-safe[1])/scale};
        std::map<std::uint64_t,unsigned> perVictim;
        for(auto it=hits.rbegin();it!=hits.rend();++it){
            const auto& item=*it;
            const auto flags=item.damage.flags;
            const bool avoided=(flags&m2::net::AvoidedDamageFlags)!=0;
            const bool blocked=avoided&&(flags&m2::net::BlockedDamageFlag);
            const bool critical=!avoided&&(flags&m2::net::CriticalDamageFlag);
            if(damageNumberMode==DamageNumberMode::CriticalAndReceived&&!item.received&&!critical)continue;
            const float age=std::uint32_t(tick-item.receivedMs)*.001f;
            const float duration=avoided?.80f:(critical?1.25f:.95f);
            if(age>=duration)continue;
            if(item.received&&!characterView.Ready())continue;
            const std::uint64_t key=item.received?(1ull<<40):item.damage.victimVid;
            auto& count=perVictim[key];
            if(count>=MaxPerVictim||labels.size()>=MaxVisible){++damagePopupsCulled;continue;}
            const unsigned stack=count++;
            const float x=item.received?localPosition.x:item.x-center.baseX;
            const float y=item.received?localPosition.y:item.y-center.baseY;
            float ground=item.received?localHeight:item.z,sx=0,sy=0;
            if(!item.received)WorldHeight(x,y,ground);
            if(!m2::world::ProjectTerrain(terrainView.WorldToClip(),x,-y,ground+(item.received?174:150),sx,sy))continue;
            // Area hits on enemies other than the selected one stay in the background.
            const bool secondary=!item.received&&selected&&item.damage.victimVid!=selected;
            const float progress=age/duration;
            const float rise=(critical?40.f:32.f)*(1.f-(1.f-progress)*(1.f-progress));
            // Entrance: bounce from 35 % with a small overshoot (ease-out-back).
            const float appearT=std::min(1.f,age/(critical?.22f:.17f))-1.f;
            const float appear=1.f+2.70158f*appearT*appearT*appearT+1.70158f*appearT*appearT;
            const float pop=0.f;
            const float entrance=.35f+.65f*appear;
            const float fadeIn=std::min(1.f,age/.06f);
            // Dealt numbers fan out to alternating sides; criticals shake briefly.
            const float side=item.received?0.f:((item.sequence&1)?1.f:-1.f);
            const float drift=side*18.f*(1.f-(1.f-progress)*(1.f-progress));
            const float shake=critical&&age<.24f?std::sin(age*95.f)*4.f*(1.f-age/.24f):0.f;
            const float shrink=(stack?(stack==1?.82f:.68f):1.f)*(secondary?.72f:1.f);
            float fade=fadeIn*std::clamp((duration-age)/.28f,0.f,1.f)*(stack?(stack==1?.78f:.5f):1.f)*(secondary?.72f:1.f);
            const auto alpha=std::uint32_t(255*fade);
            const float size=(avoided?.92f:(critical?1.5f+pop*.2f:1.08f+pop*.1f))*shrink*entrance;
            std::vector<unsigned> glyphs;
            std::string text;
            float glyphHeight=0;
            if(damageDigitsReady&&!blocked){
                if(avoided)glyphs.push_back(item.received?DamageMissGlyph+1:DamageMissGlyph);
                else for(char c:std::to_string(item.damage.amount))glyphs.push_back((item.received?10u:0u)+unsigned(c-'0'));
                glyphHeight=(avoided?28.f:(critical?44.f:32.f))*shrink*entrance;
            }else if(avoided)text=blocked?"Bloqueado":"Falló";
            else text=(item.received?"-":"")+std::to_string(item.damage.amount);
            const std::uint32_t glyphTint=critical?(item.received?0x00ff9a9a:0x00ffb04a):0x00ffffff;
            const auto damageColor=item.received?(critical?0x00ff6057:0x00ffa59c):(critical?0x00ffbd48:0x00fff1d4);
            const auto color=glyphs.empty()?(avoided?0x00d5dce6:damageColor):glyphTint;
            const float bodyHeight=glyphs.empty()?24.f*size:glyphHeight;
            const float bodyWidth=glyphs.empty()?TextWidth(text,size):DamageGlyphWidth(glyphs,glyphHeight);
            // Received numbers sit beside the character so they never cover dealt ones.
            float px=(sx*width-originX)/scale+(item.received?-46.f:0.f)+drift+shake;
            float baseline=(sy*height-originY)/scale-rise-stack*(bodyHeight*.92f+4);
            px=std::clamp(px,bounds.x+bodyWidth/2+6,bounds.x+bounds.w-bodyWidth/2-6);
            baseline=std::clamp(baseline,bounds.y+bodyHeight+30,bounds.y+bounds.h-8);
            labels.push_back({std::move(text),std::move(glyphs),px,baseline,size,glyphHeight,(alpha<<24)|color,item.received&&!avoided,critical&&!stack});
        }
        // Oldest first so the newest number is drawn on top.
        for(auto it=labels.rbegin();it!=labels.rend();++it){
            const auto& label=*it;
            float top=label.baseline-24.f*label.size;
            if(!label.glyphs.empty()){
                DrawDamageGlyphs(dev,label.glyphs,label.x,label.baseline+label.glyphHeight*.08f,label.glyphHeight,label.tint);
                top=label.baseline-label.glyphHeight*.86f;
            }else Text(dev,label.text,label.x,label.baseline,label.size,label.tint);
            if(label.critical)
                Text(dev,criticalLabel,label.x,top-2,.62f,(label.tint&0xff000000)|(label.received?0x00ff7a6e:0x00ffc34d));
            if(label.received)++receivedDamageDraws;
            ++damagePopupsDrawn;
        }
    }

    Sprite experienceOrb{};
    // Original FLY_EXP art: additive yellow glow, glossy core and arrival star.
    Sprite experienceGlow{},experienceCore{},experienceStar{};
    bool experienceArtReady=false;

    void PrepareExperienceOrb(d3dlite::Device& dev){
        DecodedTexture glow;
        glow.width=glow.height=32;
        glow.rgba.resize(glow.width*glow.height*4);
        for(unsigned y=0;y<glow.height;++y){
            for(unsigned x=0;x<glow.width;++x){
                const float radius=std::hypot(x-15.5f,y-15.5f)/16.f;
                const float falloff=std::max(0.f,1.f-radius);
                auto* pixel=glow.rgba.data()+4*(y*glow.width+x);
                pixel[0]=255;pixel[1]=std::uint8_t(173+82*falloff);
                pixel[2]=std::uint8_t(45+189*falloff);
                pixel[3]=std::uint8_t(255*std::min(1.f,falloff*falloff*1.75f));
            }
        }
        auto& texture=textures["experience-orb"]=Upload(dev,glow);
        experienceOrb={texture,0,0,1,1};
        experienceArtReady=false;
        const auto load=[&](const char* name,Sprite& out){
            std::vector<std::uint8_t> bytes;DecodedTexture decoded;std::string failure;
            if(!AssetBytes(std::string("expfx/")+name,bytes,failure,256*1024)||
               !DecodeTexture(bytes.data(),bytes.size(),decoded,failure,256*256*4)||!decoded.width||!decoded.height){
                __android_log_print(ANDROID_LOG_WARN,"M2Exp","original EXP art unavailable: %s %s",name,failure.c_str());
                return false;
            }
            out={textures[std::string("expfx-")+name]=Upload(dev,decoded),0,0,1,1};
            return true;
        };
        experienceArtReady=load("ga_piece_yellow.dds",experienceGlow)&&load("ga_energy_center_yellow.dds",experienceCore)&&
                           load("ga_center_small_yellow.dds",experienceStar);
    }
    void AdditiveBlend(d3dlite::Device& dev,bool on)const{
        dev.SetRenderState(d3dlite::D3DRS_DESTBLEND,on?d3dlite::D3DBLEND_ONE:d3dlite::D3DBLEND_INVSRCALPHA);
    }
    void SpinBlit(d3dlite::Device& dev,const Sprite& sprite,float cx,float cy,float size,float angle,std::uint32_t color)const{
        if(uiOpacity<1.f)color=(color&0x00ffffff)|(std::uint32_t(float(color>>24)*uiOpacity)<<24);
        const float x=originX+cx*scale,y=originY+cy*scale,h=size*scale*.5f;
        const float c=std::cos(angle)*h,s=std::sin(angle)*h;
        const Vertex quad[]={{x-c+s,y-s-c,0,1,color,sprite.l,sprite.t},{x+c+s,y+s-c,0,1,color,sprite.r,sprite.t},
                             {x-c-s,y-s+c,0,1,color,sprite.l,sprite.b},{x+c-s,y+s+c,0,1,color,sprite.r,sprite.b}};
        dev.SetTexture(0,sprite.texture.id);dev.DrawPrimitiveUP(d3dlite::D3DPT_TRIANGLESTRIP,2,quad,sizeof(Vertex));
    }
    static constexpr unsigned ExpOrbCount=7,ExpOrbDelayMs=45,ExpFlightMs=880,ExpGlowMs=360;
    static constexpr unsigned ExpArrivalMs=ExpFlightMs+(ExpOrbCount-1)*ExpOrbDelayMs;
    // Milliseconds since the first orb of the most recent kill reached the character, or ~0u.
    std::uint32_t ExperienceArrivalAge()const{
        const auto tick=m2::net::GameClient::ActorTimeMs();
        std::uint32_t best=~0u;
        for(const auto& item:game.ExperienceFlights()){
            const auto age=std::uint32_t(tick-item.receivedMs);
            if(age>=ExpFlightMs)best=std::min(best,age-ExpFlightMs);
        }
        return best;
    }
    // Position of orb i at normalized time t: a radial burst out of the enemy
    // that curls into a homing spiral towards the character.
    struct ExpPath {float x,y,sourceZ,targetZ,seed;};
    void ExpOrbAt(const ExpPath& p,unsigned i,float t,float& wx,float& wy,float& wz)const{
        const float travel=t*t*(1.6f-.6f*t);
        const float angle=p.seed+i*6.2831853f/ExpOrbCount+t*5.2f;
        const float burst=(58.f+(i%3)*14.f)*std::sin(3.1415926f*std::min(1.f,t*1.25f))*(1.f-travel);
        wx=p.x+(localPosition.x-p.x)*travel+std::cos(angle)*burst;
        wy=p.y+(localPosition.y-p.y)*travel+std::sin(angle)*burst;
        wz=p.sourceZ+(p.targetZ-p.sourceZ)*travel+(70.f+(i%4)*18.f)*4*t*(1-t);
    }

    void DrawExperienceFlights(d3dlite::Device& dev)const{
        if(!terrainScene.Ready()||!characterView.Ready()||scale<=0)return;
        const auto& center=terrainScene.Center();
        const auto tick=m2::net::GameClient::ActorTimeMs();
        const float targetZ=localHeight+96.f;
        const auto project=[&](float x,float y,float z,float& px,float& py){
            float sx=0,sy=0;
            if(!m2::world::ProjectTerrain(terrainView.WorldToClip(),x,-y,z,sx,sy))return false;
            px=(sx*width-originX)/scale;py=(sy*height-originY)/scale;return true;
        };
        std::vector<std::pair<ExpPath,std::uint32_t>> active;
        for(const auto& item:game.ExperienceFlights()){
            const auto age=std::uint32_t(tick-item.receivedMs);
            if(age>=ExpArrivalMs+ExpGlowMs)continue;
            ExpPath path{item.x-center.baseX,item.y-center.baseY,0,targetZ,float(item.receivedMs%628)*.01f};
            float ground=item.z;WorldHeight(path.x,path.y,ground);
            path.sourceZ=ground+60.f;
            active.emplace_back(path,age);
        }
        if(active.empty())return;
        // All orbs use device sprites. Blend changes flush glow and core
        // batches in order before the final additive burst.
        dev.BeginUiPass();
        if(experienceArtReady)AdditiveBlend(dev,true);
        for(const auto& [path,age]:active){
            for(unsigned i=0;i<ExpOrbCount;++i){
                const auto launch=i*ExpOrbDelayMs;
                if(age<launch||age>=launch+ExpFlightMs)continue;
                const float t=float(age-launch)/ExpFlightMs;
                const float fadeIn=std::min(1.f,t*8.f);
                // A short comet tail from earlier samples of the same path.
                for(int k=2;k>=0;--k){
                    const float tk=t-k*.03f;
                    if(tk<0)continue;
                    float wx,wy,wz,px,py;
                    ExpOrbAt(path,i,tk,wx,wy,wz);
                    if(!project(wx,wy,wz,px,py))continue;
                    const float trail=1.f-k/3.f;
                    const float size=(experienceArtReady?15.f:11.f)*(.6f+.4f*trail)*(1.f-.25f*t);
                    const auto alpha=std::uint32_t(140*fadeIn*trail*(k?.4f:1.f));
                    Blit(dev,experienceArtReady?experienceGlow:experienceOrb,{px-size/2,py-size/2,size,size},(alpha<<24)|0xffffff);
                }
            }
        }
        if(experienceArtReady){
            // Glossy cores drawn over the glow with normal blending.
            AdditiveBlend(dev,false);
            for(const auto& [path,age]:active){
                for(unsigned i=0;i<ExpOrbCount;++i){
                    const auto launch=i*ExpOrbDelayMs;
                    if(age<launch||age>=launch+ExpFlightMs)continue;
                    const float t=float(age-launch)/ExpFlightMs;
                    float wx,wy,wz,px,py;
                    ExpOrbAt(path,i,t,wx,wy,wz);
                    if(!project(wx,wy,wz,px,py))continue;
                    const float size=6.f*(1.f-.3f*t);
                    Blit(dev,experienceCore,{px-size/2,py-size/2,size,size},(std::uint32_t(190*std::min(1.f,t*8.f))<<24)|0xffffff);
                }
            }
            AdditiveBlend(dev,true);
        }
        // Arrival: a rotating star burst on the character's chest.
        float px,py;
        if(project(localPosition.x,localPosition.y,targetZ,px,py)){
            for(const auto& [path,age]:active){
                if(age<ExpFlightMs)continue;
                const float t=std::min(1.f,float(age-ExpFlightMs)/float(ExpArrivalMs+ExpGlowMs-ExpFlightMs));
                const auto alpha=std::uint32_t(120*std::sin(3.1415926f*t));
                if(experienceArtReady)SpinBlit(dev,experienceStar,px,py,22.f+24.f*t,t*2.4f,(alpha<<24)|0xffffff);
                else Blit(dev,experienceOrb,{px-11-11*t,py-11-11*t,22+22*t,22+22*t},(alpha<<24)|0xffffff);
            }
        }
        if(experienceArtReady)AdditiveBlend(dev,false);
        dev.EndUiPass();
    }
