#include <m2/assets/PackReader.h>
#include <m2/assets/TextureDecoder.h>

#include <sodium.h>

#include <algorithm>
#include <fstream>
#include <iostream>
#include <limits>
#include <string_view>

namespace {
std::string Quote(std::string_view value) {
    constexpr char hex[] = "0123456789abcdef";
    std::string output = "\"";
    for (const unsigned char character : value) {
        if (character == '\\' || character == '"') {
            output += '\\';
            output += static_cast<char>(character);
        } else if (character < 0x20) {
            output += "\\u00";
            output += hex[character >> 4];
            output += hex[character & 15];
        } else {
            output += static_cast<char>(character);
        }
    }
    return output + '"';
}

std::string Sha256(const std::uint8_t* bytes, std::size_t size) {
    unsigned char hash[crypto_hash_sha256_BYTES];
    crypto_hash_sha256(hash, bytes, size);
    char hex[crypto_hash_sha256_BYTES * 2 + 1];
    sodium_bin2hex(hex, sizeof(hex), hash, sizeof(hash));
    return hex;
}

int Audit(const std::filesystem::path& directory) {
    std::vector<std::filesystem::path> paths;
    std::error_code code;
    std::filesystem::directory_iterator iterator(directory, code);
    if (code) {
        std::cerr << "{\"ok\":false,\"error\":" << Quote(code.message()) << "}\n";
        return 1;
    }
    for (const auto& entry : iterator) {
        if (entry.is_regular_file() &&
            m2::assets::PackReader::NormalizeName(entry.path().extension().string()) == ".pck")
            paths.push_back(entry.path());
    }
    std::sort(paths.begin(), paths.end());
    if (paths.empty()) {
        std::cerr << "{\"ok\":false,\"error\":\"No PCK archives in audit directory\"}\n";
        return 1;
    }
    std::uint64_t resources = 0, decodedBytes = 0;
    std::size_t packs = 0;
    m2::assets::PackReader reader;
    m2::assets::PackReader::Bytes output, scratch;
    std::string error;
    for (const auto& path : paths) {
        if (!reader.OpenFile(path, &error)) {
            std::cerr << "{\"ok\":false,\"pack\":" << Quote(path.filename().string())
                      << ",\"error\":" << Quote(error) << "}\n";
            return 1;
        }
        for (const auto& entry : reader.Index()) {
            if (!reader.ReadEntry(entry, output, &error, &scratch)) {
                std::cerr << "{\"ok\":false,\"pack\":" << Quote(path.filename().string())
                          << ",\"entry\":" << Quote(entry.file_name)
                          << ",\"error\":" << Quote(error) << "}\n";
                return 1;
            }
            if (decodedBytes > std::numeric_limits<std::uint64_t>::max() - output.size()) {
                std::cerr << "{\"ok\":false,\"error\":\"Audit byte count overflow\"}\n";
                return 1;
            }
            decodedBytes += output.size();
            ++resources;
        }
        ++packs;
    }
    std::cout << "{\"ok\":true,\"packs\":" << packs << ",\"resources\":" << resources
              << ",\"decoded_bytes\":" << decodedBytes << "}\n";
    return 0;
}
} // namespace

// Read the installed PCK directly: no loose asset fallback or transformed input.
int main(int argc, char** argv) {
    if (argc == 3 && std::string_view(argv[1]) == "--audit") {
        try {
            return Audit(argv[2]);
        } catch (const std::exception& exception) {
            std::cerr << "{\"ok\":false,\"error\":" << Quote(exception.what()) << "}\n";
            return 1;
        }
    }
    if (argc < 3 || argc > 4) {
        std::cerr << "Usage: m2_asset_probe <pack.pck> <virtual-entry> [raw-rgba-output]\n"
                     "       m2_asset_probe --audit <pack-directory>\n";
        return 2;
    }
    m2::assets::PackReader reader;
    m2::assets::PackReader::Bytes bytes;
    std::string error;
    if (!reader.OpenFile(argv[1], &error) || !reader.Read(argv[2], bytes, &error)) {
        std::cerr << "{\"ok\":false,\"error\":" << Quote(error) << "}\n";
        return 1;
    }
    m2::assets::DecodedTexture texture;
    const bool image = m2::assets::DecodeTexture(bytes.data(), bytes.size(), texture, error);
    if (argc == 4) {
        if (!image) {
            std::cerr << "Cannot export RGBA: " << error << '\n';
            return 1;
        }
        std::ofstream output(argv[3], std::ios::binary);
        if (!output || !output.write(reinterpret_cast<const char*>(texture.rgba.data()),
                                     static_cast<std::streamsize>(texture.rgba.size()))) {
            std::cerr << "Cannot write raw RGBA output\n";
            return 1;
        }
    }
    std::cout << "{\"ok\":true,\"entry\":" << Quote(argv[2])
              << ",\"resource_bytes\":" << bytes.size()
              << ",\"resource_sha256\":\"" << Sha256(bytes.data(), bytes.size())
              << "\",\"image\":" << (image ? "true" : "false");
    if (image)
        std::cout << ",\"width\":" << texture.width << ",\"height\":" << texture.height
                  << ",\"rgba_bytes\":" << texture.rgba.size()
                  << ",\"rgba_sha256\":\"" << Sha256(texture.rgba.data(), texture.rgba.size()) << '"';
    else
        std::cout << ",\"image_error\":" << Quote(error);
    std::cout << "}\n";
    return 0;
}
