#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace m2::assets {

struct SubImageDescriptor {
    // Relative to the descriptor or the game's established atlas lookup root.
    // Normalized to forward slashes; absolute paths and traversal are rejected.
    std::string image;
    std::uint32_t left = 0;
    std::uint32_t top = 0;
    std::uint32_t right = 0;
    std::uint32_t bottom = 0;
};

// Parses original version 1.0/2.0 text .sub files. Rectangle coordinates use an
// exclusive right/bottom edge, must form a nonempty rectangle and be <= 16384.
// Rejects duplicate/missing fields, embedded NULs and unsafe image paths.
bool ParseSubImage(const void* data, std::size_t size, SubImageDescriptor& output,
                   std::string& error);

// Call after decoding the referenced atlas, before generating UV coordinates.
bool ValidateSubImageBounds(const SubImageDescriptor& descriptor,
                            std::uint32_t textureWidth, std::uint32_t textureHeight,
                            std::string& error);

} // namespace m2::assets
