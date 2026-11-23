#include "m2/assets/TextureDecoder.h"
#include "m2/assets/SubImage.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Bytes = std::vector<std::uint8_t>;
using Pixel = std::array<std::uint8_t, 4>;
using m2::assets::DecodedTexture;

void Require(bool condition, const std::string& message) {
    if (!condition)
        throw std::runtime_error(message);
}

void Put16(Bytes& bytes, std::size_t offset, std::uint16_t value) {
    bytes.at(offset) = static_cast<std::uint8_t>(value);
    bytes.at(offset + 1) = static_cast<std::uint8_t>(value >> 8);
}

void Put32(Bytes& bytes, std::size_t offset, std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i)
        bytes.at(offset + i) = static_cast<std::uint8_t>(value >> (8u * i));
}

Bytes Dds(std::uint32_t width, std::uint32_t height, std::uint32_t fourcc,
          std::size_t payloadSize) {
    Bytes bytes(128 + payloadSize);
    Put32(bytes, 0, 0x20534444u);
    Put32(bytes, 4, 124);
    Put32(bytes, 8, 0x1007);
    Put32(bytes, 12, height);
    Put32(bytes, 16, width);
    Put32(bytes, 76, 32);
    Put32(bytes, 80, 4);
    Put32(bytes, 84, fourcc);
    Put32(bytes, 108, 0x1000);
    return bytes;
}

DecodedTexture Decode(const Bytes& bytes, std::size_t limit = m2::assets::kDefaultTextureByteLimit) {
    DecodedTexture decoded;
    std::string error;
    Require(m2::assets::DecodeTexture(bytes.data(), bytes.size(), decoded, error, limit), error);
    Require(error.empty(), "Successful decode left an error");
    Require(decoded.rgba.size() == std::size_t(decoded.width) * decoded.height * 4u,
            "Decoded RGBA size does not match dimensions");
    return decoded;
}

void ExpectPixel(const DecodedTexture& image, unsigned x, unsigned y, Pixel pixel) {
    const auto offset = (std::size_t(y) * image.width + x) * 4u;
    for (unsigned channel = 0; channel < 4; ++channel) {
        if (image.rgba.at(offset + channel) != pixel[channel]) {
            throw std::runtime_error("Unexpected pixel at " + std::to_string(x) + "," +
                std::to_string(y) + " channel " + std::to_string(channel) + ": " +
                std::to_string(image.rgba.at(offset + channel)) + " != " + std::to_string(pixel[channel]));
        }
    }
}

void Reject(const Bytes& bytes, std::size_t limit = m2::assets::kDefaultTextureByteLimit) {
    DecodedTexture decoded{1, 1, {1, 2, 3, 4}};
    std::string error;
    Require(!m2::assets::DecodeTexture(bytes.data(), bytes.size(), decoded, error, limit),
            "Malformed image was accepted");
    Require(!error.empty(), "Failed decode did not describe the error");
    Require(decoded.width == 0 && decoded.height == 0 && decoded.rgba.empty(),
            "Failed decode retained image data");
}

void TestDxt1() {
    auto bytes = Dds(4, 4, 0x31545844u, 8);
    Put16(bytes, 128, 0xf800); // red > blue: four-color mode.
    Put16(bytes, 130, 0x001f);
    Put32(bytes, 132, 0xe4e4e4e4u); // Each row selects 0, 1, 2, 3.
    auto image = Decode(bytes);
    Require(image.width == 4 && image.height == 4, "Wrong DXT1 dimensions");
    ExpectPixel(image, 0, 0, {255, 0, 0, 255});
    ExpectPixel(image, 1, 0, {0, 0, 255, 255});
    ExpectPixel(image, 2, 0, {170, 0, 85, 255});
    ExpectPixel(image, 3, 3, {85, 0, 170, 255});

    Put16(bytes, 128, 0x001f); // blue < red: transparent DXT1 mode.
    Put16(bytes, 130, 0xf800);
    image = Decode(bytes);
    ExpectPixel(image, 2, 2, {127, 0, 127, 255});
    ExpectPixel(image, 3, 2, {0, 0, 0, 0});

    auto clipped = Dds(3, 2, 0x31545844u, 8);
    std::copy(bytes.begin() + 128, bytes.end(), clipped.begin() + 128);
    image = Decode(clipped);
    Require(image.rgba.size() == 24, "Partial DXT block was not clipped");
    ExpectPixel(image, 2, 1, {127, 0, 127, 255});

    auto blocks = Dds(5, 5, 0x31545844u, 32);
    const std::array<std::uint16_t, 4> colors{0xf800, 0x07e0, 0x001f, 0xffff};
    for (unsigned i = 0; i < 4; ++i)
        Put16(blocks, 128 + i * 8u, colors[i]);
    image = Decode(blocks);
    ExpectPixel(image, 0, 0, {255, 0, 0, 255});
    ExpectPixel(image, 4, 0, {0, 255, 0, 255});
    ExpectPixel(image, 0, 4, {0, 0, 255, 255});
    ExpectPixel(image, 4, 4, {255, 255, 255, 255});
}

