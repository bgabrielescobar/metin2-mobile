#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace m2::assets {

inline constexpr std::size_t kDefaultTextureByteLimit = 64u * 1024u * 1024u;

struct DecodedTexture {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    // Top-left origin, tightly packed rows, four bytes per pixel: R, G, B, A.
    std::vector<std::uint8_t> rgba;
};

// Decodes the first 2D mip of legacy DDS (DXT1/3/5 or RGB masks), PNG, JPEG,
// TGA, BMP and the other formats supported by the vendored stb_image. There is
// no graphics API dependency. Cube maps, volumes and DDS DX10 are unsupported.
// Output is empty on failure; the error describes the rejected input.
bool DecodeTexture(const void* data, std::size_t size, DecodedTexture& output,
                   std::string& error,
                   std::size_t maxDecodedBytes = kDefaultTextureByteLimit,
                   const std::atomic_bool* cancelled = nullptr);

} // namespace m2::assets
