#include <m2/assets/PackFormat.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace m2::assets;
int checks = 0;

void Require(bool condition, const char* description) {
    if (!condition)
        throw std::runtime_error(description);
    ++checks;
}

void CheckSyntheticLayouts() {
    const std::uint32_t endianProbe = 0x01020304;
    std::array<std::uint8_t, sizeof(endianProbe)> bytes{};
    std::memcpy(bytes.data(), &endianProbe, bytes.size());
    Require(bytes[0] == 4 && bytes[1] == 3 && bytes[2] == 2 && bytes[3] == 1, "native byte order changed");

    PackFileHeader empty{0, kPackHeaderBytes, {}};
    Require(ValidatePackHeader(empty, kPackHeaderBytes) == PackLayoutError::None, "empty pack layout");
    Require(ValidatePackHeader(empty, kPackHeaderBytes - 1) == PackLayoutError::HeaderTruncated, "truncated header accepted");

    PackFileHeader one{1, kPackHeaderBytes + kPackEntryBytes, {}};
    const auto indexEnd = one.data_begin;
    Require(ValidatePackHeader(one, indexEnd) == PackLayoutError::None, "single index entry layout");
    Require(ValidatePackHeader(one, indexEnd - 1) == PackLayoutError::IndexTruncated, "truncated index accepted");

    auto overlap = one;
    overlap.data_begin = indexEnd - 1;
    Require(ValidatePackHeader(overlap, indexEnd) == PackLayoutError::DataOverlapsIndex, "overlapping data accepted");
    auto missingData = one;
    missingData.data_begin = indexEnd + 1;
    Require(ValidatePackHeader(missingData, indexEnd) == PackLayoutError::DataOffsetOutOfBounds, "data beyond EOF accepted");

    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    auto overflow = one;
    overflow.entry_num = maximum;
    Require(ValidatePackHeader(overflow, maximum) == PackLayoutError::IndexSizeOverflow, "entry-count overflow accepted");
    overflow.entry_num = (maximum - kPackHeaderBytes) / kPackEntryBytes + 1;
    Require(ValidatePackHeader(overflow, maximum) == PackLayoutError::IndexSizeOverflow, "index multiplication overflow accepted");

    PackFileEntry entry{};
    entry.offset = 7;
    entry.compressed_size = 9;
    Require(PackEntryRangeInBounds(one, entry, indexEnd + 16), "exact payload boundary rejected");
    Require(!PackEntryRangeInBounds(one, entry, indexEnd + 15), "truncated payload accepted");
    entry.offset = maximum;
    Require(!PackEntryRangeInBounds(one, entry, maximum), "payload offset overflow accepted");
    entry.offset = 1;
    entry.compressed_size = maximum;
    Require(!PackEntryRangeInBounds(one, entry, maximum), "payload size overflow accepted");
    entry.offset = entry.compressed_size = 0;
    Require(PackEntryRangeInBounds(one, entry, indexEnd), "empty payload entry rejected");
    Require(!PackEntryRangeInBounds(overlap, entry, indexEnd), "entry accepted with invalid header");

    // Test an independently encoded little-endian header rather than only
    // assigning C++ fields; this catches field-order or integer-width changes.
    std::array<std::uint8_t, kPackHeaderBytes> encoded{};
    encoded[0] = 1;
    encoded[8] = 0x5e;
    encoded[9] = 0x01; // 350 = 40-byte header + one 310-byte index entry.
    PackFileHeader decoded{};
    std::memcpy(&decoded, encoded.data(), encoded.size());
    Require(decoded.entry_num == 1 && decoded.data_begin == 350, "little-endian header decoding changed");
    Require(ValidatePackHeader(decoded, 350) == PackLayoutError::None, "encoded header layout rejected");
}

void CheckExistingPack(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    Require(stream.is_open(), "cannot open supplied pack");
    const auto end = stream.tellg();
    Require(end >= std::streampos(0), "cannot determine pack size");
    const auto fileBytes = static_cast<std::uint64_t>(static_cast<std::streamoff>(end));
    stream.seekg(0, std::ios::beg);
    PackFileHeader header{};
    stream.read(reinterpret_cast<char*>(&header), sizeof(header));
    Require(stream.gcount() == static_cast<std::streamsize>(sizeof(header)), "pack header is truncated");
    Require(ValidatePackHeader(header, fileBytes) == PackLayoutError::None, "invalid pack header/index bounds");

    // Current PackMaker writes the data immediately after the index. Verifying
    // that equation against real files proves the legacy 310-byte entry stride.
    const auto indexBytes = header.entry_num * kPackEntryBytes;
    Require(header.data_begin == kPackHeaderBytes + indexBytes, "supplied pack does not use the PC index stride");
    std::array<char, kPackEntryBytes> encryptedEntry{};
    for (std::uint64_t i = 0; i < header.entry_num; ++i) {
        stream.read(encryptedEntry.data(), encryptedEntry.size());
        Require(stream.gcount() == static_cast<std::streamsize>(encryptedEntry.size()), "pack index entry is truncated");
    }
    Require(static_cast<std::uint64_t>(static_cast<std::streamoff>(stream.tellg())) == header.data_begin, "index cursor does not reach payload boundary");
    std::cout << "PACK OK " << path.filename().string() << " entries=" << header.entry_num
              << " header=" << kPackHeaderBytes << " stride=" << kPackEntryBytes << '\n';
    // The index is encrypted: individual real entry offsets and payloads are
    // intentionally not decoded or claimed as verified by this keyless test.
}

} // namespace

int main(int argc, char** argv) {
    try {
        CheckSyntheticLayouts();
        for (int i = 1; i < argc; ++i) {
            const std::filesystem::path path(argv[i]);
            if (std::filesystem::is_directory(path)) {
                std::vector<std::filesystem::path> packs;
                for (const auto& entry : std::filesystem::directory_iterator(path))
                    if (entry.is_regular_file() && entry.path().extension() == ".pck")
                        packs.push_back(entry.path());
                std::sort(packs.begin(), packs.end());
                Require(!packs.empty(), "supplied directory contains no .pck files");
                for (const auto& pack : packs)
                    CheckExistingPack(pack);
            } else {
                CheckExistingPack(path);
            }
        }
        std::cout << "PASS pack contract: " << checks << " checks\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL pack contract: " << error.what() << '\n';
        return 1;
    }
}
