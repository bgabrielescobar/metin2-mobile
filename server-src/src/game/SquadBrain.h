#pragma once
// The mind of a squad member: a small neural network trained by reinforcement learning (metin2-local/ia-escuadrones).
// It receives what the bot perceives and returns one of 17 raw actions. There are no states, scripts or tactical rules here: the only
// "rules" are the physical ones (a wall, a reach, a cooldown) expressed as a mask of impossible actions. Encode() must match simulador.py.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
namespace squads {
constexpr int OBS=63,WAR_OBS=66,ACT=17;                                  // guild wars add two traits and the score
constexpr float SPECIAL_SECONDS[4]={20,12,15,12},POWER_SECONDS=8,HEAL_SECONDS=25,HIT_SECONDS=1,REACH[4]={2.5f,2.5f,2.5f,7.5f};
constexpr float VIEW_M=40,RUMOR_M=90;
enum Action {WAIT=0,MOVE=1,HIT=9,POWER=12,SPECIAL=15,HEAL=16};           // MOVE+0..7 direction, HIT/POWER+0..2 which of the three nearest enemies
struct Mate {float dx,dy,hp;};                                           // meters from the bot
struct Foe {float ux,uy,dist,hp;int around;bool onMe,moving,inside,slowed;};  // ux,uy: direction of the path that leads to it
struct View {
    int job=0;float hp=1,cdHit=0,cdPower=0,cdSpecial=0,cdHeal=0,hurt=0,lastX=0,lastY=0;bool blocked[8]={};
    int mates=0;Mate mate[5]={};int seen=0,close=0,foes=0;Foe foe[3]={};
    bool rumor=false;float rumorX=0,rumorY=0,rumorDist=0;
    float brave=0,loyal=0,lead=0;                                        // only the network of the guild wars reads them
};
inline void Encode(const View& v,float* o,bool* can) {
    std::memset(o,0,sizeof(float)*WAR_OBS);std::memset(can,0,sizeof(bool)*ACT);can[WAIT]=true;
    o[0]=v.hp;o[1+v.job]=1;o[5]=v.cdHit/HIT_SECONDS;o[6]=v.cdPower/POWER_SECONDS;o[7]=v.cdSpecial/20;o[8]=v.cdHeal/HEAL_SECONDS;
    float sx=0,sy=0,sh=0,low=1;int lowest=-1;
    for(int i=0;i<v.mates;++i) {
        const Mate& m=v.mate[i];sx+=m.dx;sy+=m.dy;sh+=m.hp;
        if(m.hp<low && m.dx*m.dx+m.dy*m.dy<225) {low=m.hp;lowest=i;}
    }
    o[9]=v.mates/5.f;
    if(v.mates) {const float cx=sx/v.mates,cy=sy/v.mates,d=std::sqrt(cx*cx+cy*cy),k=d<10?.1f:1/d;o[10]=cx*k;o[11]=cy*k;o[12]=sh/v.mates;}
    o[13]=low;if(lowest>=0) {o[14]=v.mate[lowest].dx/15;o[15]=v.mate[lowest].dy/15;}
    o[16]=std::min(1.f,v.hurt);o[17]=v.lastX;o[18]=v.lastY;
    for(int k=0;k<8;++k) {o[19+k]=v.blocked[k]?1.f:0.f;can[MOVE+k]=!v.blocked[k];}
    o[27]=v.seen/6.f;o[28]=v.close/6.f;const bool ready=v.cdHit<=0;
    for(int k=0;k<v.foes;++k) {
        const Foe& f=v.foe[k];float* p=o+29+10*k;
        p[0]=1;p[1]=f.ux;p[2]=f.uy;p[3]=f.dist/VIEW_M;p[4]=f.hp;p[5]=f.around/5.f;p[6]=f.onMe;p[7]=f.moving;p[8]=f.inside;p[9]=f.slowed;
        if(f.inside && ready) {can[HIT+k]=true;can[POWER+k]=v.cdPower<=0;}
    }
    if(ready && v.cdSpecial<=0)can[SPECIAL]=v.job==0?v.seen>0:v.job==3?std::min(low,v.hp)<.95f:v.foes>0 && v.foe[0].inside;
    can[HEAL]=v.cdHeal<=0 && v.hp<.95f;
    if(!v.seen && v.rumor) {o[59]=1;o[60]=v.rumorX;o[61]=v.rumorY;o[62]=v.rumorDist/RUMOR_M;}
    o[63]=v.brave;o[64]=v.loyal;o[65]=std::max(-1.f,std::min(1.f,v.lead/10));
}
class Brain {
    int inputs=0,hidden=0;std::vector<float> w1,b1,w2,b2,w3,b3;
    static void Layer(const float* in,int n,const std::vector<float>& w,const std::vector<float>& b,int m,float* out) {
        for(int j=0;j<m;++j)out[j]=b[j];
        for(int i=0;i<n;++i)if(const float x=in[i];x!=0)for(int j=0;j<m;++j)out[j]+=x*w[i*m+j];
    }
public:
    bool Ready() const {return hidden>0;}
    bool Load(const char* path) {
        hidden=0;FILE* f=std::fopen(path,"rb");if(!f)return false;
        char magic[4];uint32_t head[4]={};bool ok=std::fread(magic,1,4,f)==4 && !std::memcmp(magic,"M2SQ",4) && std::fread(head,4,4,f)==4 &&
            head[0]==1 && (head[1]==OBS || head[1]==WAR_OBS) && head[3]==ACT && head[2]>=8 && head[2]<=256;
        const int h=static_cast<int>(head[2]);inputs=static_cast<int>(head[1]);
        auto read=[&](std::vector<float>& v,size_t n) {if(!ok)return;v.resize(n);ok=std::fread(v.data(),4,n,f)==n;for(float x:v)ok=ok && std::isfinite(x);};
        read(w1,inputs*h);read(b1,h);read(w2,h*h);read(b2,h);read(w3,h*ACT);read(b3,ACT);
        ok=ok && std::fgetc(f)==EOF;std::fclose(f);if(ok)hidden=h;return ok;
    }
    void Think(const float* obs,float* score) const {
        float a[256],b[256];
        Layer(obs,inputs,w1,b1,hidden,a);for(int i=0;i<hidden;++i)a[i]=std::max(a[i],0.f);
        Layer(a,hidden,w2,b2,hidden,b);for(int i=0;i<hidden;++i)b[i]=std::max(b[i],0.f);
        Layer(b,hidden,w3,b3,ACT,score);
    }
    // Draws an action with the probabilities the network assigns. dice: [0,1). A temperature below 1 makes it surer of itself.
    int Decide(const View& v,float dice,float temperature,float* chosen=nullptr) const {
        float o[WAR_OBS],score[ACT],p[ACT];bool can[ACT];Encode(v,o,can);Think(o,score);
        float top=-1e30f,sum=0;for(int i=0;i<ACT;++i)if(can[i])top=std::max(top,score[i]);
        for(int i=0;i<ACT;++i) {p[i]=can[i]?std::exp((score[i]-top)/temperature):0;sum+=p[i];}
        float left=dice*sum;int pick=WAIT;
        for(int i=0;i<ACT;++i)if(can[i]) {pick=i;left-=p[i];if(left<0)break;}
        if(chosen)*chosen=p[pick]/sum;return pick;
    }
};
}
