#pragma once
#include "EffectGlState.h"
#include <m2/assets/TextureDecoder.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

namespace m2mapgl {
enum class Progress { Pending, Complete, Failed };
struct TransferBudget {
    std::size_t bytes;
    unsigned operations;
    void Consume(std::size_t count){
        bytes-=count;
        --operations;
    }
};

inline std::size_t MipBytes(unsigned width,unsigned height){
    std::size_t total=0;
    for(;;){
        total+=std::size_t(width)*height*4;
        if(width==1&&height==1)return total;
        width=std::max(1u,width/2);
        height=std::max(1u,height/2);
    }
}

inline void StepRgbaRows(const m2::assets::DecodedTexture& image,unsigned& row,TransferBudget& budget){
    if(row==image.height||!budget.operations)return;
    const auto rowBytes=std::size_t(image.width)*4;
    const auto rows=static_cast<unsigned>(std::min<std::size_t>(image.height-row,budget.bytes/rowBytes));
    if(!rows)return;
    glTexSubImage2D(GL_TEXTURE_2D,0,0,row,image.width,rows,GL_RGBA,GL_UNSIGNED_BYTE,image.rgba.data()+row*rowBytes);
    row+=rows;
    budget.Consume(rows*rowBytes);
}

// Uploading never samples a texture, so leave sampler bindings untouched.
struct TextureBindings {
    GLint active=0,texture=0;
    TextureBindings(){
        glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);
    }
    ~TextureBindings(){
        glBindTexture(GL_TEXTURE_2D,texture);
        glActiveTexture(active);
    }
};

// The texture map owns each new GL name, including on cancellation.
struct TextureCursor {
    unsigned row=0;

    template<class Stats>
    Progress Step(std::map<std::string,m2::assets::DecodedTexture>& images,
                  std::map<std::string,GLuint>& textures,Stats& stats,std::size_t gpuLimit,
                  TransferBudget& budget,std::string& error){
        if(images.empty())return Progress::Complete;
        TextureBindings state;
        m2fxgl::TextureUnpackState unpack;
        while(!images.empty()&&budget.operations){
            const auto front=images.begin();
            const auto& image=front->second;
            if(!image.width||!image.height||image.width>2048||image.height>2048||
               image.rgba.size()!=std::size_t(image.width)*image.height*4){
                error="Textura de mapa incompatible";
                return Progress::Failed;
            }
            const auto rowBytes=std::size_t(image.width)*4;
            if(row<image.height&&budget.bytes<rowBytes)return Progress::Pending;

            if(!row){
                const auto size=MipBytes(image.width,image.height);
                if(stats.textureBytes+stats.geometryBytes+size>gpuLimit){
                    error="Texturas de mapa fuera de presupuesto";
                    return Progress::Failed;
                }
                auto [texture,inserted]=textures.try_emplace(front->first,0);
                if(!inserted){
                    error="Textura de mapa duplicada";
                    return Progress::Failed;
                }
                glGenTextures(1,&texture->second);
                glBindTexture(GL_TEXTURE_2D,texture->second);
                // Supply complete images directly when they fit the current turn.
                const bool whole=image.rgba.size()<=budget.bytes;
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,image.width,image.height,0,GL_RGBA,GL_UNSIGNED_BYTE,
                             whole?image.rgba.data():nullptr);
                if(whole){
                    row=image.height;
                    budget.Consume(image.rgba.size());
                }
                if(!texture->second||glGetError()!=GL_NO_ERROR){
                    error="No se pudo reservar una textura de mapa";
                    return Progress::Failed;
                }
                if(whole&&(!budget.operations||!budget.bytes))return Progress::Pending;
            }else glBindTexture(GL_TEXTURE_2D,textures.at(front->first));

            if(row<image.height){
                StepRgbaRows(image,row,budget);
                if(glGetError()!=GL_NO_ERROR){
                    error="No se pudo subir una textura de mapa";
                    return Progress::Failed;
                }
                if(row<image.height||!budget.bytes)return Progress::Pending;
                continue;
            }

            glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
            budget.Consume(0);
            if(glGetError()!=GL_NO_ERROR){
                error="No se pudieron generar los mipmaps del mapa";
                return Progress::Failed;
            }
            stats.textureBytes+=MipBytes(image.width,image.height);
            ++stats.textures;
            images.erase(front);
            row=0;
        }
        return images.empty()?Progress::Complete:Progress::Pending;
    }
};

// Mesh uploads only change the VAO and array buffer. The element binding
// belongs to the new VAO, so restoring the original VAO also restores its EBO.
struct MeshBindings {
    GLint vao=0,array=0;
    MeshBindings(){
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&array);
    }
    ~MeshBindings(){
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,array);
    }
};

struct MeshCursor {
    std::uint32_t property=0;
    std::size_t vertexBytes=0,indexBytes=0;
};

inline void StepBuffer(GLuint buffer,const void* source,std::size_t size,std::size_t& offset,TransferBudget& budget){
    if(offset==size||!budget.bytes||!budget.operations)return;
    const auto count=std::min(size-offset,budget.bytes);
    glBindBuffer(GL_ARRAY_BUFFER,buffer);
    glBufferSubData(GL_ARRAY_BUFFER,offset,count,static_cast<const std::uint8_t*>(source)+offset);
    offset+=count;
    budget.Consume(count);
}
}
