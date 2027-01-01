#include <m2/effects/SwordShotFlight.h>
#include <m2/assets/TextureDecoder.h>
#include <m2/effects/BakedEffect.h>
#include <m2/effects/ParticleAttachment.h>
#include <m2/effects/DarkProtection.h>
#include <m2/effects/FlameSpiritOrbit.h>
#include <m2/effects/FlameSpiritFlight.h>
#include <m2/effects/EffectMesh.h>
#include <m2/effects/ShamanProjectileFlight.h>
#include <m2/net/OffensiveSkill.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace {
using namespace m2::effects;
using Bytes=std::vector<unsigned char>;

void Need(bool pass,const char* reason){
    if(!pass)throw std::runtime_error(reason);
}

Bytes Read(const std::filesystem::path& path){
    std::ifstream file(path,std::ios::binary);
    Need(bool(file),"Missing particle fixture");
    return Bytes(std::istreambuf_iterator<char>(file),{});
}

std::array<float,3> CheckSequence(Bytes raw){
    BakedEffect effect;
    std::string error;
    Need(DecodeBakedEffect(raw.data(),raw.size(),effect,error),"Original Pulso sequence rejected");
    Need(effect.framesPerSecond==60&&effect.textureCount==4,"Wrong original effect sampling");
    Need(SampleBakedEffect(effect,.45).empty()&&SampleBakedEffect(effect,1.50).empty(),"Particles outside their original phases");
    unsigned mask=0,chargeMask=0,swingMask=0,peak=0;
    bool stretched=false,facing=false;
    std::array<float,3> chargeOrigin{};
    for(unsigned tick=0;tick<202;++tick){
        const auto seconds=tick/120.;
        const auto particles=SampleBakedEffect(effect,seconds);
        peak=std::max(peak,static_cast<unsigned>(particles.size()));
        for(const auto& q:particles){
            mask|=1u<<q.texture;
            if(seconds<.957016)chargeMask|=1u<<q.texture;
            if(seconds>.957016)swingMask|=1u<<q.texture;
            if(q.facing==ParticleFacing::Stretch)stretched|=std::abs(q.displacement[1])>1;
            facing|=q.facing==ParticleFacing::Camera;
            if(q.texture==1&&seconds>.55&&seconds<.65)chargeOrigin={q.x,q.y,q.z};
        }
    }
    Need(mask==15&&chargeMask==7&&(swingMask&8)&&peak>20&&peak<=52,"Missing original emissive layers or cap");
    Need(stretched&&facing&&std::abs(chargeOrigin[2])>20,"Missing particle motion or torso anchor");
    constexpr unsigned frame=42;
    const auto halfway=SampleBakedEffect(effect,(frame+.5)/effect.framesPerSecond);
    bool interpolated=false;
    for(const auto& before:effect.frames[frame]){
        const auto& next=effect.frames[frame+1];
        const auto later=std::find_if(next.begin(),next.end(),[&](const auto& e){return e.id==before.id;});
        if(later==next.end())continue;
        const auto& a=before.particle;
        const auto& b=later->particle;
        if(a.facing!=ParticleFacing::Stretch||a.color[3]<=0||b.color[3]<=0||std::abs(b.x-a.x)<.01f)continue;
        interpolated|=std::any_of(halfway.begin(),halfway.end(),[&](const auto& q){
            return q.texture==a.texture&&std::abs(q.x-(a.x+b.x)*.5f)<.001f&&
                std::abs(q.y-(a.y+b.y)*.5f)<.001f&&std::abs(q.z-(a.z+b.z)*.5f)<.001f;
        });
    }
    Need(interpolated,"No sub-frame particle interpolation");
    Need(!DecodeBakedEffect(raw.data(),raw.size()-1,effect,error)&&effect.frames.empty(),"Truncated particle track retained");
    raw[20]=0;
    Need(!DecodeBakedEffect(raw.data(),raw.size(),effect,error),"Zero textures accepted");
    return chargeOrigin;
}
void CheckStrike(const std::filesystem::path& root){
    auto raw=Read(root/"gyeoksantau.mde");
    EffectMesh mesh;
    std::string error;
    Need(DecodeEffectMesh(raw.data(),raw.size(),mesh,error)&&mesh.frames.size()==31,"Original MDE frame layout rejected");
    const auto highest=[](const auto& frame){
        return std::max_element(frame.begin(),frame.end(),[](const auto& a,const auto& b){return a.z<b.z;})->z;
    };
    Need(mesh.frames[0].size()==72&&highest(mesh.frames.back())>highest(mesh.frames.front())+200,"Original wave geometry does not rise");
    const auto first=SampleStrikeMeshes(mesh,.960);
    const auto second=SampleStrikeMeshes(mesh,1.00);
    const auto third=SampleStrikeMeshes(mesh,1.06);
    Need(SampleStrikeMeshes(mesh,.94).empty()&&first.size()==1&&second.size()==2&&third.size()==3&&
         SampleStrikeMeshes(mesh,1.28).empty(),"Three original wave timings");
    Need(first[0].vertices==&mesh.frames[2]&&third.back().offset[1]<-407,"Original mesh frame cadence and forward offsets");
    auto broken=raw;
    broken[191+4+24*12]=255;
    Need(!DecodeEffectMesh(broken.data(),broken.size(),mesh,error)&&mesh.frames.empty(),"Invalid triangle indices must not survive");
    Need(!DecodeEffectMesh(raw.data(),raw.size()-1,mesh,error),"Truncated MDE must not decode");
    for(unsigned race:{0u,4u}){
        raw=Read(root/("race"+std::to_string(race))/"particles.m2effect");
        BakedEffect particles;
        Need(DecodeBakedEffect(raw.data(),raw.size(),particles,error)&&particles.textureCount==3,"Golpe particles rejected");
        Need(SampleBakedEffect(particles,.94).empty()&&SampleBakedEffect(particles,1.70).empty(),"Golpe particles outside their lifetime");
        unsigned peak=0,mask=0;bool ground=false,stretch=false;
        for(const auto& frame:particles.frames){
            peak=std::max(peak,static_cast<unsigned>(frame.size()));
            for(const auto& entry:frame){
                const auto& q=entry.particle;mask|=1u<<q.texture;
                ground|=q.facing==ParticleFacing::Ground;
                stretch|=q.facing==ParticleFacing::Stretch&&std::abs(q.displacement[2])>1;
            }
        }
        Need(peak==132&&mask==7&&ground&&stretch,"Missing original particles, textures or orientation");
    }
    for(const auto* name:{"bottom_under.dds","spark copy.dds","sparkred.dds","wave.tga"}){
        raw=Read(root/name);
        m2::assets::DecodedTexture image;
        Need(m2::assets::DecodeTexture(raw.data(),raw.size(),image,error,2*1024*1024),"Original Golpe texture rejected");
    }
    std::cout<<"PASS Golpe effect: 31 geometry frames, three offsets, ground and streak particles, original textures\n";
}
void CheckDarkStrike(const std::filesystem::path& root){
    std::string error;
    for(unsigned grade=0;grade<4;++grade){
        unsigned mask=0;
        bool spins=false,stretch=false,modulates=false;
        for(unsigned layer=0;layer<3+grade;++layer){
            const auto raw=Read(root/("grade"+std::to_string(grade)+"-"+std::to_string(layer)+".m2effect"));
            BakedEffect effect;
            Need(DecodeBakedEffect(raw.data(),raw.size(),effect,error)&&effect.textureCount==3,
                 "Dark Strike original layer rejected");
            Need(SampleBakedEffect(effect,.03).empty()&&SampleBakedEffect(effect,1.46).empty(),
                 "Dark Strike emits outside the preparation event");
            for(const auto& frame:effect.frames)for(const auto& entry:frame){
                const auto& q=entry.particle;
                mask|=1u<<q.texture;
                spins|=std::abs(q.rotation)>1.f;
                stretch|=q.facing==ParticleFacing::Stretch;
                modulates|=q.modulate2x;
            }
        }
        Need(mask==(grade==3?7u:3u)&&spins&&stretch&&modulates==(grade==3),"Dark Strike lost original particle layers");
    }
    for(unsigned i=0;i<3;++i){
        const auto raw=Read(root/("texture"+std::to_string(i)+".dds"));
        m2::assets::DecodedTexture image;
        Need(m2::assets::DecodeTexture(raw.data(),raw.size(),image,error),"Dark Strike original DDS rejected");
    }
    const auto meshBytes=Read(root/"flight"/"ball.mde");
    EffectMesh mesh;
    Need(DecodeEffectMesh(meshBytes.data(),meshBytes.size(),mesh,error)&&mesh.frames.size()==25&&
         mesh.frames.front().size()==108,"Original Dark Strike flight mesh rejected");
    const auto texture=Read(root/"flight"/"black_ball copy.tga");
    m2::assets::DecodedTexture image;
    Need(m2::assets::DecodeTexture(texture.data(),texture.size(),image,error),"Original Dark Strike flight texture rejected");
    for(unsigned i=0;i<7;++i){
        const auto raw=Read(root/"flight"/("particle"+std::to_string(i)+".dds"));
        Need(m2::assets::DecodeTexture(raw.data(),raw.size(),image,error),"Original Dark Strike particle DDS rejected");
    }
    const auto load=[&](const char* phase,unsigned grade,unsigned layer){
        const auto raw=Read(root/"flight"/(std::string(phase)+std::to_string(grade)+"-"+std::to_string(layer)+".m2effect"));
        BakedEffect effect;
        Need(DecodeBakedEffect(raw.data(),raw.size(),effect,error)&&effect.textureCount==7&&
             effect.framesPerSecond==60,"Dark Strike projectile layer rejected");
        return effect;
    };
    constexpr unsigned flightTextures[]{0,1,2,1};
    constexpr unsigned impactTextures[]{3,1,4,5,6};
    constexpr ParticleFacing impactFacing[]{ParticleFacing::Camera,ParticleFacing::Stretch,ParticleFacing::Camera,
                                            ParticleFacing::Ground,ParticleFacing::Ground};
    for(unsigned grade=0;grade<4;++grade){
        for(unsigned layer=0;layer<(grade?4u:3u);++layer){
            const auto effect=load("fly",grade,layer);
            const auto particles=SampleBakedEffect(effect,1.25);
            Need(!particles.empty(),"Dark Strike flight stopped emitting after its first cycle");
            bool emittedAfterLoop=false;
            for(const auto& q:particles){
                Need(q.texture==flightTextures[layer]&&q.facing==ParticleFacing::Stretch&&q.birthFrame<=75,
                     "Dark Strike flight particle lost its original texture, facing, or birth frame");
                emittedAfterLoop|=q.birthFrame>60;
            }
            Need(emittedAfterLoop,"Dark Strike flight failed to emit new particles in the next cycle");
        }
        for(unsigned layer=0;layer<5;++layer){
            const auto effect=load("impact",grade,layer);
            const auto particles=SampleBakedEffect(effect,.1);
            Need(!particles.empty()&&SampleBakedEffect(effect,0.).empty()&&SampleBakedEffect(effect,.6).empty(),
                 "Dark Strike blast lifetime differs from the PC sequence");
            for(const auto& q:particles)
                Need(q.texture==impactTextures[layer]&&q.facing==impactFacing[layer],"Dark Strike blast layer changed");
            if(layer==2)Need(std::any_of(particles.begin(),particles.end(),[](const auto& q){return q.rotation!=0;}),
                             "Dark Strike blast lost its rotating lens");
        }
    }

    SwordShotFlight shot;
    shot.Start({0,0,0},{300,0,0},DarkStrikeFlightProfile);
    unsigned steps=0;
    shot.Advance(.09,{300,0,0},[&](const auto& motion){
        ++steps;
        Need(std::abs(motion.Age()-steps*SwordShotFlight::Step)<1e-9,"Dark Strike emission pose skipped a step");
    });
    Need(steps==5,"Dark Strike flight omitted historical emission poses");
    Need(shot.Flying()&&shot.Location()[0]>250.f&&!shot.Impacted(),"Dark Strike original speed before arrival");
    shot.Advance(.12,{300,0,0});
    Need(shot.Impacted()&&shot.Location()[0]==300.f,"Dark Strike reaches its target within the expected flight time");
    shot.Start({0,0,0},{300,0,0},DarkStrikeFlightProfile);
    shot.Advance(.05,{300,0,0});
    shot.Advance(.25,{150,360,80});
    Need(shot.Impacted()&&shot.Location()==SwordShotFlight::Position{150,360,80},"Dark Strike homes on a moving target in three dimensions");
    shot.Start({0,0,0},{15000,0,0},DarkStrikeFlightProfile);
    shot.Advance(4.,{15000,0,0});
    Need(!shot.Flying()&&!shot.Impacted(),"Dark Strike expires at its original range");
    std::cout<<"PASS Dark Strike original preparation, homing, flight particles and impact\n";
}
void CheckFlyingTalisman(const std::filesystem::path& root){
    constexpr unsigned layers[]{4,4,6,7};
    constexpr unsigned firstFrames[][7]{{51,74,73,51},{50,73,71,49},{50,73,72,50,57,50},{64,42,42,42,65,65,42}};
    constexpr unsigned textures[][7]{{0,1,2,3},{0,1,2,3},{0,1,2,3,3,0},{2,3,3,0,1,1,0}};
    const auto* rule=m2::net::OffensiveSkillRule(m2::net::FlyingTalismanSkillId);
    Need(rule&&rule->duration==1.5&&rule->recoveryMs==1500,"Flying Talisman motion duration changed");
    std::string error;
    for(unsigned grade=0;grade<4;++grade){
        Need(m2::net::OffensiveFirstImpact(*rule,grade)==(grade==3?1.094891:1.098540),
             "Flying Talisman release no longer matches the original grade");
        for(unsigned layer=0;layer<layers[grade];++layer){
            const auto raw=Read(root/("grade"+std::to_string(grade)+"-"+std::to_string(layer)+".m2effect"));
            BakedEffect effect;
            Need(DecodeBakedEffect(raw.data(),raw.size(),effect,error)&&effect.textureCount==4&&
                 effect.framesPerSecond==60,"Flying Talisman original sequence rejected");
            unsigned frame=0;
            while(frame<effect.frames.size()&&effect.frames[frame].empty())++frame;
            Need(frame==firstFrames[grade][layer],"Flying Talisman preparation timing changed");
            for(const auto& entry:effect.frames[frame]){
                const auto& q=entry.particle;
                Need(q.birthFrame==frame&&q.texture==textures[grade][layer]&&q.facing==ParticleFacing::Camera,
                     "Flying Talisman layer lost its birth pose, texture or billboard");
            }
            Need(!SampleBakedEffect(effect,(frame+.1)/60.,false).empty()&&SampleBakedEffect(effect,1.6,false).empty(),
                 "Flying Talisman preparation does not respect its lifetime");
        }
    }
    std::size_t rgbaBytes=0;
    for(unsigned texture=0;texture<4;++texture){
        const auto raw=Read(root/("texture"+std::to_string(texture)+".dds"));
        m2::assets::DecodedTexture image;
        Need(m2::assets::DecodeTexture(raw.data(),raw.size(),image,error,2*1024*1024),"Flying Talisman DDS rejected");
        rgbaBytes+=image.rgba.size();
    }
    Need(rgbaBytes<=2*1024*1024,"Flying Talisman exceeds the effect texture budget");
    const auto flightRoot=root/"flight";
    constexpr unsigned flyLayers[]{4,4,6,6},impactLayers[]{5,5,5,7};
    constexpr unsigned flyTextures[][6]{{0,1,2,0},{0,1,2,0},{3,4,2,3,3,4},{3,4,2,3,3,4}};
    constexpr unsigned impactTextures[]{0,1,2,3,4,0,2};
    for(bool flight:{true,false}){
        const std::string phase=flight?"fly":"impact";
        std::size_t bytes=0;
        for(unsigned i=0;i<5;++i){
            const auto raw=Read(flightRoot/(phase+"-texture"+std::to_string(i)+".dds"));
            m2::assets::DecodedTexture image;
            Need(m2::assets::DecodeTexture(raw.data(),raw.size(),image,error,2*1024*1024),"Flying Talisman projectile DDS rejected");
            bytes+=image.rgba.size();
        }
        Need(bytes<=2*1024*1024,"Flying Talisman projectile texture budget");
        for(unsigned grade=0;grade<4;++grade){
            for(unsigned layer=0;layer<(flight?flyLayers[grade]:impactLayers[grade]);++layer){
                const auto raw=Read(flightRoot/(phase+std::to_string(grade)+"-"+std::to_string(layer)+".m2effect"));
                BakedEffect effect;
                Need(DecodeBakedEffect(raw.data(),raw.size(),effect,error)&&effect.textureCount==5&&
                     effect.framesPerSecond==60,"Flying Talisman projectile sequence rejected");
                const double time=flight?.1:.09;
                const auto particles=SampleBakedEffect(effect,time,false);
                Need(!particles.empty()&&SampleBakedEffect(effect,0.,false).empty(),
                     "Flying Talisman projectile did not emit on its original timeline");
                for(const auto& q:particles)
                    Need(q.texture==(flight?flyTextures[grade][layer]:impactTextures[layer]),
                         "Flying Talisman projectile layer changed textures");
                if(flight&&layer==0)
                    Need(SampleBakedEffect(effect,1.4,false).empty()==(grade==3),"Flying Talisman emitter loop differs from the PC grade");
                if(!flight)Need(SampleBakedEffect(effect,.5,false).empty(),"Flying Talisman blast keeps emitting after impact");
            }
        }
    }
    SwordShotFlight motion;
    ShamanProjectileAttachment attachment;
    motion.Start({0,0,0},{0,-300,0},ShamanProjectileFlightProfile);
    const auto matrix=attachment.Update(motion);
    Need(matrix[12]==0.f&&matrix[13]==0.f&&matrix[14]==5.f,"Flying Talisman loses its five-unit MSF attachment");
    motion.Advance(.12,{0,-300,0},[&](const auto& sample){
        const auto pose=attachment.Update(sample);
        Need(std::abs(pose[12])>0.f,"Flying Talisman attachment lost its local yaw");
    });
    Need(motion.Flying()&&motion.Location()[1]<-230.f,"Flying Talisman initial speed changed");
    motion.Advance(.3,{160,-300,0});
    Need(motion.Impacted()&&std::abs(motion.Location()[0]-160.f)<35.f,"Flying Talisman lost contact on a moving target");
    motion.Start({0,0,0},{0,-6000,0},ShamanProjectileFlightProfile);
    motion.Advance(3.,{0,-6000,0});
    Need(!motion.Flying()&&!motion.Impacted(),"Flying Talisman must expire at the MSF range limit");
    std::cout<<"PASS Flying Talisman original preparation, flight, homing and impact\n";
}
void CheckLightningShot(const std::filesystem::path& root){
    constexpr unsigned layers[]{6,6,7,7};
    constexpr unsigned textures[][7]{{0,2,3,4,6,7},{0,2,3,5,6,7},{1,2,3,4,6,7,3},{1,2,3,5,6,7,8}};
    const auto* rule=m2::net::OffensiveSkillRule(m2::net::LightningShotSkillId);
    Need(rule&&rule->duration==1.5&&rule->recoveryMs==1500,"Lightning Shot original animation duration");
    std::string error;
    for(unsigned grade=0;grade<4;++grade){
        Need(m2::net::OffensiveFirstImpact(*rule,grade)==(grade==3?1.069343:1.076642),
             "Lightning Shot release differs from the original grade");
        for(unsigned layer=0;layer<layers[grade];++layer){
            const auto raw=Read(root/("grade"+std::to_string(grade)+"-"+std::to_string(layer)+".m2effect"));
            BakedEffect effect;
            Need(DecodeBakedEffect(raw.data(),raw.size(),effect,error)&&effect.textureCount==9&&
                 effect.framesPerSecond==60,"Lightning Shot preparation sequence rejected");
            const auto facing=layer==3||(grade==3&&layer==6)?ParticleFacing::Stretch:ParticleFacing::Camera;
            bool emittedSecondCycle=false;
            for(const auto& frame:effect.frames)for(const auto& entry:frame){
                const auto& q=entry.particle;
                Need(q.texture==textures[grade][layer]&&q.facing==facing,
                     "Lightning Shot preparation layer changed texture or facing");
                emittedSecondCycle|=q.birthFrame>=33;
                Need(q.birthFrame>=3&&q.birthFrame<=62,"Lightning Shot emits outside the two original cycles");
            }
            Need(emittedSecondCycle&&SampleBakedEffect(effect,.036496).empty()&&SampleBakedEffect(effect,1.4).empty(),
                 "Lightning Shot preparation timing changed");
        }
    }
    std::size_t rgbaBytes=0;
    for(unsigned texture=0;texture<9;++texture){
        const auto raw=Read(root/("texture"+std::to_string(texture)+".dds"));
        m2::assets::DecodedTexture image;
        Need(m2::assets::DecodeTexture(raw.data(),raw.size(),image,error,2*1024*1024),"Lightning Shot original DDS rejected");
        rgbaBytes+=image.rgba.size();
    }
    Need(rgbaBytes<=2*1024*1024,"Lightning Shot preparation texture budget");
    const auto flightRoot=root/"flight";
    const auto load=[&](const std::string& phase,unsigned variant,unsigned layer,unsigned count){
        const auto raw=Read(flightRoot/(phase+std::to_string(variant)+"-"+std::to_string(layer)+".m2effect"));
        BakedEffect effect;
        Need(DecodeBakedEffect(raw.data(),raw.size(),effect,error)&&effect.textureCount==count&&
             effect.framesPerSecond==60,"Lightning Shot flight or blast sequence rejected");
        return effect;
    };
    constexpr unsigned flyTextures[][7]{{0,2,3,4,6,7},{0,2,3,4,6,7},{1,2,3,4,7,6,4},{1,2,3,4,6,7,8}};
    for(unsigned grade=0;grade<4;++grade){
        for(unsigned layer=0;layer<layers[grade];++layer){
            const auto effect=load("fly",grade,layer,9);
            const auto particles=SampleBakedEffect(effect,.2,false);
            Need(!particles.empty(),"Lightning Shot flight layer never appears");
            for(const auto& q:particles)
                Need(q.texture==flyTextures[grade][layer],"Lightning Shot flight lost a grade-specific texture");
            bool emittedAfterCycle=false;
            for(const auto& frame:effect.frames)for(const auto& entry:frame)
                emittedAfterCycle|=entry.particle.birthFrame>=31;
            Need(emittedAfterCycle==(grade==0),"Lightning Shot flight loop differs from the original grade");
        }
    }
    constexpr unsigned impactTextures[]{0,1,2,3,4,5,5};
    for(unsigned variant=0;variant<3;++variant){
        for(unsigned layer=0;layer<8;++layer){
            const auto effect=load("impact",variant,layer,12);
            const auto particles=SampleBakedEffect(effect,.05,false);
            Need(!particles.empty()&&SampleBakedEffect(effect,1.2,false).empty(),"Lightning Shot blast timing changed");
            for(const auto& q:particles){
                Need(q.facing==(layer==0?ParticleFacing::Vertical:
                    layer==1||layer==4||layer==7?ParticleFacing::Stretch:ParticleFacing::Camera),
                    "Lightning Shot blast changed particle orientation");
                Need(q.modulate2x==(layer==0),"Lightning Shot flash lost its PC color operation");
                if(layer<7)Need(q.texture==impactTextures[layer],"Lightning Shot blast changed textures");
            }
            if(layer==7){
                unsigned frames=0;
                for(const auto& frame:effect.frames)for(const auto& entry:frame){
                    const auto texture=entry.particle.texture;
                    Need(texture>=6&&texture<12,"Lightning Shot blast texture is outside its original six frames");
                    frames|=1u<<(texture-6);
                }
                Need(frames==63u,"Lightning Shot blast lost a random texture frame");
            }
        }
    }
    rgbaBytes=0;
    for(unsigned texture=0;texture<12;++texture){
        const auto raw=Read(flightRoot/("impact-texture"+std::to_string(texture)+".dds"));
        m2::assets::DecodedTexture image;
        Need(m2::assets::DecodeTexture(raw.data(),raw.size(),image,error,2*1024*1024),"Lightning Shot blast DDS rejected");
        rgbaBytes+=image.rgba.size();
    }
    Need(rgbaBytes<=2*1024*1024,"Lightning Shot blast texture budget");
    std::cout<<"PASS Lightning Shot original charge, grade-specific flight and blast\n";
}
void CheckFireArrow(const std::filesystem::path& root){
    constexpr unsigned layers[][2]{{2,2},{2,2},{3,4},{3,5}};
    const auto* rule=m2::net::OffensiveSkillRule(m2::net::FireArrowSkillId);
    Need(rule&&rule->arrows&&rule->duration==2.&&rule->FirstImpact()==1.318735,
         "Fire Arrow release differs from its original MSA");
    std::string error;
    const auto raw=Read(root/"energyup.mde");
    std::vector<EffectMesh> mesh;
    Need(DecodeEffectMeshParts(raw.data(),raw.size(),mesh,error)&&mesh.size()==4,"Fire Arrow ground mesh rejected");
    for(const auto& part:mesh)
        Need(part.frames.size()==41&&part.frames.front().size()==108,"Fire Arrow mesh parts lost frames");
    for(unsigned grade=0;grade<4;++grade){
        for(unsigned phase=0;phase<2;++phase){
            for(unsigned layer=0;layer<layers[grade][phase];++layer){
                const auto path="grade"+std::to_string(grade)+"-"+std::to_string(phase)+"-"+std::to_string(layer)+".m2effect";
                const auto bytes=Read(root/path);
                BakedEffect effect;
                Need(DecodeBakedEffect(bytes.data(),bytes.size(),effect,error)&&effect.textureCount==4&&
                     effect.framesPerSecond==60,"Fire Arrow preparation sequence rejected");
                const auto facing=phase==0?ParticleFacing::Ground:
                    layer==0||layer>=3?ParticleFacing::Stretch:ParticleFacing::Camera;
                const unsigned texture=phase==0?unsigned(layer!=0):layer==0||layer>=3?2u:3u;
                unsigned seen=0;
                for(const auto& frame:effect.frames)for(const auto& entry:frame){
                    const auto& q=entry.particle;
                    Need(q.texture==texture&&q.facing==facing,"Fire Arrow layer lost its original texture or facing");
                    ++seen;
                }
                Need(seen&&SampleBakedEffect(effect,phase==0?.076923:.169231,false).empty(),
                     "Fire Arrow preparation timing changed");
            }
        }
    }
    std::size_t rgbaBytes=0;
    for(unsigned i=0;i<5;++i){
        const auto bytes=Read(root/(i<4?"texture"+std::to_string(i)+".dds":"energy.tga"));
        m2::assets::DecodedTexture image;
        Need(m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error,2*1024*1024),"Fire Arrow original image rejected");
        rgbaBytes+=image.rgba.size();
    }
    Need(rgbaBytes<=2*1024*1024,"Fire Arrow preparation texture budget");
    std::cout<<"PASS Fire Arrow original ground mesh, bow particles and release timing\n";
}
void CheckFlameStrike(const std::filesystem::path& root){
    constexpr unsigned layers[]{6,10,11,16};
    constexpr unsigned textureMasks[]{63,127,127,255};
    std::string error;
    for(unsigned grade=0;grade<4;++grade){
        bool ground=false,vertical=false,twoFaces=false,twoFaceStretch=false,alternating=false,delayedBurst=false;
        unsigned textures=0;
        for(unsigned layer=0;layer<layers[grade];++layer){
            const auto bytes=Read(root/("grade"+std::to_string(grade)+"-"+std::to_string(layer)+".m2effect"));
            BakedEffect effect;
            Need(DecodeBakedEffect(bytes.data(),bytes.size(),effect,error)&&effect.textureCount==8&&
                 effect.framesPerSecond==60,"Flame Strike original sequence rejected");
            Need(SampleBakedEffect(effect,.675183,false).empty()&&SampleBakedEffect(effect,1.5,false).empty(),
                 "Flame Strike particles appear outside the original cast");
            unsigned layerTextures=0;
            auto first=effect.frames.size();
            for(unsigned i=0;i<effect.frames.size();++i){
                const auto& frame=effect.frames[i];
                if(!frame.empty())first=std::min<std::size_t>(first,i);
                for(const auto& entry:frame){
                    const auto& q=entry.particle;
                    layerTextures|=1u<<q.texture;
                    ground|=q.facing==ParticleFacing::Ground;
                    vertical|=q.facing==ParticleFacing::Vertical;
                    twoFaces|=q.facing==ParticleFacing::TwoFaces;
                    twoFaceStretch|=q.facing==ParticleFacing::TwoFaceStretch;
                }
            }
            Need(layerTextures&&first>=41,"Flame Strike missing original emission");
            delayedBurst|=first>=47;
            alternating|=layerTextures==3;
            textures|=layerTextures;
        }
        Need(ground&&vertical&&textures==textureMasks[grade]&&
             twoFaces==(grade>0)&&twoFaceStretch==(grade!=2)&&alternating==(grade>0)&&delayedBurst==(grade>=2),
             "Flame Strike grade lost its original layer materials, timing or billboard modes");
    }
    std::size_t rgbaBytes=0;
    for(unsigned i=0;i<8;++i){
        const auto bytes=Read(root/("texture"+std::to_string(i)+".dds"));
        m2::assets::DecodedTexture image;
        Need(m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error,2*1024*1024),"Flame Strike original DDS rejected");
        rgbaBytes+=image.rgba.size();
    }
    Need(rgbaBytes<=2*1024*1024,"Flame Strike textures exceed graphics budget");
    std::cout<<"PASS Flame Strike original four bursts, textures and crossed billboards\n";
}
void CheckFlameSpirit(const std::filesystem::path& root){
    constexpr unsigned textures[]{0,1,2,2};
    std::string error;
    for(unsigned layer=0;layer<4;++layer){
        const auto bytes=Read(root/("layer"+std::to_string(layer)+".m2effect"));
        BakedEffect effect;
        Need(DecodeBakedEffect(bytes.data(),bytes.size(),effect,error)&&effect.textureCount==3&&
             effect.framesPerSecond==60&&effect.frames.size()>=335,"Flame Spirit original layer rejected");
        Need(SampleBakedEffect(effect,1.58,false).empty(),"Flame Spirit orbit starts before the original delay");
        const auto sample=SampleBakedEffect(effect,FlameSpiritOrbitTime(3.73),false);
        const auto repeat=SampleBakedEffect(effect,FlameSpiritOrbitTime(65.73),false);
        Need(!sample.empty()&&sample.size()==repeat.size(),"Flame Spirit stops emitting after its first loops");
        for(std::size_t i=0;i<sample.size();++i){
            Need(sample[i].texture==textures[layer]&&std::abs(sample[i].x-repeat[i].x)<.01f&&
                 std::abs(sample[i].y-repeat[i].y)<.01f&&std::abs(sample[i].z-repeat[i].z)<.01f,
                 "Flame Spirit orbit drifted or lost its original texture");
        }
        for(unsigned frame=213;frame<333;++frame)
            Need(!SampleBakedEffect(effect,FlameSpiritOrbitTime(frame/60.),false).empty(),
                 "Flame Spirit has an emission gap during the repeating orbit");
    }
    for(unsigned i=0;i<3;++i){
        const auto bytes=Read(root/("texture"+std::to_string(i)+".dds"));
        m2::assets::DecodedTexture image;
        Need(m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error,2*1024*1024),
             "Flame Spirit original DDS rejected");
    }
    for(const std::string phase:{"fly","impact"}){
        const unsigned count=phase=="fly"?4:9;
        for(unsigned i=0;i<count;++i){
            const auto bytes=Read(root/(phase+std::to_string(i)+".m2effect"));
            BakedEffect effect;
            Need(DecodeBakedEffect(bytes.data(),bytes.size(),effect,error)&&effect.textureCount==(phase=="fly"?3:9),
                 "Flame Spirit auto-fire layer invalid");
            Need(std::any_of(effect.frames.begin(),effect.frames.end(),[](const auto& f){return !f.empty();})&&
                 effect.frames.back().empty(),"Flame Spirit layer lacks a complete emission");
            if(phase=="impact"&&i==5){
                bool gravity=false;
                for(const auto& frame:effect.frames)for(const auto& entry:frame)
                    gravity|=entry.particle.displacement[2]<-1.f;
                Need(gravity,"Flame Spirit impact dust lost its original gravity");
            }
        }
    }
    for(unsigned i=0;i<9;++i){
        const auto bytes=Read(root/("impact-texture"+std::to_string(i)+".dds"));
        m2::assets::DecodedTexture image;
        Need(m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error,2*1024*1024),
             "Flame Spirit original impact DDS rejected");
    }
    SwordShotFlight flight;
    FlameSpiritProjectileAttachment attachment;
    flight.Start({0,0,0},{0,-500,0},FlameSpiritFlightProfile);
    flight.Advance(.10001,{0,-500,0});
    const auto wave=attachment.Update(flight);
    Need(std::abs(wave[12]+15.f)<.01f&&std::abs(wave[13]+100.f)<.01f&&
         std::abs(wave[14]+25.98076f)<.01f,"Flame Spirit is not using the original sine attachment");
    flight.Advance(.9,{200,-500,0});
    Need(flight.Impacted()&&std::hypot(flight.Location()[0]-200.f,flight.Location()[1]+500.f)<30.f,
         "Flame Spirit failed to home in on the same moving target");
    flight.Start({0,0,0},{0,-1200,0},FlameSpiritFlightProfile);
    flight.Advance(2.,{0,-1200,0});
    Need(!flight.Flying()&&!flight.Impacted(),"Flame Spirit exploded on reaching the original range limit");
    std::array<m2::model::AttachmentPose,2> hands;
    for(unsigned race:{2u,6u}){
        const auto bytes=Read(root/("summon-race"+std::to_string(race)+".m2attach"));
        auto& hand=hands[race/4];
        Need(m2::model::DecodeAttachment(bytes.data(),bytes.size(),hand,error)&&hand.duration==2.f&&
             hand.hands==1&&hand.frames==31&&hand.fps==15.f,"Flame Spirit original finger track rejected");
        const auto& from=hand.matrices.front();
        const auto& during=hand.matrices[12];
        Need(std::hypot(from[12]-during[12],from[13]-during[13],from[14]-during[14])>5.f,
             "Flame Spirit hand does not move with the original casting motion");
    }
    Need(hands[0].matrices!=hands[1].matrices,"both Sura models unexpectedly have one shared hand track");
    constexpr unsigned summonTextures[]{0,1,2,2,3,4,5,6,4};
    for(unsigned grade=0;grade<4;++grade){
        for(unsigned layer=0;layer<(grade<2?8u:9u);++layer){
            const auto stem="summon"+std::to_string(grade)+"-"+std::to_string(layer);
            const bool detached=layer>=2&&layer<=4;
            for(unsigned race=0;race<(detached?2u:1u);++race){
                const auto file=detached?stem+"-race"+std::to_string(2+race*4):stem;
                const auto bytes=Read(root/(file+".m2effect"));
                BakedEffect effect;
                Need(DecodeBakedEffect(bytes.data(),bytes.size(),effect,error)&&effect.textureCount==7&&
                     effect.framesPerSecond==60&&effect.frames.size()<=128,"Flame Spirit summon layer invalid");
                Need(SampleBakedEffect(effect,layer<4?.758:.358,false).empty(),"Flame Spirit summon emits before the PC event");
                const auto found=std::find_if(effect.frames.begin(),effect.frames.end(),[](const auto& f){return !f.empty();});
                Need(found!=effect.frames.end()&&found->front().particle.texture==summonTextures[layer],
                     "Flame Spirit summon is missing an original layer or texture");
                if(layer==2||layer==3)
                    Need(!SampleBakedEffect(effect,2.02,false).empty(),
                         "Flame Spirit detached sparks disappear before their original tail");
                if(!detached)
                    Need(std::all_of(effect.frames.begin()+std::min<std::size_t>(120,effect.frames.size()),
                                     effect.frames.end(),[](const auto& f){return f.empty();}),
                         "Flame Spirit attached particles outlive the animation");
            }
        }
    }
    std::cout<<"PASS Flame Spirit summon grades, finger, orbit, homing and impact assets\n";
}
void CheckDarkProtection(const std::filesystem::path& root){
    std::string error;
    const auto meshBytes=Read(root/"aura.mde");
    std::vector<EffectMesh> meshes;
    Need(DecodeEffectMeshParts(meshBytes.data(),meshBytes.size(),meshes,error)&&meshes.size()==4,
         "Original Dark Protection sphere lost its four mesh parts");
    for(const auto& mesh:meshes){
        Need(mesh.frames.size()==101&&mesh.frames.front().size()==84,"Dark Protection mesh frame topology changed");
        const auto& a=mesh.frames.front().front();
        const auto& b=mesh.frames[30].front();
        Need(std::hypot(a.x-b.x,a.y-b.y,a.z-b.z)>1.f,"Dark Protection original mesh stopped animating");
    }
    for(unsigned i=0;i<8;++i){
        const auto texture=Read(root/(i==7?"mesh.tga":"texture"+std::to_string(i)+".dds"));
        m2::assets::DecodedTexture image;
        Need(m2::assets::DecodeTexture(texture.data(),texture.size(),image,error,2*1024*1024)&&!image.rgba.empty(),
             "Dark Protection original texture rejected");
    }
    for(unsigned i=0;i<5;++i){
        const auto bytes=Read(root/("aura"+std::to_string(i)+".m2effect"));
        BakedEffect effect;
        Need(DecodeBakedEffect(bytes.data(),bytes.size(),effect,error)&&effect.textureCount==7&&
             effect.framesPerSecond==60,"Dark Protection original aura layer rejected");
        const auto sample=SampleBakedEffect(effect,DarkProtectionAuraTime(i,3.273),false);
        const auto later=SampleBakedEffect(effect,DarkProtectionAuraTime(i,63.273),false);
        Need(!sample.empty()&&sample.size()==later.size(),"Dark Protection aura stops after first loops");
        for(std::size_t k=0;k<sample.size();++k)
            Need(sample[k].texture==i&&std::abs(sample[k].z-later[k].z)<.01f,
                 "Dark Protection aura timing or texture changed");
    }
    constexpr unsigned textures[2][9]{{5,5,6,0,1,0,2,0,0},{5,5,6,0,0,2,6,0,0}};
    for(unsigned variant=0;variant<2;++variant){
        for(unsigned i=0;i<(variant?9u:7u);++i){
            const auto bytes=Read(root/("cast"+std::to_string(variant)+"-"+std::to_string(i)+".m2effect"));
            BakedEffect effect;
            Need(DecodeBakedEffect(bytes.data(),bytes.size(),effect,error)&&effect.framesPerSecond==60,
                 "Dark Protection original casting layer rejected");
            Need(SampleBakedEffect(effect,DarkProtectionCastEvent-.01,false).empty()&&
                 SampleBakedEffect(effect,DarkProtectionCastDuration,false).empty(),
                 "Dark Protection particles appeared outside the original cast and tail");
            const auto live=std::find_if(effect.frames.begin(),effect.frames.end(),[](const auto& f){return !f.empty();});
            Need(live!=effect.frames.end()&&live->front().particle.texture==textures[variant][i],
                 "Dark Protection master cast is missing an original texture or layer");
        }
    }
    std::cout<<"PASS Dark Protection original casting variants, five aura layers and animated mesh\n";
}
void CheckSpiritStrike(const std::filesystem::path& root){
    struct Phase {const char* name;std::array<unsigned,4> layers;};
    constexpr Phase phases[]{{"prep",{3,3,4,4}},{"fly",{3,5,4,4}},{"impact",{4,5,0,0}}};
    std::string error;
    for(const auto& phase:phases)for(unsigned grade=0;grade<phase.layers.size();++grade){
        const bool prep=std::string_view(phase.name)=="prep";
        const bool fly=std::string_view(phase.name)=="fly";
        unsigned textureMask=0;
        for(unsigned layer=0;layer<phase.layers[grade];++layer){
            const auto raw=Read(root/(std::string(phase.name)+std::to_string(grade)+"-"+std::to_string(layer)+".m2effect"));
            BakedEffect effect;
            Need(DecodeBakedEffect(raw.data(),raw.size(),effect,error)&&effect.textureCount==6&&
                 effect.framesPerSecond==60&&effect.frames.back().empty(),"Spirit Strike layer invalid");
            for(const auto& frame:effect.frames)for(const auto& entry:frame)textureMask|=1u<<entry.particle.texture;
            if(prep)Need(SampleBakedEffect(effect,.034,false).empty(),"Spirit Strike prep appears before the MSA event");
            if(fly){
                Need(!SampleBakedEffect(effect,.31,false).empty(),"Spirit Strike projectile never emits in flight");
                Need(SampleBakedEffect(effect,1.6,false).empty()==(grade==3),
                     "Spirit Strike perfect mastery does not use the original finite preparation emitter");
            }
        }
        if(phase.layers[grade])
            Need(textureMask==(prep||fly?7u:60u),"Spirit Strike phase lost its original textures");
    }
    for(unsigned i=0;i<6;++i){
        const auto raw=Read(root/("texture"+std::to_string(i)+".dds"));
        m2::assets::DecodedTexture image;
        Need(m2::assets::DecodeTexture(raw.data(),raw.size(),image,error,2*1024*1024),"Spirit Strike DDS rejected");
    }
    SwordShotFlight shot;
    shot.Start({0,0,0},{0,1000,0},SpiritStrikeFlightProfile);
    shot.Advance(.1001,{0,1000,0});
    Need(std::abs(shot.Location()[1]-300.5833f)<.03f,"Spirit Strike launch speed or acceleration changed");
    shot.Advance(.6,{190,1000,0});
    Need(shot.Impacted()&&std::hypot(shot.Location()[0]-190.f,shot.Location()[1]-1000.f)<60.f,
         "Spirit Strike original homing or explosion position changed");
    shot.Start({0,0,0},{0,12000,0},SpiritStrikeFlightProfile);
    shot.Advance(4.,{0,12000,0});
    Need(!shot.Flying()&&!shot.Impacted(),"Spirit Strike exploded beyond the original flight range");
    std::cout<<"PASS Spirit Strike original mastery preparation, flight, impact, and homing\n";
}
void CheckDarkOrb(const std::filesystem::path& root){
    std::string error;
    const auto mesh=Read(root/"orb.mde");
    EffectMesh orb;
    Need(DecodeEffectMesh(mesh.data(),mesh.size(),orb,error)&&orb.frames.size()==17,
         "The original Dark Orb mesh or frame count is missing");
    const auto& first=orb.frames.front();
    const auto& later=orb.frames[5];
    Need(first.size()==216&&later.size()==first.size(),"Dark Orb original mesh topology changed");
    const bool animated=!std::equal(first.begin(),first.end(),later.begin(),[](const auto& a,const auto& b){
        return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z)<=.1f;
    });
    Need(animated,"Dark Orb original mesh is static");
    for(unsigned i=0;i<10;++i){
        const auto bytes=Read(root/(i==9?"mesh.tga":"texture"+std::to_string(i)+".dds"));
        m2::assets::DecodedTexture image;
        Need(m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error,2*1024*1024)&&!image.rgba.empty(),
             "Dark Orb original texture rejected");
    }
    const auto load=[&](const std::string& name){
        const auto bytes=Read(root/(name+".m2effect"));
        BakedEffect effect;
        Need(DecodeBakedEffect(bytes.data(),bytes.size(),effect,error)&&effect.framesPerSecond==60&&effect.textureCount==9,
             "Dark Orb original particle layer rejected");
        return effect;
    };
    constexpr unsigned chargeLayers[]{3,3,4,3},flyLayers[]{4,4,4,5};
    for(unsigned grade=0;grade<4;++grade){
        for(unsigned i=0;i<chargeLayers[grade];++i){
            const auto layer=load("charge"+std::to_string(grade)+"-"+std::to_string(i));
            Need(SampleBakedEffect(layer,.148,false).empty()&&
                 std::any_of(layer.frames.begin(),layer.frames.end(),[](const auto& f){return !f.empty();}),
                 "Dark Orb charge does not follow the original MSA event");
        }
        const auto discard=[&](unsigned race){
            return load("discard"+std::to_string(grade)+"-race"+std::to_string(race));
        };
        const auto male=discard(2),female=discard(6);
        const auto left=SampleBakedEffect(male,1.52,false),right=SampleBakedEffect(female,1.52,false);
        Need(SampleBakedEffect(male,1.379,false).empty()&&!left.empty()&&!right.empty()&&
             std::hypot(left.front().x-right.front().x,left.front().y-right.front().y,left.front().z-right.front().z)>1.f,
             "Dark Orb release dust lost its race-specific right hand");
        for(unsigned i=0;i<flyLayers[grade];++i){
            const auto layer=load("fly"+std::to_string(grade)+"-"+std::to_string(i));
            Need(!SampleBakedEffect(layer,.85,false).empty()&&!SampleBakedEffect(layer,2.8,false).empty(),
                 "Dark Orb flight particles expire before the resource range");
        }
        unsigned impactMask=0;
        for(unsigned i=0;i<6;++i){
            const auto layer=load("impact"+std::to_string(grade)+"-"+std::to_string(i));
            for(const auto& f:layer.frames)for(const auto& entry:f)impactMask|=1u<<entry.particle.texture;
        }
        Need(impactMask==481u,"Dark Orb impact lost one or more original textures");
    }
    SwordShotFlight shot;
    shot.Start({0,0,0},{0,150,0},DarkOrbFlightProfile);
    shot.Advance(.04,{0,150,0});
    Need(shot.Impacted()&&shot.Location()[1]>100.f&&shot.Location()[1]<110.f,
         "Dark Orb does not use the original 50-unit collision radius");
    shot.Start({0,0,0},{0,12000,0},DarkOrbFlightProfile);
    shot.Advance(4.,{0,12000,0});
    Need(!shot.Flying()&&!shot.Impacted(),"Dark Orb exploded beyond the original range");
    std::cout<<"PASS Dark Orb original charge, mesh, flight radius, impact, and both right hands\n";
}
void CheckFingerStrike(const std::filesystem::path& root){
    constexpr unsigned masks[]{31,59,218,218};
    constexpr unsigned firstFrames[]{35,33,32,32};
    std::string error;
    for(unsigned grade=0;grade<4;++grade){
        auto raw=Read(root/("grade"+std::to_string(grade)+".m2effect"));
        BakedEffect effect;
        Need(DecodeBakedEffect(raw.data(),raw.size(),effect,error)&&effect.textureCount==8,"Finger Strike V3 rejected");
        const auto frame=std::find_if(effect.frames.begin(),effect.frames.end(),[](const auto& particles){return !particles.empty();});
        Need(std::distance(effect.frames.begin(),frame)==firstFrames[grade],"Wrong timing for Finger Strike grade");
        Need(SampleBakedEffect(effect,.50).empty()&&SampleBakedEffect(effect,1.35).empty(),"Particles outside cast");
        unsigned mask=0;
        bool modulate2x=false,rotation=false;
        for(const auto& rows:effect.frames)for(const auto& row:rows){
            const auto& q=row.particle;
            mask|=1u<<q.texture;
            rotation|=q.facing==ParticleFacing::Camera&&std::abs(q.rotation)>1;
            modulate2x|=q.modulate2x;
        }
        Need(mask==masks[grade]&&modulate2x==(grade!=1)&&rotation,"Lost original textures, rotation or color operation");
        raw[8]=2;
        if(grade!=1)
            Need(!DecodeBakedEffect(raw.data(),raw.size(),effect,error),"V2 must reject V3 particle flags");
    }
    for(unsigned i=0;i<8;++i){
        const auto raw=Read(root/("texture"+std::to_string(i)+".dds"));
        m2::assets::DecodedTexture image;
        Need(m2::assets::DecodeTexture(raw.data(),raw.size(),image,error),"Original Finger Strike DDS rejected");
    }
    std::cout<<"PASS Finger Strike effect: four event clocks, original textures, rotation and particle color operations\n";
}
}