void TestDxt3() {
    auto bytes = Dds(4, 4, 0x33545844u, 16);
    // Alpha of pixel i is i/15, stored low nibble first.
    for (unsigned i = 0; i < 8; ++i)
        bytes[128 + i] = static_cast<std::uint8_t>(2u * i | ((2u * i + 1u) << 4));
    Put16(bytes, 136, 0x001f);
    Put16(bytes, 138, 0xf800); // DXT3 always uses four colors, even c0 < c1.
    Put32(bytes, 140, 0xffffffffu);
    const auto image = Decode(bytes);
    for (unsigned i = 0; i < 16; ++i)
        ExpectPixel(image, i % 4, i / 4, {170, 0, 85, static_cast<std::uint8_t>(i * 17u)});
}

void AlphaSelectors(Bytes& bytes) {
    std::uint64_t bits = 0;
    for (unsigned i = 0; i < 16; ++i)
        bits |= std::uint64_t(i % 8) << (3u * i);
    for (unsigned i = 0; i < 6; ++i)
        bytes[130 + i] = static_cast<std::uint8_t>(bits >> (8u * i));
}

void TestDxt5() {
    auto bytes = Dds(4, 4, 0x35545844u, 16);
    bytes[128] = 255;
    bytes[129] = 0;
    AlphaSelectors(bytes);
    Put16(bytes, 136, 0x07e0);
    Put16(bytes, 138, 0x07e0);
    Put32(bytes, 140, 0xffffffffu); // DXT5 also never uses transparent-color mode.
    auto image = Decode(bytes);
    const std::array<std::uint8_t, 8> alpha7{255, 0, 218, 182, 145, 109, 72, 36};
    for (unsigned i = 0; i < 16; ++i)
        ExpectPixel(image, i % 4, i / 4, {0, 255, 0, alpha7[i % 8]});

    bytes[128] = 10;
    bytes[129] = 110;
    image = Decode(bytes);
    const std::array<std::uint8_t, 8> alpha5{10, 110, 30, 50, 70, 90, 0, 255};
    for (unsigned i = 0; i < 16; ++i)
        ExpectPixel(image, i % 4, i / 4, {0, 255, 0, alpha5[i % 8]});
}

Bytes RgbDds(unsigned bits, std::size_t payloadSize) {
    auto bytes = Dds(2, 2, 0, payloadSize);
    Put32(bytes, 80, 0x40);
    Put32(bytes, 88, bits);
    Put32(bytes, 92, 0xff0000);
    Put32(bytes, 96, 0xff00);
    Put32(bytes, 100, 0xff);
    return bytes;
}

