#include "m2/assets/TextureDecoder.h"

#include <array>
#include <climits>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <stdexcept>
#include <utility>

// Keep this implementation private: the desktop client already embeds stb.
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 16384
#include <stb_image.h>

namespace m2::assets {
namespace {

using Byte = std::uint8_t;
using Pixel = std::array<Byte, 4>;
constexpr std::uint32_t kMaxDimension = 16384;

std::uint16_t Read16(const Byte* p) {
    return static_cast<std::uint16_t>(p[0] | (std::uint16_t(p[1]) << 8));
}

std::uint32_t Read32(const Byte* p) {
    return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8) |
           (std::uint32_t(p[2]) << 16) | (std::uint32_t(p[3]) << 24);
}

bool Fail(std::string& error, const char* reason) {
    error = reason;
    return false;
}
bool Cancelled(const std::atomic_bool* cancelled, std::string& error) {
    if (!cancelled || !cancelled->load(std::memory_order_relaxed)) return false;
    error = "Texture decode cancelled";
    return true;
}

bool ImageSize(std::uint32_t width, std::uint32_t height, std::size_t limit,
               std::size_t& bytes, std::string& error) {
    if (!width || !height || width > kMaxDimension || height > kMaxDimension)
        return Fail(error, "Invalid or unsupported texture dimensions");
    if (width > std::numeric_limits<std::size_t>::max() / 4u / height)
        return Fail(error, "Texture dimensions overflow the decoded size");
    bytes = std::size_t(width) * height * 4u;
    if (bytes > limit)
        return Fail(error, "Texture exceeds the decoded byte limit");
    return true;
}

Pixel Color565(std::uint16_t color) {
    const auto r = static_cast<Byte>((color >> 11) & 31);
    const auto g = static_cast<Byte>((color >> 5) & 63);
    const auto b = static_cast<Byte>(color & 31);
    return {static_cast<Byte>((r << 3) | (r >> 2)),
            static_cast<Byte>((g << 2) | (g >> 4)),
            static_cast<Byte>((b << 3) | (b >> 2)), 255};
}

void DecodeColorBlock(const Byte* block, bool allowTransparent,
                      std::array<Pixel, 16>& pixels) {
    const auto c0 = Read16(block);
    const auto c1 = Read16(block + 2);
    std::array<Pixel, 4> colors{Color565(c0), Color565(c1), Pixel{}, Pixel{}};
    if (!allowTransparent || c0 > c1) {
        for (unsigned channel = 0; channel < 3; ++channel) {
            colors[2][channel] = static_cast<Byte>((2u * colors[0][channel] + colors[1][channel]) / 3u);
            colors[3][channel] = static_cast<Byte>((colors[0][channel] + 2u * colors[1][channel]) / 3u);
        }
        colors[2][3] = colors[3][3] = 255;
    } else {
        for (unsigned channel = 0; channel < 3; ++channel)
            colors[2][channel] = static_cast<Byte>((unsigned(colors[0][channel]) + colors[1][channel]) / 2u);
        colors[2][3] = 255;
        colors[3] = {0, 0, 0, 0};
    }
    const auto selectors = Read32(block + 4);
    for (unsigned i = 0; i < pixels.size(); ++i)
        pixels[i] = colors[(selectors >> (2u * i)) & 3u];
}

void DecodeAlpha5(const Byte* block, std::array<Pixel, 16>& pixels) {
    std::array<Byte, 8> alpha{block[0], block[1], 0, 0, 0, 0, 0, 0};
    if (alpha[0] > alpha[1]) {
        for (unsigned i = 2; i < 8; ++i)
            alpha[i] = static_cast<Byte>(((8u - i) * alpha[0] + (i - 1u) * alpha[1]) / 7u);
    } else {
        for (unsigned i = 2; i < 6; ++i)
            alpha[i] = static_cast<Byte>(((6u - i) * alpha[0] + (i - 1u) * alpha[1]) / 5u);
        alpha[6] = 0;
        alpha[7] = 255;
    }
    std::uint64_t selectors = 0;
    for (unsigned i = 0; i < 6; ++i)
        selectors |= std::uint64_t(block[2 + i]) << (8u * i);
    for (unsigned i = 0; i < pixels.size(); ++i)
        pixels[i][3] = alpha[(selectors >> (3u * i)) & 7u];
}

bool DecodeBlocks(const Byte* data, std::size_t size, std::uint32_t fourcc,
                  DecodedTexture& output, std::string& error, const std::atomic_bool* cancelled) {
    const bool dxt1 = fourcc == 0x31545844u;
    const auto blockBytes = std::size_t(dxt1 ? 8 : 16);
    const auto columns = (std::size_t(output.width) + 3u) / 4u;
    const auto rows = (std::size_t(output.height) + 3u) / 4u;
    if (columns > size / blockBytes / rows)
        return Fail(error, "Truncated DDS compressed mip");

    std::array<Pixel, 16> pixels{};
    for (std::size_t by = 0; by < rows; ++by) {
        if (Cancelled(cancelled, error)) return false;
        for (std::size_t bx = 0; bx < columns; ++bx) {
            const auto* block = data + (by * columns + bx) * blockBytes;
            DecodeColorBlock(block + (dxt1 ? 0 : 8), dxt1, pixels);
            if (fourcc == 0x33545844u) {
                for (unsigned i = 0; i < pixels.size(); ++i)
                    pixels[i][3] = static_cast<Byte>(((block[i / 2] >> ((i % 2) * 4u)) & 15u) * 17u);
            } else if (fourcc == 0x35545844u) {
                DecodeAlpha5(block, pixels);
            }
            for (unsigned y = 0; y < 4 && by * 4u + y < output.height; ++y) {
                for (unsigned x = 0; x < 4 && bx * 4u + x < output.width; ++x) {
                    const auto offset = ((by * 4u + y) * output.width + bx * 4u + x) * 4u;
                    std::memcpy(output.rgba.data() + offset, pixels[y * 4u + x].data(), 4);
                }
            }
        }
    }
    return true;
}

struct ChannelMask {
    std::uint32_t mask = 0;
    unsigned shift = 0;
    std::uint32_t maximum = 0;
};

bool ParseMask(std::uint32_t mask, std::uint32_t validBits, ChannelMask& output) {
    if (!mask || (mask & ~validBits))
        return false;
    output.mask = mask;
    while (!(mask & 1u)) {
        mask >>= 1;
        ++output.shift;
    }
    output.maximum = mask;
    return (mask & (mask + 1u)) == 0;
}

Byte ReadChannel(std::uint32_t pixel, const ChannelMask& channel) {
    const auto value = (pixel & channel.mask) >> channel.shift;
    return static_cast<Byte>((std::uint64_t(value) * 255u + channel.maximum / 2u) / channel.maximum);
}

bool DecodeRgb(const Byte* header, const Byte* data, std::size_t size,
               DecodedTexture& output, std::string& error, const std::atomic_bool* cancelled) {
    const auto bits = Read32(header + 88);
    if (bits != 16 && bits != 24 && bits != 32)
        return Fail(error, "Unsupported DDS RGB bit count");
    const auto validBits = bits == 32 ? 0xffffffffu : (1u << bits) - 1u;
    std::array<ChannelMask, 4> channels{};
    std::uint32_t used = 0;
    for (unsigned i = 0; i < channels.size(); ++i) {
        const auto mask = Read32(header + 92 + 4u * i);
        if (i == 3 && !mask) {
            if (Read32(header + 80) & 1u)
                return Fail(error, "DDS alpha flag has no alpha mask");
            continue;
        }
        if ((mask & used) || !ParseMask(mask, validBits, channels[i]))
            return Fail(error, "Invalid or overlapping DDS RGB masks");
        used |= mask;
    }
    const auto bytesPerPixel = bits / 8u;
    const auto minimumPitch = std::size_t(output.width) * bytesPerPixel;
    const auto pitch = (Read32(header + 8) & 8u) ? std::size_t(Read32(header + 20)) : minimumPitch;
    if (pitch < minimumPitch)
        return Fail(error, "Invalid DDS row pitch");
    // Only require bytes actually read; the last row need not have padding.
    if (minimumPitch > size || (output.height - 1u) > (size - minimumPitch) / pitch)
        return Fail(error, "Truncated DDS RGB mip");
    for (std::size_t y = 0; y < output.height; ++y) {
        if (Cancelled(cancelled, error)) return false;
        for (std::size_t x = 0; x < output.width; ++x) {
            const auto* source = data + y * pitch + x * bytesPerPixel;
            std::uint32_t value = 0;
            for (unsigned i = 0; i < bytesPerPixel; ++i)
                value |= std::uint32_t(source[i]) << (i * 8u);
            auto* dest = output.rgba.data() + (y * output.width + x) * 4u;
            for (unsigned channel = 0; channel < 3; ++channel)
                dest[channel] = ReadChannel(value, channels[channel]);
            dest[3] = channels[3].mask ? ReadChannel(value, channels[3]) : 255;
        }
    }
    return true;
}

bool DecodeDds(const Byte* data, std::size_t size, DecodedTexture& output,
               std::size_t limit, std::string& error, const std::atomic_bool* cancelled) {
    if (size < 128 || Read32(data + 4) != 124 || Read32(data + 76) != 32)
        return Fail(error, "Invalid or truncated DDS header");
    if ((Read32(data + 8) & 0x1007u) != 0x1007u)
        return Fail(error, "Missing required DDS header fields");
    if ((Read32(data + 112) & (0xfe00u | 0x200000u)) || Read32(data + 24) > 1)
        return Fail(error, "DDS cube maps and volumes are unsupported");
    output.width = Read32(data + 16);
    output.height = Read32(data + 12);
    std::size_t decodedBytes = 0;
    if (!ImageSize(output.width, output.height, limit, decodedBytes, error))
        return false;
    const auto flags = Read32(data + 80);
    const auto fourcc = Read32(data + 84);
    if (flags & 4u) {
        if (fourcc != 0x31545844u && fourcc != 0x33545844u && fourcc != 0x35545844u)
            return Fail(error, "Unsupported DDS FourCC (expected DXT1, DXT3 or DXT5)");
        const auto blockBytes = fourcc == 0x31545844u ? 8u : 16u;
        const auto columns = (std::size_t(output.width) + 3u) / 4u;
        const auto rows = (std::size_t(output.height) + 3u) / 4u;
        if (columns > (size - 128) / blockBytes / rows)
            return Fail(error, "Truncated DDS compressed mip");
        output.rgba.resize(decodedBytes);
        return DecodeBlocks(data + 128, size - 128, fourcc, output, error, cancelled);
    }
    if (!(flags & 0x40u))
        return Fail(error, "Unsupported DDS pixel format");
    output.rgba.resize(decodedBytes);
    return DecodeRgb(data, data + 128, size - 128, output, error, cancelled);
}

bool DecodeStb(const Byte* data, std::size_t size, DecodedTexture& output,
               std::size_t limit, std::string& error, const std::atomic_bool* cancelled) {
    if (size > INT_MAX)
        return Fail(error, "Image input is too large for stb_image");
    int width = 0, height = 0, channels = 0;
    if (!stbi_info_from_memory(data, static_cast<int>(size), &width, &height, &channels))
        return Fail(error, "Unrecognized or corrupt image header");
    std::size_t decodedBytes = 0;
    if (width <= 0 || height <= 0 ||
        !ImageSize(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height),
                   limit, decodedBytes, error))
        return error.empty() ? Fail(error, "Invalid image dimensions") : false;
    // HDR/16-bit resources are normalized to the same 8-bit RGBA contract.
    if (Cancelled(cancelled, error)) return false;
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load_from_memory(data, static_cast<int>(size), &width, &height, &channels, 4), stbi_image_free);
    if (Cancelled(cancelled, error)) return false;
    if (!pixels)
        return Fail(error, "Corrupt or unsupported image payload");
    // Recheck the dimensions returned by the decoder before copying its memory.
    if (width <= 0 || height <= 0 ||
        !ImageSize(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height),
                   limit, decodedBytes, error))
        return false;
    output.rgba.assign(pixels.get(), pixels.get() + decodedBytes);
    output.width = static_cast<std::uint32_t>(width);
    output.height = static_cast<std::uint32_t>(height);
    return true;
}

} // namespace

bool DecodeTexture(const void* data, std::size_t size, DecodedTexture& output,
                   std::string& error, std::size_t maxDecodedBytes, const std::atomic_bool* cancelled) {
    output = {};
    error.clear();
    if (Cancelled(cancelled, error)) return false;
    if (!data || !size)
        return Fail(error, "Texture input is empty");
    try {
        DecodedTexture decoded;
        const auto* bytes = static_cast<const Byte*>(data);
        const bool dds = size >= 4 && Read32(bytes) == 0x20534444u;
        const bool success = dds ? DecodeDds(bytes, size, decoded, maxDecodedBytes, error, cancelled)
                                 : DecodeStb(bytes, size, decoded, maxDecodedBytes, error, cancelled);
        if (!success || Cancelled(cancelled, error))
            return false;
        output = std::move(decoded);
        return true;
    } catch (const std::bad_alloc&) {
        return Fail(error, "Unable to allocate decoded texture");
    } catch (const std::length_error&) {
        return Fail(error, "Decoded texture allocation is too large");
    }
}

} // namespace m2::assets