void CheckDarkAura(const std::filesystem::path& root){
    std::vector<m2::effects::ParticleFrameEntry> previous;
    unsigned mask=0;
    for(unsigned i=0;i<4;++i){
        const auto raw=Read(root/("smoke"+std::to_string(i)+".m2effect"));
        m2::effects::BakedEffect track;
        std::string error;
        Need(!m2::effects::DecodeBakedEffect(raw.data(),raw.size(),track,error),"One-shot effect still requires empty endpoints");
        Need(m2::effects::DecodeBakedEffect(raw.data(),raw.size(),track,error,true),"Continuous smoke rejected");
        Need(track.textureCount==2&&track.framesPerSecond==30&&track.frames.size()==301,"Smoke section clock changed");
        const auto& first=track.frames.front();
        Need(first.size()==previous.size(),"Missing particles between smoke sections");
        for(unsigned j=0;j<first.size();++j)
            Need(first[j].id==previous[j].id&&first[j].particle.z==previous[j].particle.z,"Smoke jumped at section boundary");
        previous=track.frames.back();
        for(const auto& q:m2::effects::SampleBakedEffect(track,8.125))mask|=1u<<q.texture;
    }
    Need(mask==3,"Both original smoke layers must still emit");
    for(const char* name:{"smoke01.dds","smoke04.dds"}){
        const auto bytes=Read(root/name);
        m2::assets::DecodedTexture texture;
        std::string error;
        Need(m2::assets::DecodeTexture(bytes.data(),bytes.size(),texture,error),"Original smoke texture rejected");
    }
    std::cout<<"PASS Dark Aura: both smoke layers, continuous section boundaries and original textures\n";
}