void TestRgb() {
    auto bytes = RgbDds(32, 16);
    Put32(bytes, 80, 0x41);
    Put32(bytes, 104, 0xff000000);
    Put32(bytes, 128, 0x7f123456);
    auto image = Decode(bytes);
    ExpectPixel(image, 0, 0, {0x12, 0x34, 0x56, 0x7f});
    ExpectPixel(image, 1, 1, {0, 0, 0, 0});

    bytes = RgbDds(24, 14);
    Put32(bytes, 8, 0x100f);
    Put32(bytes, 20, 8); // Two BGR pixels plus two padding bytes per row.
    bytes[128] = 1; bytes[129] = 2; bytes[130] = 3;
    bytes[136] = 4; bytes[137] = 5; bytes[138] = 6;
    image = Decode(bytes);
    ExpectPixel(image, 0, 0, {3, 2, 1, 255});
    ExpectPixel(image, 0, 1, {6, 5, 4, 255});

    bytes = RgbDds(16, 8);
    Put32(bytes, 92, 0xf800);
    Put32(bytes, 96, 0x07e0);
    Put32(bytes, 100, 0x001f);
    Put16(bytes, 128, 0xf800);
    Put16(bytes, 130, 0x07e0);
    Put16(bytes, 132, 0x001f);
    Put16(bytes, 134, 0xffff);
    image = Decode(bytes);
    ExpectPixel(image, 0, 0, {255, 0, 0, 255});
    ExpectPixel(image, 1, 0, {0, 255, 0, 255});
    ExpectPixel(image, 0, 1, {0, 0, 255, 255});
    ExpectPixel(image, 1, 1, {255, 255, 255, 255});

    Put32(bytes, 80, 0x41);
    Put32(bytes, 92, 0x0f00);
    Put32(bytes, 96, 0x00f0);
    Put32(bytes, 100, 0x000f);
    Put32(bytes, 104, 0xf000);
    Put16(bytes, 128, 0x8124);
    image = Decode(bytes);
    ExpectPixel(image, 0, 0, {17, 34, 68, 136});
}

void TestTga() {
    Bytes bytes(18 + 12);
    bytes[2] = 2; // Uncompressed true-color, default bottom-left origin.
    Put16(bytes, 12, 2);
    Put16(bytes, 14, 2);
    bytes[16] = 24;
    bytes[18] = 255; // Bottom-left blue.
    bytes[24 + 2] = 255; // Top-left red.
    auto image = Decode(bytes);
    ExpectPixel(image, 0, 0, {255, 0, 0, 255});
    ExpectPixel(image, 0, 1, {0, 0, 255, 255});
    bytes[17] = 0x20; // Top-left origin must not be flipped.
    image = Decode(bytes);
    ExpectPixel(image, 0, 0, {0, 0, 255, 255});
    Reject(bytes, 15);
    Put16(bytes, 12, 16384);
    Put16(bytes, 14, 16384);
    Reject(bytes);
}

void TestInvalid() {
    Reject({});
    Reject({1, 2, 3, 4});
    Reject({'D', 'D', 'S', ' '});
    const auto valid = Dds(4, 4, 0x31545844u, 8);
    for (std::size_t size = 4; size < valid.size(); ++size)
        Reject(Bytes(valid.begin(), valid.begin() + size));
    auto bytes = valid;
    Put32(bytes, 4, 123); Reject(bytes);
    bytes = valid; Put32(bytes, 76, 31); Reject(bytes);
    bytes = valid; Put32(bytes, 8, 0); Reject(bytes);
    bytes = valid; Put32(bytes, 16, 0); Reject(bytes);
    bytes = valid; Put32(bytes, 16, 0xffffffffu); Reject(bytes);
    bytes = valid; Put32(bytes, 12, 8192); Put32(bytes, 16, 8192); Reject(bytes);
    bytes = valid; Put32(bytes, 112, 0x200); Reject(bytes);
    bytes = valid; Put32(bytes, 24, 2); Reject(bytes);
    bytes = valid; Put32(bytes, 84, 0x30315844); Reject(bytes); // DX10.
    Reject(valid, 63);
    bytes = RgbDds(24, 12); Put32(bytes, 96, 0xff0000); Reject(bytes);
    bytes = RgbDds(24, 12); Put32(bytes, 92, 0xf50000); Reject(bytes);
    bytes = RgbDds(24, 12); Put32(bytes, 104, 0xff000000); Reject(bytes);
    bytes = RgbDds(24, 12); Put32(bytes, 80, 0x41); Reject(bytes);
    bytes = RgbDds(24, 12); Put32(bytes, 8, 0x100f); Put32(bytes, 20, 5); Reject(bytes);
    bytes = RgbDds(24, 12); Put32(bytes, 8, 0x100f); Put32(bytes, 20, 0xffffffff); Reject(bytes);
    bytes = RgbDds(24, 11); Reject(bytes);
    bytes = RgbDds(8, 4); Reject(bytes);
    DecodedTexture decoded;
    std::string error;
    Require(!m2::assets::DecodeTexture(nullptr, 128, decoded, error), "Null input was accepted");
}

