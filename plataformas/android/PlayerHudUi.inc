    std::array<float,4> HudSafeArea()const{
        if(systemInsetsKnown)return {float(systemInsets[0]),float(systemInsets[1]),
                                     float(width-systemInsets[2]),float(height-systemInsets[3])};
        return {float(safeContent.left),float(safeContent.top),float(safeContent.right),float(safeContent.bottom)};
    }
    m2::ui::PlayerHudLayout HudLayout()const{const auto s=HudSafeArea();return m2::ui::MakePlayerHudLayout(s[0],s[1],s[2],s[3],scale*SettingValue(Setting::Hud)/100.f);}
    Rect HudRect(m2::ui::HudBox r)const{return {(r.x-originX)/scale,(r.y-originY)/scale,r.w/scale,r.h/scale};}
    void PreparePlayerHud(){
        std::vector<std::uint8_t> bytes;std::string failure;
        if(!AssetBytes("player-hud-es.json",bytes,failure,4096))throw std::runtime_error(failure);
        rapidjson::Document d;d.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(d.HasParseError()||!d.IsObject()||!d.HasMember("format")||!d["format"].IsString()||std::string(d["format"].GetString())!="m2-player-hud-labels-v1")throw std::runtime_error("Etiquetas del HUD incompatibles");
        unsigned i=0;for(const auto* key:{"level","hp","sp","exp"}){
            if(!d.HasMember(key)||!d[key].IsString()||!d[key].GetStringLength()||d[key].GetStringLength()>24)throw std::runtime_error("Etiqueta del HUD inválida");
            hudLabels[i++]=d[key].GetString();
        }
        hudTextRevision=~0u;hudTextReady=false;hudTexts={};hudDraws=0;
    }
    std::array<double,4> hudOrbFrom{},hudOrbTo{};
    std::uint32_t hudOrbLevel=0;
    std::chrono::steady_clock::time_point hudOrbStarted{};
    std::array<double,4> AnimatedOrbs(std::chrono::steady_clock::time_point now)const{
        const auto t=std::clamp(std::chrono::duration<double>(now-hudOrbStarted).count()/.32,0.,1.);
        const double ease=t*(2.-t);
        auto result=hudOrbTo;
        for(unsigned i=0;i<result.size();++i)result[i]=hudOrbFrom[i]+(result[i]-hudOrbFrom[i])*ease;
        return result;
    }
    void SyncPlayerHud(){
        const auto& h=game.PlayerHud();
        if(hudTextRevision==h.revision&&hudTextReady==h.ready)return;
        const auto now=std::chrono::steady_clock::now();
        if(!hudTextReady||h.level!=hudOrbLevel){
            hudOrbFrom=hudOrbTo=h.experienceOrbs;hudOrbLevel=h.level;hudOrbStarted=now;
        }else if(hudOrbTo!=h.experienceOrbs){
            hudOrbFrom=AnimatedOrbs(now);hudOrbTo=h.experienceOrbs;hudOrbStarted=now;
        }
        hudTextRevision=h.revision;hudTextReady=h.ready;
        if(!h.ready){hudTexts={};return;}
        const auto value=[](const m2::ui::HudGauge& g){return g.known?std::to_string(std::max(0,g.current))+" / "+std::to_string(g.maximum):std::string("--");};
        hudTexts[0]=hudLabels[0]+" "+std::to_string(h.level);hudTexts[1]=hudLabels[1]+" "+value(h.hp);hudTexts[2]=hudLabels[2]+" "+value(h.sp);
        std::ostringstream percent;percent.setf(std::ios::fixed);percent.precision(2);percent<<h.experienceFill*100;
        hudTexts[3]=hudLabels[3]+" "+percent.str()+"%";
    }
    void HudText(d3dlite::Device& dev,const std::string& text,m2::ui::HudBox physical)const {
        const auto r=HudRect(physical);const float nativeWidth=TextWidth(text);
        const float fontScale=std::min(r.h*.78f/24.f,nativeWidth>0?std::max(0.f,r.w-4)/nativeWidth:0.f);
        if(fontScale<=0)return;
        const float x=r.x+r.w/2,y=r.y+r.h*.82f;
        Text(dev,text,x+1,y+1,fontScale,0xe8181411);
        Text(dev,text,x,y,fontScale);
    }
    void HudFill(d3dlite::Device& dev,const std::string& key,m2::ui::HudBox box,double amount,bool vertical=false)const {
        if(amount<=0)return;const float fill=std::clamp(float(amount),0.f,1.f);auto sprite=sprites.at(key);
        if(vertical){sprite.t=sprite.b-(sprite.b-sprite.t)*fill;box.y+=box.h*(1-fill);box.h*=fill;}
        else{sprite.r=sprite.l+(sprite.r-sprite.l)*fill;box.w*=fill;}
        Blit(dev,sprite,HudRect(box));
    }
    Rect LowHealthRect()const{
        const auto button=SkillsButtonRect();
        return {button.x,button.y+button.h+8,146,37};
    }
    Rect CompassRect()const{
        if(scale<=0||!CanRecenterCamera()||!game.PlayerHud().ready)return {};
        const auto column=CameraCenterButton();
        const auto status=WorldStatusRect();
        const m2::ui::HudBox statusBox{originX+status.x*scale,originY+status.y*scale,status.w*scale,status.h*scale};
        const auto box=m2::ui::MakeCompassLayout(statusBox,originX+column.x*scale,
                                                HudSafeArea()[1],width/2.f,scale);
        return HudRect(box);
    }
    mutable m2::ui::ArenaHud arenaHud;
    const m2::ui::ArenaHud& ArenaDisplay(const m2::net::GuildWarStatus& war)const{
        arenaHud.Update(war.type,war.ours,war.theirs,game.World().carryingWarFlag&&!game.Combat().dead);
        return arenaHud;
    }
    void DrawCompass(d3dlite::Device& dev)const{
        const auto box=CompassRect();
        if(box.w<=0)return;
        const float center=box.x+box.w/2;
        const float bearing=camera.ViewBearing();
        ThinBoard(dev,box);
        if(DrawWarHud(dev,box))return;
        const auto* war=game.Social().ArenaWar(terrainScene.Center().mapName);
        if(war){
            const auto& hud=ArenaDisplay(*war);
            const auto fit=[&](const std::string& text,float size){
                return std::min(size,(box.w-20)/std::max(1.f,TextWidth(text)));
            };
            const auto color=hud.ours>hud.theirs?0xffa1efbf:hud.ours<hud.theirs?0xffffaa8d:0xffffffff;
            Text(dev,hud.title,center,box.y+18,fit(hud.title,.60f),hud.carrying?0xff9cf8ad:0xffffe1a4);
            Text(dev,hud.score,center,box.y+35,fit(hud.score,.66f),color);
            if(hudArtReady&&hud.goal){
                // Pair of mirrored tracks, aligned with our score on the left.
                const float span=box.w*.5f-16.f;
                const float bottom=box.y+box.h-7.f;
                const auto track=[&](float left,float fill,bool right){
                    Blit(dev,hudGloss,{left,bottom,span,2.5f},0xff594c40);
                    const auto length=span*fill;
                    if(length>0)Blit(dev,hudGloss,{right?left+span-length:left,bottom,length,2.5f},
                                     right?0xffed896a:0xff71e5b1);
                };
                track(center-span-4,hud.ourProgress,false);
                track(center+4,hud.rivalProgress,true);
            }
            return;
        }
        if(const auto* rival=DuelNotice()){
            DrawSprite(dev,duelNoticePressed==rival->vid?"button_over":"button",box);
            const auto title=rival->duel==m2::net::DuelState::Revenge?"Ver revancha":"Ver desafío";
            Text(dev,title,center,box.y+20,.64f,0xffffdc99);
            const auto name=rival->name.empty()?std::string("Rival"):rival->name;
            const float size=std::min(.60f,(box.w-24)/std::max(1.f,TextWidth(name)));
            Text(dev,name,center,box.y+38,size,0xfff4f0e7);
            return;
        }
        Text(dev,std::to_string(int(std::lround(bearing))%360)+"°",center,box.y+18,.62f,0xffffe1a4);
        constexpr std::array<const char*,8> directions{{"N","NE","E","SE","S","SO","O","NO"}};
        const int nearest=int(std::lround(bearing/45));
        for(int i=nearest-2;i<=nearest+2;++i){
            const float delta=i*45.f-bearing;
            if(std::abs(delta)>78.f)continue;
            const float x=center+delta;
            const auto color=i==nearest?0xffffe1a4:0xffc0b9a9;
            Text(dev,directions[(i+8)%8],x,box.y+37,.59f,color);
        }
    }
    // Mobile player frame: portrait in the metal orb, level badge, large
    // glossy life/mana bars with readable numbers, stamina and a gold EXP bar
    // split in the original four quarters.
    Sprite hudGloss{},hudRound{},hudRing{},hudVignette{};
    bool hudArtReady=false;
    float hudHpShown=-1,hudHpTrail=0,hudSpShown=-1,hudExpShown=-1;
    std::uint32_t hudExpLevel=0;
    std::chrono::steady_clock::time_point hudHpTrailHold{},hudLastFrame{};
    void PrepareHudArt(d3dlite::Device& dev){
        DecodedTexture gloss;gloss.width=4;gloss.height=32;gloss.rgba.assign(4*32*4,255);
        for(unsigned y=0;y<32;++y){
            const float t=y/31.f;
            // Bright top highlight, even body, darker base: reads as a rounded tube.
            float v=t<.12f?1.f:t<.45f?.93f-.15f*(t-.12f)/.33f:.78f-.30f*(t-.45f)/.55f;
            if(y==1)v=1.f;
            for(unsigned x=0;x<4;++x){auto* p=gloss.rgba.data()+(y*4+x)*4;p[0]=p[1]=p[2]=std::uint8_t(255*v);}
        }
        hudGloss={textures["hud-gloss"]=Upload(dev,gloss),0,0,1,1};
        const auto rounded=[&](bool ring){
            DecodedTexture out;out.width=out.height=32;out.rgba.assign(32*32*4,255);
            for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x){
                const float qx=std::max(0.f,std::abs(x+.5f-16.f)-6.f),qy=std::max(0.f,std::abs(y+.5f-16.f)-6.f);
                const float d=std::hypot(qx,qy)-10.f; // signed distance to a radius-10 rounded square
                float a=std::clamp(.5f-d,0.f,1.f);
                if(ring)a*=std::clamp(d+2.5f,0.f,1.f);
                out.rgba[(y*32+x)*4+3]=std::uint8_t(255*a);
            }
            return out;
        };
        hudRound={textures["hud-round"]=Upload(dev,rounded(false)),0,0,1,1};
        hudRing={textures["hud-ring"]=Upload(dev,rounded(true)),0,0,1,1};
        DecodedTexture vignette;vignette.width=vignette.height=64;vignette.rgba.assign(64*64*4,0);
        for(unsigned y=0;y<64;++y)for(unsigned x=0;x<64;++x){
            const float r=std::hypot((x+.5f-32.f)/32.f,(y+.5f-32.f)/32.f);
            const float t=std::clamp((r-.55f)/.6f,0.f,1.f);
            vignette.rgba[(y*64+x)*4+3]=std::uint8_t(215*t*t*(3-2*t));
        }
        hudVignette={textures["hud-vignette"]=Upload(dev,vignette),0,0,1,1};
        hudArtReady=true;
    }
    // Nine-slice of a 32x32 rounded texture with 12 px corners.
    void NineSlice(d3dlite::Device& dev,const Sprite& s,Rect r,float corner,std::uint32_t color)const{
        corner=std::min({corner,r.w/2,r.h/2});
        const float u=12.f/32.f;
        const float xs[4]={r.x,r.x+corner,r.x+r.w-corner,r.x+r.w},ys[4]={r.y,r.y+corner,r.y+r.h-corner,r.y+r.h};
        const float us[4]={0,u,1-u,1};
        QuadBatch pieces(*this,dev,s.texture);
        for(unsigned j=0;j<3;++j)for(unsigned i=0;i<3;++i){
            if(xs[i+1]-xs[i]<=0||ys[j+1]-ys[j]<=0)continue;
            pieces.Add({s.texture,us[i],us[j],us[i+1],us[j+1]},{xs[i],ys[j],xs[i+1]-xs[i],ys[j+1]-ys[j]},color);
        }
        pieces.Flush();
    }
    struct MobileHudLayout {Rect bounds,panel,portrait,level,hp,sp,stamina,exp;float unit=0;};
    MobileHudLayout MobileHud()const{
        MobileHudLayout l;
        if(scale<=0)return l;
        const auto safe=HudSafeArea();
        const float u=SettingValue(Setting::Hud)/100.f;
        const float x=(safe[0]-originX)/scale+12,y=(safe[1]-originY)/scale+8;
        l.unit=u;
        l.portrait={x,y,84*u,84*u};
        l.panel={x+42*u,y+6*u,312*u,86*u};
        l.bounds={x,y,354*u,94*u};
        const float bx=x+80*u,bw=272*u;
        l.hp={bx,y+6*u,bw,30*u};
        l.sp={bx,y+34*u,bw,26*u};
        l.stamina={bx+22*u,y+59*u,bw-37*u,6*u};
        l.exp={bx,y+65*u,bw,25*u};
        l.level={x+12*u,y+70*u,60*u,22*u};
        return l;
    }
    void HudBar(d3dlite::Device& dev,Rect r,double fill,std::uint32_t color,double trail=0,std::uint32_t frame=0xffb39560)const{
        const float radius=std::min(8.f,r.h/2);
        NineSlice(dev,hudRound,r,radius,0xd8120e0b);
        const float inset=std::max(1.5f,r.h*.1f);
        const Rect inner{r.x+inset,r.y+inset,r.w-2*inset,r.h-2*inset};
        if(trail>fill)Blit(dev,hudGloss,{inner.x+inner.w*float(fill),inner.y,inner.w*float(trail-fill),inner.h},0xffe0a442);
        if(fill>0)Blit(dev,hudGloss,{inner.x,inner.y,inner.w*float(std::clamp(fill,0.,1.)),inner.h},color);
        NineSlice(dev,hudRing,r,radius,frame);
    }
    // Original art: stone Board for windows, ThinBoard for inner cards.
    void UiPanel(d3dlite::Device& dev,Rect r,float radius=18,std::uint32_t fill=0xf00e0b09,std::uint32_t rim=0xffb39560)const{
        if(radius>=18||r.w<40||r.h<40){if(r.w>=64&&r.h>=64)Board(dev,r);else UiField(dev,r,false);return;}
        ThinBoard(dev,r);
        (void)fill;(void)rim;
    }
    // Three-slice stretch of an original sub image: caps keep their aspect.
    void Slice3(d3dlite::Device& dev,const Sprite& s,Rect r,float capPixels,std::uint32_t color=0xffffffff)const{
        const float srcW=(s.r-s.l)*s.texture.w,srcH=(s.b-s.t)*s.texture.h;
        if(srcW<=0||srcH<=0)return;
        const float cap=std::min(r.w/2,capPixels*r.h/srcH),uc=(s.r-s.l)*capPixels/srcW;
        Blit(dev,{s.texture,s.l,s.t,s.l+uc,s.b},{r.x,r.y,cap,r.h},color);
        Blit(dev,{s.texture,s.l+uc,s.t,s.r-uc,s.b},{r.x+cap,r.y,r.w-2*cap,r.h},color);
        Blit(dev,{s.texture,s.r-uc,s.t,s.r,s.b},{r.x+r.w-cap,r.y,cap,r.h},color);
    }
    void UiField(d3dlite::Device& dev,Rect r,bool focused)const{
        EnamelBar(dev,r,focused?Enamel::Focus:Enamel::Field);
    }
    void ButtonLabel(d3dlite::Device& dev,Rect r,const std::string& label,float size,std::uint32_t color)const{
        const float w=TextWidth(label,size);
        if(w>r.w-14)size*=(r.w-14)/w;
        const float baseline=r.y+r.h/2+8.5f*size;
        Text(dev,label,r.x+r.w/2,baseline,size,color);
    }
    void PillButton(d3dlite::Device& dev,Rect r,const std::string& label,bool pressed,bool active=false,bool enabled=true,float size=.66f)const{
        EnamelBar(dev,r,pressed?Enamel::Red:active?Enamel::Active:Enamel::Bronze,enabled?0xffffffff:0xff7a7a7a);
        ButtonLabel(dev,r,label,size,!enabled?0xffaaa398:active||pressed?0xffffebaf:0xffffedcf);
    }
    void TabButton(d3dlite::Device& dev,Rect r,const std::string& label,bool pressed,bool active,bool enabled=true,float size=.7f)const{
        PillButton(dev,r,label,pressed,active,enabled,size);
    }
    // Round icon-free button (for "+" and the close "X").
    // "+" uses the original btn_bigplus; "X" the original close button.
    void RoundButton(d3dlite::Device& dev,Rect r,const std::string& glyph,bool pressed,bool enabled=true,bool focused=false)const{
        const bool close=glyph=="X";
        const char* key=close?(pressed?"target_close_down":focused?"target_close_over":"target_close"):
                              (pressed?"bigplus_down":focused?"bigplus_over":"bigplus");
        const auto* s=FindSprite(key);
        if(!s){NpcButton(dev,r,glyph,pressed||focused);return;}
        if(close){
            const float side=std::min(r.w,r.h);
            Blit(dev,Jade(454,444,96,96),{r.x+(r.w-side)/2,r.y+(r.h-side)/2,side,side},pressed?0xffc7af89:0xffffffff);
            return;
        }
        Blit(dev,*s,r,enabled?0xffffffff:0xff5c5c5c);
    }
    void HudValueText(d3dlite::Device& dev,const std::string& text,Rect r,float size)const{
        const float w=TextWidth(text,size);
        if(w>r.w-8)size*=(r.w-8)/w;
        const float baseline=r.y+r.h/2+8.5f*size;
        Text(dev,text,r.x+r.w/2+1,baseline+1,size,0xf0000000);
        Text(dev,text,r.x+r.w/2,baseline,size,0xfffff4dc);
    }
    void DrawMobileHud(d3dlite::Device& dev){
        const auto& h=game.PlayerHud();
        const auto l=MobileHud();
        if(!h.ready||l.unit<=0||!hudArtReady)return;
        const float u=l.unit;
        const auto now=std::chrono::steady_clock::now();
        const float dt=hudLastFrame.time_since_epoch().count()?std::clamp(std::chrono::duration<float>(now-hudLastFrame).count(),0.f,.1f):0.f;
        hudLastFrame=now;
        const auto approach=[&](float& shown,float target,float speed){
            if(shown<0)shown=target;else shown+=(target-shown)*std::min(1.f,dt*speed);
        };
        // Life: the bar follows quickly; lost life lingers in amber, then drains.
        const float hp=float(h.hp.fill);
        if(hudHpShown<0){hudHpShown=hudHpTrail=hp;}
        if(hp<hudHpShown-.0005f&&hudHpTrail<hudHpShown)hudHpTrail=hudHpShown;
        if(hp<hudHpShown-.0005f)hudHpTrailHold=now+std::chrono::milliseconds(380);
        approach(hudHpShown,hp,14.f);
        if(now>=hudHpTrailHold)hudHpTrail=std::max(hudHpShown,hudHpTrail-dt*.9f);
        if(hudHpTrail<hudHpShown)hudHpTrail=hudHpShown;
        approach(hudSpShown,float(h.sp.fill),12.f);
        // EXP only animates upwards; a level up or any drop snaps straight away.
        const float expFill=std::clamp(float(h.experienceFill),0.f,1.f);
        if(h.level!=hudExpLevel||hudExpShown<0||expFill<hudExpShown){hudExpLevel=h.level;hudExpShown=expFill;}
        else approach(hudExpShown,expFill,6.f);

        Blit(dev,Jade(0,540,604,100),l.panel,0xeaffffff);
        Medal(dev,l.portrait,0);
        const auto race=game.World().race;
        const float pad=l.portrait.w*.17f;
        const Rect face{l.portrait.x+pad,l.portrait.y+pad,l.portrait.w-2*pad,l.portrait.h-2*pad};
        if(race<8)ControlDisc(dev,sprites.at("face"+std::to_string(race)),face,0xffffffff);
        const bool low=h.LowHealth();
        if(low){
            const float pulse=.5f+.5f*std::sin(float(frameActorSeconds)*7.f);
            ControlDisc(dev,hudRound,face,(std::uint32_t(70+70*pulse)<<24)|0xd02020);
        }
        // Level badge.
        EnamelBar(dev,l.level,Enamel::Active);
        HudValueText(dev,"Nv. "+std::to_string(h.level),l.level,.58f*u);

        const auto value=[](const m2::ui::HudGauge& g){return g.known?std::to_string(std::max(0,g.current))+" / "+std::to_string(g.maximum):std::string("--");};
        const auto hpTint=low?0xffff8585u:0xffffffffu;
        JewelGauge(dev,l.hp,Resource::Life,hudHpShown,hudHpTrail,hpTint);
        HudValueText(dev,value(h.hp),l.hp,.63f*u);
        JewelGauge(dev,l.sp,Resource::Mana,hudSpShown);
        HudValueText(dev,value(h.sp),l.sp,.57f*u);
        HudBar(dev,l.stamina,h.stamina.fill,0xff69d7b0,0,0x99b39560);
        const auto arrival=ExperienceArrivalAge();
        const float flash=arrival<700?1.f-arrival/700.f:0.f;
        JewelGauge(dev,l.exp,Resource::Experience,hudExpShown,0,0xffffffff,flash);
        std::ostringstream percent;percent.setf(std::ios::fixed);percent.precision(2);percent<<h.experienceFill*100;
        HudValueText(dev,"EXP "+percent.str()+"%",l.exp,.54f*u);
        ++hudDraws;
    }
    void DrawPlayerHud(d3dlite::Device& dev){
        const auto& h=game.PlayerHud();const auto l=HudLayout();if(!h.ready||l.unit<=0)return;
        if(hudArtReady)DrawMobileHud(dev);
        else{
        DrawSprite(dev,"hud_board",HudRect(l.gauges));DrawSprite(dev,"hud_exp_board",HudRect(l.experience));
        const auto frame=std::to_string(1+unsigned(std::fmod(std::max(0.,frameActorSeconds)*10.,7.)));
        HudFill(dev,"hud_hp_"+frame,l.hp,h.hp.fill);HudFill(dev,"hud_sp_"+frame,l.sp,h.sp.fill);HudFill(dev,"hud_st_"+frame,l.stamina,h.stamina.fill);
        const auto now=std::chrono::steady_clock::now();
        const auto orbs=AnimatedOrbs(now);
        for(unsigned i=0;i<4;++i)HudFill(dev,"hud_exp_point",l.orbs[i],orbs[i],true);
        HudText(dev,hudTexts[0],l.heading);HudText(dev,hudTexts[1],l.hp);HudText(dev,hudTexts[2],l.sp);
        HudText(dev,hudTexts[3],l.experienceText);++hudDraws;
        }
        if(h.LowHealth()){
            const auto alert=LowHealthRect();
            ThinBoard(dev,alert);
            Text(dev,"Vida baja",alert.x+alert.w/2,alert.y+25,.74f,0xffffafa5);
        }
        if(!questTravel&&!ShowDirectRoute()&&!WorldActionModal()&&!NpcModal()&&!ItemOverlay()&&!skillsOpen&&!chatOpen){
            const auto approach=LootApproachNotice();
            const auto receipt=approach.empty()&&movementMessage.empty()?LootReceiptNotice():std::string{};
            const auto& message=!approach.empty()?approach:receipt.empty()?movementMessage:receipt;
            if(message.empty())return;
            const float font=std::min(.65f,596.f/std::max(1.f,TextWidth(message)));
            const float w=TextWidth(message,font)+24;const Rect hint{512-w/2,MenuBarTop()-41,w,34};
            ThinBoard(dev,hint);Text(dev,message,512,hint.y+24,font,receipt.empty()?0xffffe9bc:0xffc8edd2);
        }
    }
    void HudDiagnostics(std::ostringstream& json)const{
        const auto& h=game.PlayerHud();
        json<<",\"hud_ready\":"<<(h.ready?"true":"false")<<",\"hud_revision\":"<<h.revision<<",\"hud_draws\":"<<hudDraws
            <<",\"hud_low_health\":"<<(h.LowHealth()?"true":"false")
            <<",\"received_damage_draws\":"<<receivedDamageDraws<<",\"damage_digits_ready\":"<<(damageDigitsReady?"true":"false")
            <<",\"hud_level\":"<<h.level<<",\"hud_hp\":"<<h.hp.current<<",\"hud_max_hp\":"<<h.hp.maximum<<",\"hud_hp_fill\":"<<h.hp.fill
            <<",\"hud_sp\":"<<h.sp.current<<",\"hud_max_sp\":"<<h.sp.maximum<<",\"hud_sp_fill\":"<<h.sp.fill
            <<",\"hud_exp\":"<<h.experience<<",\"hud_next_exp\":"<<h.nextExperience<<",\"hud_exp_fill\":"<<h.experienceFill<<",\"hud_exp_orbs\":[";
        for(unsigned i=0;i<4;++i){if(i)json<<',';json<<h.experienceOrbs[i];}
        const auto safe=HudSafeArea();const auto status=WorldStatusRect();json<<"],\"hud_bounds\":["<<originX+status.x*scale<<','<<originY+status.y*scale<<','<<status.w*scale<<','<<status.h*scale<<"],\"hud_mobile\":"<<(hudArtReady?"true":"false")<<",\"damage_popups_drawn\":"<<damagePopupsDrawn<<",\"damage_popups_culled\":"<<damagePopupsCulled<<",\"experience_art_ready\":"<<(experienceArtReady?"true":"false")<<",\"hud_safe_area\":["<<safe[0]<<','<<safe[1]<<','<<safe[2]<<','<<safe[3]<<']';
    }