void CheckDragonSwirl(const std::filesystem::path& root){
    constexpr unsigned layers[]{4,6,6,8};
    constexpr unsigned frames[]{16,25},indices[]{336,1056};
    constexpr const char* meshes[]{"yonggwonpa.mde","yonggwonpabig.mde"};
    std::string error;
    for(unsigned i=0;i<2;++i){
        const auto bytes=Read(root/meshes[i]);
        std::vector<m2::effects::EffectMesh> parts;
        Need(m2::effects::DecodeEffectMeshParts(bytes.data(),bytes.size(),parts,error)&&parts.size()==1,
             "Original Dragon Swirl mesh rejected");
        Need(parts[0].frames.size()==frames[i]&&parts[0].frames.back().size()==indices[i],"Original MDE layout changed");
    }
    for(unsigned grade=0;grade<4;++grade){
        for(unsigned layer=0;layer<layers[grade];++layer){
            const auto bytes=Read(root/("grade"+std::to_string(grade)+"-"+std::to_string(layer)+".m2effect"));
            m2::effects::BakedEffect effect;
            Need(m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),effect,error)&&effect.textureCount==4&&effect.framesPerSecond==60,
                 "Original Dragon Swirl particle layer rejected");
            Need(m2::effects::SampleBakedEffect(effect,.49).empty()&&
                 std::any_of(effect.frames.begin(),effect.frames.end(),[](const auto& frame){return !frame.empty();}),
                 "Particle effect must start at its original animation event");
        }
    }
    std::size_t total=0;
    for(const char* name:{"14.dds","2.dds","yong_gwon_pa copy.dds","gwangsinjugeomred.dds","wind.tga","yong_gwon_pa_twist-1 copy.tga"}){
        const auto bytes=Read(root/name);
        m2::assets::DecodedTexture texture;
        Need(m2::assets::DecodeTexture(bytes.data(),bytes.size(),texture,error),"Original Dragon Swirl texture rejected");
        total+=texture.rgba.size();
    }
    Need(total<=2*1024*1024,"Dragon Swirl exceeds the effect texture budget");
    std::cout<<"PASS Dragon Swirl: four grades, 24 particle layers, two original meshes and textures\n";
}

