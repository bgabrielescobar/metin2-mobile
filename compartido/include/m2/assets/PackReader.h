#pragma once

#include <m2/assets/PackFormat.h>

#include <array>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace m2::assets {

// The existing PackMaker/client format key. Keeping one definition lets both
// clients read the current archives without changing or repacking them.
inline constexpr std::array<std::uint8_t, 32> kPackKey = {
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
    0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF,
    0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
    0xFE, 0xDC, 0xBA, 0x98, 0x76, 0x54, 0x32, 0x10
};

struct PackReaderLimits {
    std::uint64_t maxEntries = 200000;
    std::uint64_t maxIndexBytes = 64ULL * 1024 * 1024;
    std::uint64_t maxResourceBytes = 256ULL * 1024 * 1024;
    std::uint64_t maxCompressedBytes = 256ULL * 1024 * 1024;
    int maxWindowLog = 27; // Bound Zstd history to 128 MiB, independently of output.
};

class PackReader {
public:
    using Bytes = std::vector<std::uint8_t>;
    // Read exactly count bytes, or return false. The callback must remain valid
    // until Close/Open and support concurrent calls if Read is used concurrently.
    using ReadAt = std::function<bool(std::uint64_t offset, std::uint8_t* destination,
                                      std::size_t count)>;

    explicit PackReader(PackReaderLimits limits = {},
                        std::array<std::uint8_t, 32> key = kPackKey);

    // Only the bounded index is loaded. Payloads are read individually on demand.
    // OpenFile owns its file handle and serializes seek/read, not decompression.
    bool OpenFile(const std::filesystem::path& path, std::string* error = nullptr);
    bool OpenSource(std::uint64_t fileBytes, ReadAt readAt, std::string* error = nullptr);
    // Non-owning, immutable mapped bytes must outlive this reader. Unencrypted
    // payloads are decompressed directly from the mapping, without a second copy.
    bool OpenMemory(const std::uint8_t* bytes, std::size_t size, std::string* error = nullptr);
    void Close() noexcept;

    bool IsOpen() const noexcept { return static_cast<bool>(readAt_); }
    const PackFileHeader& Header() const noexcept { return header_; }
    const std::vector<PackFileEntry>& Index() const noexcept { return index_; }
    const PackReaderLimits& Limits() const noexcept { return limits_; }
    bool CanRead(const PackFileEntry& entry, std::string* error = nullptr) const;

    // After a successful Open, concurrent Read/ReadEntry calls are supported.
    // Open/Close must not race reads. Each caller needs its own output/scratch.
    // Failure always leaves output empty. Optional scratch retains capacity for
    // the legacy client's buffer pool; it must not alias output.
    bool Read(std::string_view name, Bytes& output, std::string* error = nullptr,
              Bytes* scratch = nullptr) const;
    bool ReadEntry(const PackFileEntry& entry, Bytes& output, std::string* error = nullptr,
                   Bytes* scratch = nullptr) const;

    // Virtual archive names may contain the original "d:/ymir work/" prefix.
    // They are lookup keys only and are never used as extraction destinations.
    static std::string NormalizeName(std::string_view name);

private:
    bool ValidateEntry(const PackFileEntry& entry, std::string* error) const;

    PackReaderLimits limits_;
    std::array<std::uint8_t, 32> key_;
    PackFileHeader header_{};
    std::uint64_t fileBytes_ = 0;
    ReadAt readAt_;
    const std::uint8_t* memory_ = nullptr;
    std::vector<PackFileEntry> index_;
    std::unordered_map<std::string, std::size_t> names_;
};

} // namespace m2::assets
