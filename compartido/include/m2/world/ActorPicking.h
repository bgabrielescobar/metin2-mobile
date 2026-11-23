#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace m2::world {
// A proxy for a rendered actor. Bounds come from the original model, in its
// local axes; position uses the same render axes (+X,-Y,+Z) as TerrainView.
// Heading is the Z rotation in degrees used by CharacterView.
struct ActorPickCandidate {
    std::uint32_t id=0;
    std::array<float,3> position{},minimum{},maximum{};
    float heading=0;
    bool enabled=true;
};
struct ActorScreenBounds {
    // Normalized top-left screen coordinates, clipped to the visible surface.
    float left=0,top=0,right=0,bottom=0;
    // Nearest original bound corner in OpenGL normalized depth [-1,1].
    float depth=0;
};
// Column-major OpenGL world-to-clip matrix, matching TerrainView. Rejects an
// invalid/disabled proxy, boxes outside the frustum, and boxes crossing the
// near/camera plane (avoids giant touch proxies when a body crosses the lens).
// A rejected projection leaves output unchanged.
bool ProjectActorBounds(const std::array<float,16>& worldToClip,
                        const ActorPickCandidate&,ActorScreenBounds& output);
// Render culling is conservative, including bodies crossing the near plane.
// It deliberately differs from the stricter touch-proxy projection above.
bool ActorIntersectsFrustum(const std::array<float,16>& worldToClip,const ActorPickCandidate&);
// Inputs are normalized screen coordinates and actual surface pixel size.
// The caller passes only actors drawn this frame, and consumes UI hits first.
// A small pixel padding helps touch without inventing a different model size.
// Overlapping proxies prefer nearest depth, then center distance and finally
// ID; this is a bounding-box proxy, not a triangle/terrain occlusion test.
// Returns zero on no hit or invalid input, including padding outside [0,128].
std::uint32_t PickActor(const std::array<float,16>& worldToClip,
                        const std::vector<ActorPickCandidate>& candidates,
                        float screenX,float screenY,unsigned viewportWidth,
                        unsigned viewportHeight,float paddingPixels=12.f);
}
