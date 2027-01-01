#pragma once
#include <GLES3/gl3.h>
namespace m2fxgl {
inline void Enabled(GLenum state,GLboolean value){if(value)glEnable(state);else glDisable(state);}
// Detach any PBO while passing a CPU pointer to GL.
struct TextureUnpackState {
    GLint buffer=0,alignment=0,rowLength=0,skipRows=0,skipPixels=0;
    explicit TextureUnpackState(bool world=false){
        if(world){
            alignment=4;
            glPixelStorei(GL_UNPACK_ALIGNMENT,1);
            return;
        }
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&buffer);
        glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);
        glGetIntegerv(GL_UNPACK_ROW_LENGTH,&rowLength);
        glGetIntegerv(GL_UNPACK_SKIP_ROWS,&skipRows);
        glGetIntegerv(GL_UNPACK_SKIP_PIXELS,&skipPixels);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS,0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
    }
    ~TextureUnpackState(){
        glPixelStorei(GL_UNPACK_ALIGNMENT,alignment);
        glPixelStorei(GL_UNPACK_ROW_LENGTH,rowLength);
        glPixelStorei(GL_UNPACK_SKIP_ROWS,skipRows);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS,skipPixels);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,buffer);
    }
};
// The surrounding d3dlite renderer caches state. Restore every state directly
// touched here, including the entry VAO's EBO and the active texture unit.
struct State {
    GLint program=0,vao=0,array=0,element=0,active=0,texture=0,sampler=0;
    GLint viewport[4]{},scissor[4]{},depthFunction=0,cullMode=0,frontFace=0,unpack=0;
    GLint srcRGB=0,dstRGB=0,srcAlpha=0,dstAlpha=0,equationRGB=0,equationAlpha=0;
    GLboolean depth=0,blend=0,cull=0,scissorTest=0,stencil=0,discard=0,offset=0,depthMask=0,colorMask[4]{};
    GLfloat depthRange[2]{};
    // Only for the outer world draw on the full EGL surface. The following
    // d3dlite pass binds its own program, VAO and textures. Nested effects
    // still snapshot the caller's state or use the supplied entry.
    State(int width,int height){
        // The world owns the default EGL framebuffer. Establish the extra
        // bindings used by the shadow, terrain, object, tree and water passes
        // once, outside Restore(), which also runs after each nested pass.
        worldSurface_=true;
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        glBindRenderbuffer(GL_RENDERBUFFER,0);
        glClearColor(0,0,0,1);
        glClearDepthf(1);
        glEnable(GL_DITHER);
        glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
        glPixelStorei(GL_PACK_ALIGNMENT,4);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS,0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
        for(unsigned unit=0;unit<5;++unit){
            glActiveTexture(GL_TEXTURE0+unit);
            glBindTexture(GL_TEXTURE_2D_ARRAY,0);
            if(unit){glBindTexture(GL_TEXTURE_2D,0);glBindSampler(unit,0);}
        }
        active=GL_TEXTURE0;
        viewport[2]=scissor[2]=width;
        viewport[3]=scissor[3]=height;
        depthFunction=GL_LESS;
        depthMask=GL_TRUE;
        depthRange[1]=1.f;
        for(auto& channel:colorMask)channel=GL_TRUE;
        cullMode=GL_BACK;
        frontFace=GL_CCW;
        unpack=4;
        srcRGB=srcAlpha=GL_ONE;
        dstRGB=dstAlpha=GL_ZERO;
        equationRGB=equationAlpha=GL_FUNC_ADD;
        Restore();
    }
    explicit State(const State* entry=nullptr){
        if(entry){*this=*entry;glActiveTexture(GL_TEXTURE0);return;}
        glGetIntegerv(GL_CURRENT_PROGRAM,&program);glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&array);glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING,&element);
        glGetIntegerv(GL_ACTIVE_TEXTURE,&active);glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);glGetIntegerv(GL_SAMPLER_BINDING,&sampler);
        glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(GL_SCISSOR_BOX,scissor);
        glGetIntegerv(GL_DEPTH_FUNC,&depthFunction);glGetIntegerv(GL_CULL_FACE_MODE,&cullMode);glGetIntegerv(GL_FRONT_FACE,&frontFace);
        glGetIntegerv(GL_UNPACK_ALIGNMENT,&unpack);glGetBooleanv(GL_DEPTH_WRITEMASK,&depthMask);glGetBooleanv(GL_COLOR_WRITEMASK,colorMask);
        glGetFloatv(GL_DEPTH_RANGE,depthRange);
        glGetIntegerv(GL_BLEND_SRC_RGB,&srcRGB);glGetIntegerv(GL_BLEND_DST_RGB,&dstRGB);
        glGetIntegerv(GL_BLEND_SRC_ALPHA,&srcAlpha);glGetIntegerv(GL_BLEND_DST_ALPHA,&dstAlpha);
        glGetIntegerv(GL_BLEND_EQUATION_RGB,&equationRGB);glGetIntegerv(GL_BLEND_EQUATION_ALPHA,&equationAlpha);
        depth=glIsEnabled(GL_DEPTH_TEST);blend=glIsEnabled(GL_BLEND);cull=glIsEnabled(GL_CULL_FACE);scissorTest=glIsEnabled(GL_SCISSOR_TEST);
        stencil=glIsEnabled(GL_STENCIL_TEST);discard=glIsEnabled(GL_RASTERIZER_DISCARD);offset=glIsEnabled(GL_POLYGON_OFFSET_FILL);
    }
    bool WorldSurface()const{return worldSurface_;}
    ~State(){Restore();}
private:
    bool worldSurface_=false;
    void Restore()const{
        glUseProgram(program);glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,array);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,element);
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture);glBindSampler(0,sampler);glActiveTexture(active);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);glScissor(scissor[0],scissor[1],scissor[2],scissor[3]);
        glDepthFunc(depthFunction);glDepthMask(depthMask);glDepthRangef(depthRange[0],depthRange[1]);
        glCullFace(cullMode);glFrontFace(frontFace);glColorMask(colorMask[0],colorMask[1],colorMask[2],colorMask[3]);glPixelStorei(GL_UNPACK_ALIGNMENT,unpack);
        glBlendFuncSeparate(srcRGB,dstRGB,srcAlpha,dstAlpha);glBlendEquationSeparate(equationRGB,equationAlpha);
        Enabled(GL_DEPTH_TEST,depth);Enabled(GL_BLEND,blend);Enabled(GL_CULL_FACE,cull);Enabled(GL_SCISSOR_TEST,scissorTest);
        Enabled(GL_STENCIL_TEST,stencil);Enabled(GL_RASTERIZER_DISCARD,discard);Enabled(GL_POLYGON_OFFSET_FILL,offset);
    }
};
}
