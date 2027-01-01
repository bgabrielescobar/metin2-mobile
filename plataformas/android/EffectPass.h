#pragma once
#include "EffectGlState.h"
#include <optional>
#include <array>

namespace m2fxgl {
// Only span consecutive EffectView draws on one context. Each draw calls
// Prepare, so the caller's bindings need restoring only after the last layer.
class EffectPass {
    inline static thread_local EffectPass* current=nullptr;
    EffectPass* previous=current;
    const State* entry;
    std::optional<State> saved;
    unsigned submissions=0,uploads=0;
public:
    // Valid only within a consecutive series of EffectView draws. No GL
    // resources or cached state survive the caller's pass.
    struct Bindings {
        GLuint program=0,texture=0;
        GLint width=0,height=0;
        GLenum source=0,destination=0;
        std::array<float,16> camera{};
        bool depth=true,opaque=false;
    };
private:
    Bindings bindings;
public:
    static Bindings* ActiveBindings(){return current?&current->bindings:nullptr;}
    static void RecordUpload(){if(current)++current->uploads;}
    unsigned UploadCount()const{return uploads;}
    explicit EffectPass(const State* world=nullptr):entry(world){current=this;}
    ~EffectPass(){
        current=previous;
        if(current)current->bindings={}; // Nested passes may have changed uniforms.
    }
    EffectPass(const EffectPass&)=delete;
    EffectPass& operator=(const EffectPass&)=delete;

    static void RecordDraw(){if(current)++current->submissions;}
    unsigned DrawCount()const{return submissions;}

    // Defer the snapshot until the first nonempty draw. A standalone draw
    // still saves and restores its caller's GL state within its own scope.
    class DrawGuard {
        std::optional<State> single;
    public:
        DrawGuard(){
            if(!current)single.emplace();
            else if(!current->saved)current->saved.emplace(current->entry);
        }
    };
};
}
