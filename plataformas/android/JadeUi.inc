    // Native UI art in jade.rgba. Coordinates below match herramientas/jade.cjs.
    Texture jade;
    void LoadJade(d3dlite::Device& dev){
        DecodedTexture atlas;
        atlas.width=1024;atlas.height=896;
        const auto bytes=atlas.width*atlas.height*4;
        std::string reason;
        if(!AssetBytes("jade.rgba",atlas.rgba,reason,bytes)||atlas.rgba.size()!=bytes)
            throw std::runtime_error("Atlas de interfaz incompleto: "+reason);
        jade=textures["jade-mobile"]=Upload(dev,atlas);
    }
    Sprite Jade(float x,float y,float w,float h)const{
        return {jade,(x+.5f)/1024.f,(y+.5f)/896.f,(x+w-.5f)/1024.f,(y+h-.5f)/896.f};
    }
    // Fixed ornamental ends, stretch only the central band. One batch per control.
    enum class Enamel {Bronze,Active,Red,Field,Focus};
    void EnamelBar(d3dlite::Device& dev,Rect r,Enamel style,std::uint32_t tint=0xffffffff)const{
        if(r.w<=0||r.h<=0)return;
        const int n=int(style);
        const float x=n<3?448.f:672.f,y=80.f*(n<3?n:n-3);
        const float side=std::min(r.h*.55f,r.w*.38f);
        QuadBatch batch(*this,dev,jade);
        batch.Add(Jade(x,y,44,80),{r.x,r.y,side,r.h},tint);
        batch.Add(Jade(x+44,y,136,80),{r.x+side,r.y,r.w-2*side,r.h},tint);
        batch.Add(Jade(x+180,y,44,80),{r.x+r.w-side,r.y,side,r.h},tint);
        batch.Flush();
    }
    void JadePanel(d3dlite::Device& dev,Rect r,bool inner=false)const{
        if(r.w<=0||r.h<=0)return;
        if(r.h<48||r.w<48){EnamelBar(dev,r,Enamel::Field);return;}
        const float corner=std::min({inner?28.f:38.f,r.w*.48f,r.h*.48f});
        const float xs[]={0,corner,r.w-corner,r.w},ys[]={0,corner,r.h-corner,r.h};
        const float uv[]={0,88,136,224};
        QuadBatch batch(*this,dev,jade);
        for(int j=0;j<3;++j)for(int i=0;i<3;++i){
            const float u=uv[i]+(inner?224:0);
            batch.Add(Jade(u,uv[j],uv[i+1]-uv[i],uv[j+1]-uv[j]),
                      {r.x+xs[i],r.y+ys[j],xs[i+1]-xs[i],ys[j+1]-ys[j]},inner?0xedffffff:0xfcffffff);
        }
        // Keep text and buttons on top of the ink landscape.
        if(!inner&&r.w>=300&&r.h>=170){
            const float h=std::min(r.w*.355f,r.h*.48f);
            batch.Add(Jade(515,642,505,248),{r.x+6,r.y+r.h-h-7,r.w-12,h},0x40ffffff);
            batch.Add(Jade(612,604,404,28),{r.x+r.w*.29f,r.y+1,r.w*.42f,16},0xd0ffffff);
        }
        batch.Flush();
    }
    void Medal(d3dlite::Device& dev,Rect r,int index,std::uint32_t tint=0xffffffff)const{
        Blit(dev,Jade(200.f*index,240,200,200),r,tint);
    }
    void Insignia(d3dlite::Device& dev,Rect r,unsigned mark,std::uint32_t tint=0xffffffff)const{
        Blit(dev,Jade(615+50.f*mark,543,46,46),r,tint);
    }
    void Ornament(d3dlite::Device& dev,float cx,float cy,float w)const{
        const float h=std::min(w*.073f,25.f);
        Blit(dev,Jade(612,604,404,28),{cx-w/2,cy-h/2,w,h});
    }
    enum class Resource {Life,Mana,Experience};
    // The end caps stay square. Crop the fill in texture space so low values
    // retain their scale and the tips never extend past the current amount.
    void JewelGauge(d3dlite::Device& dev,Rect r,Resource kind,double amount,double trail=0,
                    std::uint32_t rim=0xffffffff,float flash=0)const{
        const unsigned row=unsigned(kind);
        const float y=642+57.f*row;
        const float unit=std::min(r.h/50,r.w/108);
        if(unit<=0)return;
        const float start=r.x+48*unit,end=r.x+r.w-26*unit;
        const float span=end-start;
        QuadBatch batch(*this,dev,jade);
        batch.Add(Jade(2,y,48,50),{r.x,r.y,48*unit,r.h},rim);
        batch.Add(Jade(50,y,426,50),{start,r.y,span,r.h},rim);
        batch.Add(Jade(476,y,26,50),{end,r.y,26*unit,r.h},rim);
        const float fill=std::clamp(float(amount),0.f,1.f);
        const auto paint=[&](float fraction,unsigned index,std::uint32_t color){
            if(fraction<=0)return;
            auto layer=Jade(4,816+25.f*index,436,21);
            layer.r=layer.l+fraction*(layer.r-layer.l);
            batch.Add(layer,{start,r.y+r.h*.23f,span*fraction,r.h*.54f},color);
        };
        if(trail>fill)paint(std::clamp(float(trail),0.f,1.f),2,0xffffbc74);
        paint(fill,row,0xffffffff);
        if(kind==Resource::Experience){
            if(flash>0&&fill>0)batch.Add(Jade(10,866,12,5),{start,r.y+r.h*.23f,span*fill,r.h*.54f},(std::uint32_t(170*flash)<<24)|0x00ffffff);
            for(int i=1;i<=3;++i){
                const float x=start+i*span/4;
                const auto tick=Jade(22,866,8,6);
                for(float edge:{.14f,.74f})
                    batch.Add(tick,{x-3*unit,r.y+r.h*edge,6*unit,r.h*.12f});
            }
        }
        batch.Flush();
    }