void CheckFear(const std::filesystem::path& root){
    constexpr unsigned counts[]{6,6,10,12};
    std::string error;
    const auto read=[&](const std::string& name){
        const auto bytes=Read(root/(name+".m2effect"));
        m2::effects::BakedEffect layer;
        Need(m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),layer,error)&&layer.framesPerSecond==60&&layer.textureCount==7,
             "Original Fear particle layer rejected");
        return layer;
    };
    for(unsigned grade=0;grade<4;++grade)for(unsigned i=0;i<counts[grade];++i){
        const auto layer=read("cast"+std::to_string(grade)+"-"+std::to_string(i));
        Need(m2::effects::SampleBakedEffect(layer,.05).empty()&&
             std::any_of(layer.frames.begin(),layer.frames.end(),[](const auto& frame){return !frame.empty();}),
             "Fear begins at the original cast event");
    }
    for(unsigned i=0;i<5;++i){
        const auto layer=read("aura"+std::to_string(i));
        Need(layer.frames.size()>180&&
             std::any_of(layer.frames.begin()+120,layer.frames.begin()+180,[](const auto& frame){return !frame.empty();}),
             "The original looping layer remains active after its warmup");
    }
    std::size_t bytesTotal=0;
    for(const char* name:{"2-star.dds","blueburn copy.dds","fear.dds","mine_edge copy.dds","feared.dds",
                         "shwe_ryoung _ji_core_edge copy_1.dds","v_ball_core copy.dds"}){
        const auto bytes=Read(root/name);
        m2::assets::DecodedTexture texture;
        Need(m2::assets::DecodeTexture(bytes.data(),bytes.size(),texture,error),"Original Fear DDS rejected");
        bytesTotal+=texture.rgba.size();
    }
    Need(bytesTotal<=2*1024*1024,"Fear exceeds the effect texture budget");
    std::cout<<"PASS Fear: four original casts, five persistent layers and seven textures\n";
}

