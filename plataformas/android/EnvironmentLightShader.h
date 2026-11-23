#pragma once
#include <m2/world/TerrainShadow.h>
#include <GLES3/gl3.h>

// GLSL counterpart of m2::world::TerrainShadowLighting. Both original light
// roles share these uniforms and this exact directional/material calculation.
namespace m2lightgl {
constexpr const char* Vertex=R"(
uniform bool directionalEnabled;
uniform vec3 lightDirection,lightAmbient,lightDiffuse,materialDiffuse,materialAmbient,materialEmissive;
vec3 OriginalDirectionalLight(vec3 normal){
    return clamp(materialEmissive+(directionalEnabled?materialAmbient*lightAmbient+materialDiffuse*lightDiffuse*max(dot(normal,-normalize(lightDirection)),0.0):vec3(0.0)),0.0,1.0);
}
)";
struct Uniforms {
    GLint enabled=-1,direction=-1,ambient=-1,diffuse=-1,materialDiffuse=-1,materialAmbient=-1,emissive=-1;
    void Find(GLuint program){
        enabled=glGetUniformLocation(program,"directionalEnabled");direction=glGetUniformLocation(program,"lightDirection");
        ambient=glGetUniformLocation(program,"lightAmbient");diffuse=glGetUniformLocation(program,"lightDiffuse");
        materialDiffuse=glGetUniformLocation(program,"materialDiffuse");materialAmbient=glGetUniformLocation(program,"materialAmbient");emissive=glGetUniformLocation(program,"materialEmissive");
    }
    void Bind(const m2::world::TerrainShadowLight& light)const{
        glUniform1i(enabled,light.enabled);glUniform3fv(direction,1,light.direction.data());glUniform3fv(ambient,1,light.ambient.data());
        glUniform3fv(diffuse,1,light.diffuse.data());glUniform3fv(materialDiffuse,1,light.materialDiffuse.data());
        glUniform3fv(materialAmbient,1,light.materialAmbient.data());glUniform3fv(emissive,1,light.emissive.data());
    }
};
}