void TestSubImages() {
    using m2::assets::ParseSubImage;
    using m2::assets::SubImageDescriptor;
    using m2::assets::ValidateSubImageBounds;
    const std::string original = "title subImage\r\nversion 2.0\r\nimage \"Public.dds\"\r\n"
        "left 155\r\ntop 0\r\nright 243\r\nbottom 21\r\n";
    SubImageDescriptor descriptor;
    std::string error;
    Require(ParseSubImage(original.data(), original.size(), descriptor, error), error);
    Require(descriptor.image == "Public.dds" && descriptor.left == 155 && descriptor.top == 0 &&
            descriptor.right == 243 && descriptor.bottom == 21, "Wrong original subimage rectangle");
    Require(ValidateSubImageBounds(descriptor, 512, 512, error), error);
    Require(!ValidateSubImageBounds(descriptor, 242, 512, error), "Out-of-bounds atlas rectangle accepted");

    const std::string valid = "# original descriptor\ntitle subImage\nversion 1.0\nimage \"atlas\\Public.dds\"\n"
        "left 0\ntop 0\nright 32\nbottom 32";
    Require(ParseSubImage(valid.data(), valid.size(), descriptor, error), error);
    Require(descriptor.image == "atlas/Public.dds", "Image separator was not normalized");
    const auto replace = [&](std::string from, std::string to) {
        auto malformed = original;
        malformed.replace(malformed.find(from), from.size(), to);
        descriptor = {"old.dds", 1, 2, 3, 4};
        Require(!ParseSubImage(malformed.data(), malformed.size(), descriptor, error),
                "Malformed subimage was accepted");
        Require(!error.empty() && descriptor.image.empty() && descriptor.right == 0,
                "Failed subimage parse retained data or omitted error");
    };
    replace("Public.dds", "../Public.dds");
    replace("Public.dds", "..\\Public.dds");
    replace("Public.dds", "/Public.dds");
    replace("Public.dds", "C:/Public.dds");
    replace("Public.dds", "folder//Public.dds");
    replace("Public.dds", "folder/./Public.dds");
    replace("Public.dds", "");
    replace("version 2.0", "version 3.0");
    replace("left 155", "left -1");
    replace("left 155", "left 4294967296");
    replace("right 243", "right 155");
    replace("right 243", "right 16385");
    replace("bottom 21", "bottom 21x");
    replace("bottom 21", "bottom 21\nbottom 22");
    replace("bottom 21", "other 21");
    replace("title subImage", "title other");
    replace("bottom 21", "");
    auto malformed = original;
    malformed.push_back('\0');
    Require(!ParseSubImage(malformed.data(), malformed.size(), descriptor, error), "NUL descriptor accepted");
    Require(!ParseSubImage(nullptr, 1, descriptor, error), "Null descriptor accepted");
}

void TestOriginal(const char* path) {
    std::ifstream stream(path, std::ios::binary);
    Require(bool(stream), std::string("Cannot read fixture: ") + path);
    const Bytes bytes{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    const auto image = Decode(bytes);
    std::uint64_t hash = 14695981039346656037ull;
    for (auto value : image.rgba) {
        hash ^= value;
        hash *= 1099511628211ull;
    }
    std::cout << path << ": " << image.width << 'x' << image.height
              << " RGBA8 fnv1a64=" << std::hex << hash << std::dec << '\n';
}
} // namespace

int main(int argc, char** argv) {
    try {
        TestDxt1();
        TestDxt3();
        TestDxt5();
        TestRgb();
        TestTga();
        TestInvalid();
        TestSubImages();
        for (int i = 1; i < argc; ++i)
            TestOriginal(argv[i]);
        std::cout << "Texture decoder contracts passed\n";
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "Texture decoder test failed: " << exception.what() << '\n';
        return 1;
    }
}