void CheckDispel(const std::filesystem::path& root){
    std::string error;
    unsigned layerCount=0;
    const auto check=[&](const std::string& name,double earliest){
        const auto bytes=Read(root/(name+".m2effect"));
        m2::effects::BakedEffect layer;
        Need(m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),layer,error)&&
             layer.framesPerSecond==60&&layer.textureCount==10,("Dispel layer rejected: "+name).c_str());
        Need(std::any_of(layer.frames.begin(),layer.frames.end(),[](const auto& frame){return !frame.empty();})&&
             m2::effects::SampleBakedEffect(layer,earliest).empty(),("Dispel layer has invalid timing: "+name).c_str());
        ++layerCount;
        return bytes;
    };
    constexpr unsigned chargeLayers[]{5,6,6,6};
    constexpr unsigned impactLayers[]{6,6,6,7};
    for(unsigned grade=0;grade<4;++grade){
        for(unsigned i=0;i<chargeLayers[grade];++i){
            const auto name="charge"+std::to_string(grade)+"-"+std::to_string(i);
            if(i==2){
                const auto male=check(name+"-race2",.29),female=check(name+"-race6",.29);
                Need(male!=female,"Detached Dispel particles lost their distinct bone tracks");
            }else{
                check(name,.29);
            }
        }
        for(unsigned i=0;i<8;++i)check("flight"+std::to_string(grade)+"-"+std::to_string(i),0.);
        for(unsigned i=0;i<impactLayers[grade];++i)check("impact"+std::to_string(grade)+"-"+std::to_string(i),0.);
    }
    for(unsigned i=0;i<2;++i){
        const auto bytes=check("affect"+std::to_string(i),0.);
        m2::effects::BakedEffect affect;
        Need(m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),affect,error)&&affect.frames.size()>120&&
             std::any_of(affect.frames.begin()+90,affect.frames.begin()+120,[](const auto& frame){return !frame.empty();}),
             "Dispel affect has a complete warmed half-second cycle");
    }
    Need(layerCount==86,"Dispel sequence set incomplete");
    unsigned actorTracks=0;
    for(const auto& entry:std::filesystem::directory_iterator(root)){
        const auto name=entry.path().filename().string();
        if(name.rfind("actor-",0)!=0||entry.path().extension()!=".m2attach")continue;
        const auto bytes=Read(entry.path());
        m2::model::AttachmentPose track;
        Need(m2::model::DecodeAttachment(bytes.data(),bytes.size(),track,error)&&track.hands==1,
             "Original monster head attachment rejected");
        m2::model::Matrix4 matrix;
        Need(m2::model::SampleAttachment(track,{0,1,.5f},0,matrix),"Monster head interpolation failed");
        ++actorTracks;
    }
    Need(actorTracks>=23,"Missing monster head animation tracks");
    m2::effects::SwordShotFlight standard,perfect;
    constexpr m2::effects::SwordShotFlight::Position launch{0,0,0},target{0,1800,0},moving{250,1750,0};
    standard.Start(launch,target,m2::effects::DispelFlightProfile(0));
    perfect.Start(launch,target,m2::effects::DispelFlightProfile(3));
    standard.Advance(.30,target);perfect.Advance(.30,target);
    Need(standard.Location()[1]>280.f&&standard.Location()[1]<320.f&&
         perfect.Location()[1]>420.f&&perfect.Location()[1]<470.f,"Dispel grade changes the original launch speed");
    standard.Advance(1.4,moving);perfect.Advance(1.4,moving);
    Need(standard.Flying()&&perfect.Impacted(),"Dispel follows the moving target at the original grade-specific speed");
    standard.Advance(2.,moving);
    Need(standard.Impacted()&&std::abs(standard.Location()[0]-moving[0])<20.f,
         "Standard Dispel arrives at the moved target");
    for(unsigned i=0;i<10;++i){
        const auto bytes=Read(root/("texture"+std::to_string(i)+".dds"));
        m2::assets::DecodedTexture texture;
        Need(m2::assets::DecodeTexture(bytes.data(),bytes.size(),texture,error),"Original Dispel DDS rejected");
    }
    std::cout<<"PASS Dispel: four original grades, 86 particle sequences and 10 textures\n";
}

