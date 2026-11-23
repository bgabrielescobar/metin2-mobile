#pragma once
#include <m2/world/MapTerrain.h>
#include <array>
#include <string>
#include <vector>
namespace m2::world {
struct TerrainPoint {float x=0,y=0;}; // Positive local X/Y, before render Y inversion.
// Navigation remains inside the loaded 25600-unit cell (upper edge excluded).
// Height uses the original top-left -> bottom-right terrain triangle diagonal.
// Failed height/pick/project calls leave their output arguments unchanged.
bool TerrainHeight(const TerrainData&,float x,float y,float& height);
bool TerrainWalkable(const TerrainData&,float x,float y);
// A* on the original 100-unit attribute grid, respecting ATTR_BLOCK and
// forbidding diagonal corner cuts. An initially blocked spawn may leave its
// cell for free neighbors; the goal must always be free. Waypoints exclude
// start, preserve the exact goal and are limited to 2048. Failure clears out.
bool TerrainPath(const TerrainData&,TerrainPoint start,TerrainPoint goal,std::vector<TerrainPoint>& out,std::string& error);
// Column-major OpenGL world-to-clip matrix; normalized screen top-left=(0,0).
// Picking checks only the near/far clip segment and returns positive local Y.
bool PickTerrain(const TerrainData&,const std::array<float,16>& worldToClip,float screenX,float screenY,TerrainPoint& out);
// The input here is already in render axes (+X,-Y,+height), as are vertices.
// Returns false outside the OpenGL view frustum, including near/far depth.
bool ProjectTerrain(const std::array<float,16>& worldToClip,float x,float y,float z,float& screenX,float& screenY);
}
