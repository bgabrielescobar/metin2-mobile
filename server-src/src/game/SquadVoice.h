#pragma once
// The words of a squad member: a small neural language model (metin2-local/ia-escuadrones/hablar.py). It writes a message word by word from
// the situation, the character of the speaker and what a player has just said to it. It may also choose to keep quiet: silence is one more word.
// There are no stored sentences here or in the network file, only the vocabulary and the weights. Must match hablar.py.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
namespace squads {
enum Event {MEET,START,KILL,DIE,WOUNDED,MATE_DOWN,FLEES,WINNING,LOSING,VICTORY,DEFEAT,RETURN,WAITING,REPLY,EVENTS};
enum Tone {FIERCE,MOCKING,NOBLE,FRIENDLY,CAUTIOUS,TONES};
struct Names {std::string rival,guild,mine,self;};                       // what <rival>, <gremio>, <mio> and <yo> stand for
class Voice {
    static constexpr int END=0,SILENT=1,PAD=2,MAXLEN=24;
    int words=0,window=0,emb=0,msg=0,hidden=0,bins=0,in=0;
    std::vector<std::string> vocab;std::vector<float> E,D,W1,b1,W2,b2;
    static uint32_t Hash(const std::string& s) {uint32_t h=2166136261u;for(unsigned char c:s)h=(h^c)*16777619u;return h;}
public:
    bool Ready() const {return words>0;}
    bool Load(const char* path) {
        words=0;FILE* f=std::fopen(path,"rb");if(!f)return false;
        char magic[4];uint32_t h[9]={};bool ok=std::fread(magic,1,4,f)==4 && !std::memcmp(magic,"M2SV",4) && std::fread(h,4,9,f)==9 && h[0]==1 && h[1]>3 && h[1]<20000 &&
            h[2]>0 && h[2]<=16 && h[3]>0 && h[3]<=128 && h[4]>0 && h[4]<=128 && h[5]>0 && h[5]<=512 && h[6]>0 && h[6]<=65536 && h[7]==EVENTS && h[8]==TONES;
        const int n=ok?static_cast<int>(h[1]):0;window=h[2];emb=h[3];msg=h[4];hidden=h[5];bins=h[6];in=EVENTS+TONES+msg+window*emb;
        vocab.assign(n,{});for(auto& w:vocab) {const int len=ok?std::fgetc(f):EOF;ok=ok && len!=EOF;if(ok && len) {w.resize(len);ok=std::fread(&w[0],1,len,f)==static_cast<size_t>(len);}}
        auto read=[&](std::vector<float>& v,size_t size) {if(!ok)return;v.resize(size);ok=std::fread(v.data(),4,size,f)==size;for(float x:v)ok=ok && std::isfinite(x);};
        if(ok) {read(E,size_t(bins)*msg);read(D,size_t(n)*emb);read(W1,size_t(in)*hidden);read(b1,hidden);read(W2,size_t(hidden)*n);read(b2,n);}
        ok=ok && std::fgetc(f)==EOF;std::fclose(f);if(ok)words=n;return ok;
    }
    // Lower case without accents, so that "¿Eres un Bót?" and "eres un bot" read the same.
    static std::string Plain(const std::string& s) {
        std::string out;
        for(size_t i=0;i<s.size();++i) {
            const unsigned char c=s[i];
            if(c<128) {if((c>='a' && c<='z') || (c>='0' && c<='9') || c==' ')out+=char(c);else if(c>='A' && c<='Z')out+=char(c+32);continue;}
            if(c==0xc3 && i+1<s.size()) {
                unsigned char d=s[++i];if(d>=0x80 && d<=0x9e && d!=0x97)d+=0x20;                    // capital to small
                const char* base="aaaaaa\0ceeeeiiii\0nooooo\0\0uuuuy\0y";if(d>=0xa0)if(const char b=base[d-0xa0])out+=b;
            }else while(i+1<s.size() && (static_cast<unsigned char>(s[i+1])&0xc0)==0x80)++i;
        }return out;
    }
    std::vector<int> Buckets(const std::string& text) const {
        std::vector<int> out;const std::string s=Plain(text);size_t i=0;int count=0;
        while(i<s.size() && count<12) {
            while(i<s.size() && s[i]==' ')++i;
            std::string w;while(i<s.size() && s[i]!=' ') {if(w.empty() || w.back()!=s[i])w+=s[i];++i;}
            if(w.empty())break;
            w.resize(std::min<size_t>(w.size(),16));++count;out.push_back(Hash("="+w)%bins);
            const std::string p="^"+w+"$";for(size_t k=0;k<w.size();++k)out.push_back(Hash(p.substr(k,3))%bins);
        }
        if(out.size()>60)out.resize(60);return out;
    }
    void Score(int event,int tone,const std::vector<int>& heard,const std::vector<int>& past,std::vector<float>& z) const {
        std::vector<float> x(in,0.f),h(b1);x[event]=1;x[EVENTS+tone]=1;
        float* m=x.data()+EVENTS+TONES;for(int b:heard)for(int k=0;k<msg;++k)m[k]+=E[size_t(b)*msg+k];
        const float norm=1/std::sqrt(static_cast<float>(std::max<size_t>(1,heard.size())));for(int k=0;k<msg;++k)m[k]*=norm;
        for(int i=0;i<window;++i)std::copy_n(D.data()+size_t(past[i])*emb,emb,m+msg+i*emb);
        for(int i=0;i<in;++i)if(x[i]!=0)for(int j=0;j<hidden;++j)h[j]+=x[i]*W1[size_t(i)*hidden+j];
        z=b2;for(int j=0;j<hidden;++j)if(h[j]>0)for(int k=0;k<words;++k)z[k]+=h[j]*W2[size_t(j)*words+k];
    }
    // Empty when it prefers silence, or when it would name somebody who is not there.
    std::string Speak(int event,int tone,const std::string& message,const Names& names,float temperature,const std::function<float()>& dice) const {
        if(!Ready())return {};
        const auto heard=Buckets(message);std::vector<int> past(window,PAD);std::vector<float> z;std::string out;
        for(int i=0;i<MAXLEN;++i) {
            Score(event,tone,heard,past,z);z[PAD]=-1e9f;if(i)z[SILENT]=-1e9f;
            const float top=*std::max_element(z.begin(),z.end());float sum=0;
            for(auto& v:z) {v=std::exp((v-top)/temperature);if(v<.02f)v=0;sum+=v;}
            float left=dice()*sum;int pick=-1;for(int k=0;k<words;++k)if(z[k]>0) {pick=k;left-=z[k];if(left<0)break;}
            if(pick==SILENT)return {};if(pick==END)break;
            std::string w=vocab[pick];const size_t at=w.find('<');
            if(at!=std::string::npos) {
                const std::string key=w.substr(at);const std::string& who=key=="<rival>"?names.rival:key=="<gremio>"?names.guild:key=="<mio>"?names.mine:names.self;
                if(who.empty())return {};w=w.substr(0,at)+who;
            }
            out+=w;past.erase(past.begin());past.push_back(pick);
        }
        const size_t first=out.find_first_not_of(' ');return first==std::string::npos?std::string():out.substr(first);
    }
};
}