void CheckAmbush(const std::filesystem::path& root){
    constexpr unsigned layers[4][3]={{4,1,4},{4,1,5},{7,2,6},{7,2,6}};
    constexpr double times[]{.026923,.299145,.448718};
    std::string error;unsigned count=0,textureMask=0;
    for(unsigned grade=0;grade<4;++grade)for(unsigned phase=0;phase<3;++phase)for(unsigned layer=0;layer<layers[grade][phase];++layer){
        const auto raw=Read(root/("grade"+std::to_string(grade)+"-"+std::to_string(phase)+"-"+std::to_string(layer)+".m2effect"));
        BakedEffect effect;
        Need(DecodeBakedEffect(raw.data(),raw.size(),effect,error),"Original Ambush sequence rejected");
        Need(effect.framesPerSecond==60&&effect.textureCount==5&&effect.frames.front().empty()&&effect.frames.back().empty(),
             "Ambush sequence sampling, texture catalog or lifetime changed");
        Need(SampleBakedEffect(effect,times[phase]-.001).empty(),"Ambush effect emitted before its original MSA event");
        bool emitted=false;
        for(unsigned tick=0;tick<120;++tick)for(const auto& q:SampleBakedEffect(effect,tick/120.)){
            Need(q.birthFrame/60.>=times[phase]&&q.texture<5,"Ambush particle birth or texture escaped its original phase");
            textureMask|=1u<<q.texture;emitted=true;
        }
        Need(emitted,"An original Ambush layer was lost");++count;
    }
    Need(count==49&&textureMask==31,"Original Ambush phases are incomplete");
    std::size_t bytes=0;
    for(unsigned i=0;i<5;++i){
        const auto raw=Read(root/("texture"+std::to_string(i)+".dds"));m2::assets::DecodedTexture image;
        Need(m2::assets::DecodeTexture(raw.data(),raw.size(),image,error,2*1024*1024),"Original Ambush DDS rejected");bytes+=image.rgba.size();
    }
    Need(bytes<=2*1024*1024,"Ambush original textures exceed the runtime budget");
    m2::model::AttachmentPose male,female;
    const auto a=Read(root/"race1.m2attach"),b=Read(root/"race5.m2attach");
    Need(m2::model::DecodeAttachment(a.data(),a.size(),male,error)&&m2::model::DecodeAttachment(b.data(),b.size(),female,error)&&
         male.hands==1&&female.hands==1&&a!=b,"Ambush requires distinct original right-hand tracks for both Ninja models");
    FlatParticle particle;particle.x=1;particle.y=2;particle.z=3;particle.displacement={3,4,5};particle.birthFrame=17;
    particle.facing=ParticleFacing::Stretch;
    const std::array<float,16> birth{0,1,0,0,-1,0,0,0,0,0,1,0,10,20,30,1};
    auto current=birth;current[12]+=100;
    auto detached=particle,attached=particle;
    AttachParticle(detached,birth);AttachParticle(attached,current);
    Need(detached.x==8&&detached.y==21&&detached.z==33&&attached.x==108&&attached.y==21&&
         detached.displacement==std::array<float,3>{-4,3,5}&&attached.displacement==detached.displacement&&
         attached.birthFrame==17&&attached.facing==ParticleFacing::Stretch,
         "Attached and detached Ambush particles preserve emission transforms and stretched billboard velocity");
    std::cout<<"PASS Ambush: 49 original layers, three MSA phases, five DDS textures, both right hands and attached/detached particle transforms\n";
}
int main(int argc,char** argv){
    try{
        if(argc==3&&std::string(argv[1])=="--dark"){CheckDarkStrike(argv[2]);return 0;}
        if(argc==3&&std::string(argv[1])=="--talisman"){CheckFlyingTalisman(argv[2]);return 0;}
        if(argc==3&&std::string(argv[1])=="--lightning"){CheckLightningShot(argv[2]);return 0;}
        if(argc==3&&std::string(argv[1])=="--fire-arrow"){CheckFireArrow(argv[2]);return 0;}
        if(argc==3&&std::string(argv[1])=="--flame-strike"){CheckFlameStrike(argv[2]);return 0;}
        if(argc==3&&std::string(argv[1])=="--flame-spirit"){CheckFlameSpirit(argv[2]);return 0;}
        if(argc==3&&std::string(argv[1])=="--dark-protection"){CheckDarkProtection(argv[2]);return 0;}
        if(argc==3&&std::string(argv[1])=="--spirit-strike"){CheckSpiritStrike(argv[2]);return 0;}
        if(argc==3&&std::string(argv[1])=="--dark-orb"){CheckDarkOrb(argv[2]);return 0;}
        if(argc==3&&std::string(argv[1])=="--dark-aura"){CheckDarkAura(argv[2]);return 0;}
        if(argc==3&&std::string(argv[1])=="--dragon-swirl"){CheckDragonSwirl(argv[2]);return 0;}
        if(argc==3&&std::string(argv[1])=="--fear"){CheckFear(argv[2]);return 0;}
        if(argc==3&&std::string(argv[1])=="--dispel"){CheckDispel(argv[2]);return 0;}
        if(argc==3&&std::string(argv[1])=="--finger"){CheckFingerStrike(argv[2]);return 0;}
        if(argc==3&&std::string(argv[1])=="--ambush"){CheckAmbush(argv[2]);return 0;}
        if(argc==3&&std::string(argv[1])=="--strike"){CheckStrike(argv[2]);return 0;}
        Need(argc==2,"Missing Pulso effect root");
        const std::filesystem::path root=argv[1];
        const auto male=CheckSequence(Read(root/"race0.m2effect"));
        const auto female=CheckSequence(Read(root/"race4.m2effect"));
        Need(male!=female,"Distinct original attachments collapsed");
        std::size_t rgbaBytes=0;
        for(unsigned i=0;i<4;++i){
            const auto texture=Read(root/("texture"+std::to_string(i)+".dds"));
            m2::assets::DecodedTexture decoded;
            std::string error;
            Need(m2::assets::DecodeTexture(texture.data(),texture.size(),decoded,error,2*1024*1024),"Original DDS rejected");
            rgbaBytes+=decoded.rgba.size();
        }
        Need(rgbaBytes<=2*1024*1024,"Original textures exceed graphics budget");
        std::cout<<"PASS Pulso effect: original textures, distinct anchors, emission phases, interpolation and limits\n";
        return 0;
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
