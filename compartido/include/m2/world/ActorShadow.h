#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
namespace m2::world {
// Original per-cell shadowmap.raw contract used by PC actor tinting:
// 256 x 256 little-endian RGB555 words over one 25600-unit terrain cell.
constexpr unsigned ActorShadowMapSize=256;
constexpr float ActorShadowCellSize=25600.f;
constexpr std::size_t ActorShadowMapBytes=std::size_t(ActorShadowMapSize)*ActorShadowMapSize*2;
bool DecodeActorShadowMap(const void*,std::size_t,std::string&);
// CTerrainImpl::GetShadowMapColor, including the original (g,g,r) decode.
// Returns 0xFFFFFFFF for an absent/invalid map or coordinates outside the cell.
std::uint32_t ActorShadowColor(const void*,std::size_t,float cellX,float cellY);
// D3DXCOLOR(DWORD) RGB order: high byte red, middle green, low byte blue.
std::array<float,3> ActorShadowTint(const void*,std::size_t,float cellX,float cellY);
// Map-local position to cell index and cell-local coordinates.
bool ActorShadowCell(float mapX,float mapY,unsigned& cellX,unsigned& cellY,float& localX,float& localY);
}
