#pragma once
#include "EffectGlState.h"
#include <EGL/egl.h>
#include <array>
#include <cmath>
#include <string>

// PC areadata: signed map-local coordinates, including each placement's height bias.
// The two gate effects have a red particle emitter about 300 units above the base.
class PortalGlow {
    struct Gate { const char* map; float x,y,z; };
    inline static constexpr Gate gates[]={
        {"Metin2_map_CapeDragonHead",73286.164f,-9196.754f,17010.33f},
        {"Metin2_map_CapeDragonHead",143026.906f,-12588.729f,17338.17f},
        {"metin2_map_dawnmistwood",49568.895f,-15793.934f,17321.025f},
        {"metin2_map_dawnmistwood",167689.109f,-35934.488f,17031.664f},
        {"metin2_map_BayBlackSand",37774.496f,-147114.391f,16132.76f},
        {"metin2_map_BayBlackSand",64503.918f,-6354.264f,17512.494f},
        {"metin2_map_Mt_Thunder",7320.258f,-145598.984f,14367.285f},
        {"metin2_map_Mt_Thunder",64565.918f,-144935.25f,14704.475f}
    };
    GLuint program=0,vao=0,buffer=0;
    GLint matrix=-1,location=-1,phase=-1;
    bool failed=false;
    static GLuint compile(GLenum type,const char* src){
        GLuint shader=glCreateShader(type);
        if(!shader)return 0;
        glShaderSource(shader,1,&src,nullptr);glCompileShader(shader);
        GLint ok=0;glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
        if(!ok){glDeleteShader(shader);return 0;}
        return shader;
    }
    bool init(){
        GLuint vs=compile(GL_VERTEX_SHADER,R"(#version 300 es
layout(location=0) in vec2 corner;
uniform mat4 camera;
uniform vec3 center;
out mediump vec2 uv;
void main(){

    vec3 right=normalize(vec3(camera[0].x,camera[1].x,camera[2].x));
    vec3 up=normalize(vec3(camera[0].y,camera[1].y,camera[2].y));
    gl_Position=camera*vec4(center+right*corner.x*360.0+up*corner.y*340.0,1.0);
    uv=corner;
})");
        GLuint fs=compile(GL_FRAGMENT_SHADER,R"(#version 300 es
precision highp float;
in mediump vec2 uv;
uniform float t;
out vec4 frag;
void main(){
    float radius=length(uv);
    float pulse=sin(t*2.0);
    float edge=1.0-smoothstep(0.65,1.0,radius);
    float wave=sin(uv.x*8.0+t+sin(t-uv.y*6.0));
    float haze=exp(-4.8*radius*radius)*(0.39+0.035*wave+0.04*pulse);
    float core=1.0-smoothstep(0.12,0.32+0.02*pulse,radius);
    float band=1.0-smoothstep(0.0,0.09,abs(radius-0.43-0.025*wave));
    vec2 p=vec2(uv.x,uv.y+0.12);
    float spark=pow(max(0.0,cos(34.0*p.x+sin(t+p.y*3.0))),18.0)
              *pow(max(0.0,cos(9.0*p.y-3.0*t+13.0*p.x)),16.0);
    vec3 light=vec3(1.0,0.048,0.012)*(haze+0.10*core+0.04*band)
              +vec3(0.64,0.26,0.08)*spark;
    // Attenuate the background inside the emitter, leaving additive sparks outside.
    frag=vec4(light*edge,0.68*core+0.22*haze);
})");
        if(vs&&fs){
            program=glCreateProgram();
            glAttachShader(program,vs);glAttachShader(program,fs);glLinkProgram(program);
            GLint linked=0;glGetProgramiv(program,GL_LINK_STATUS,&linked);
            if(!linked){glDeleteProgram(program);program=0;}
        }
        if(vs)glDeleteShader(vs);
        if(fs)glDeleteShader(fs);
        if(!program){failed=true;return false;}
        // Supply real vertices for GLES translators that skip empty VAOs.
        constexpr GLfloat quad[]={-1,-1,1,-1,-1,1,1,1};
        glGenVertexArrays(1,&vao);
        glGenBuffers(1,&buffer);
        if(!vao||!buffer){Destroy();failed=true;return false;}
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,buffer);
        glBufferData(GL_ARRAY_BUFFER,sizeof(quad),quad,GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,0,nullptr);
        matrix=glGetUniformLocation(program,"camera");
        location=glGetUniformLocation(program,"center");
        phase=glGetUniformLocation(program,"t");
        return true;
    }
public:
    unsigned draws=0;
    bool Failed() const{return failed;}
    void Destroy(){
        if(eglGetCurrentContext()!=EGL_NO_CONTEXT){
            if(program)glDeleteProgram(program);
            if(vao)glDeleteVertexArrays(1,&vao);
            if(buffer)glDeleteBuffers(1,&buffer);
        }
        vao=buffer=0;
        program=0;failed=false;draws=0;
    }
    void Draw(const std::string& map,const std::array<float,16>& camera,
              float x,float y,double seconds,int width,int height,const m2fxgl::State* entry){
        if(failed)return;
        for(const auto& gate:gates){
            if(map!=gate.map)continue;
            float dx=gate.x-x,dy=gate.y+y;
            if(dx*dx+dy*dy>9000.f*9000.f)continue;
            const float z=gate.z+300.f;
            float w=camera[3]*gate.x+camera[7]*gate.y+camera[11]*z+camera[15];
            if(w<100.f)continue;
            m2fxgl::State state(entry);
            if(!program&&!init())return;
            glViewport(0,0,width,height);
            glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_CULL_FACE);
            glDisable(GL_RASTERIZER_DISCARD);glDisable(GL_POLYGON_OFFSET_FILL);
            glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_FALSE);glDepthRangef(0,1);
            glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
            glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
            glUseProgram(program);glBindVertexArray(vao);
            glUniformMatrix4fv(matrix,1,GL_FALSE,camera.data());
            glUniform3f(location,gate.x,gate.y,z);
            glUniform1f(phase,float(std::fmod(seconds,6.283185307179586)));
            glDrawArrays(GL_TRIANGLE_STRIP,0,4);++draws;
        }
    }
};

