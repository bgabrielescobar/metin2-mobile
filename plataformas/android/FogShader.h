#pragma once
#include <m2/world/FogEnvironment.h>
#include <GLES3/gl3.h>
namespace m2foggl {
// Both renderers use the same vertex fog law and perspective interpolation.
inline constexpr const char* Vertex=R"(
uniform vec4 fogParameters;
out highp float fogVisibility;
float FogVisibility(float distance){
    if(fogParameters.x<0.5)return 1.0;
    distance=max(distance,0.0);
    if(fogParameters.x<1.5)return exp(-fogParameters.y*distance);
    return clamp((fogParameters.w-distance)/(fogParameters.w-fogParameters.z),0.0,1.0);
}
)";
inline constexpr const char* Fragment=R"(
uniform vec3 fogColor;
in highp float fogVisibility;
vec3 ApplyFog(vec3 surface){return mix(fogColor,surface,clamp(fogVisibility,0.0,1.0));}
)";
struct Uniforms {
    GLint parameters=-1,color=-1;
    void Find(GLuint p){parameters=glGetUniformLocation(p,"fogParameters");color=glGetUniformLocation(p,"fogColor");}
    void Bind(const m2::world::FogEnvironment& f)const{
        glUniform4f(parameters,float(f.mode),f.density,f.nearDistance,f.farDistance);glUniform3fv(color,1,f.color.data());
    }
};
}
