#pragma once

#include <climits>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

// The existing PC pack format stores integer fields in little-endian order.
// Reject an unsupported native byte order rather than silently changing files.
#if defined(_WIN32)
#elif defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
#else
#error "Metin2 legacy packs require a little-endian target or an explicit byte-order decoder."
#endif

namespace m2::assets {

inline constexpr std::size_t kPackFileNameBytes = 261;
inline constexpr std::size_t kPackNonceBytes = 24;
inline constexpr std::size_t kPackHeaderBytes = 40;
inline constexpr std::size_t kPackEntryBytes = 310;

// These are the on-disk fields, not host CRT constants such as FILENAME_MAX.
// The names and order intentionally match the current PC client and PackMaker.
#pragma pack(push, 1)
struct PackFileHeader {
    std::uint64_t entry_num;
    std::uint64_t data_begin;
    std::uint8_t nonce[kPackNonceBytes];
};

struct PackFileEntry {
    char file_name[kPackFileNameBytes];
    std::uint64_t offset;
    std::uint64_t file_size;
    std::uint64_t compressed_size;
    std::uint8_t encryption;
    std::uint8_t nonce[kPackNonceBytes];
};
#pragma pack(pop)

static_assert(CHAR_BIT == 8, "The pack format uses eight-bit bytes.");
static_assert(std::is_standard_layout_v<PackFileHeader> && std::is_trivially_copyable_v<PackFileHeader>);
static_assert(std::is_standard_layout_v<PackFileEntry> && std::is_trivially_copyable_v<PackFileEntry>);
static_assert(sizeof(PackFileHeader) == kPackHeaderBytes);
static_assert(sizeof(PackFileEntry) == kPackEntryBytes);
static_assert(alignof(PackFileHeader) == 1 && alignof(PackFileEntry) == 1);
static_assert(offsetof(PackFileHeader, entry_num) == 0);
static_assert(offsetof(PackFileHeader, data_begin) == 8);
static_assert(offsetof(PackFileHeader, nonce) == 16);
static_assert(offsetof(PackFileEntry, file_name) == 0);
static_assert(offsetof(PackFileEntry, offset) == 261);
static_assert(offsetof(PackFileEntry, file_size) == 269);
static_assert(offsetof(PackFileEntry, compressed_size) == 277);
static_assert(offsetof(PackFileEntry, encryption) == 285);
static_assert(offsetof(PackFileEntry, nonce) == 286);

enum class PackLayoutError {
    None,
    HeaderTruncated,
    IndexSizeOverflow,
    IndexTruncated,
    DataOverlapsIndex,
    DataOffsetOutOfBounds
};

// This checks the public layout only: no keys, decryption or allocation.
// Bounds are expressed by subtraction so hostile counts cannot wrap additions.
constexpr PackLayoutError ValidatePackHeader(const PackFileHeader& header, std::uint64_t fileBytes) noexcept {
    if (fileBytes < kPackHeaderBytes)
        return PackLayoutError::HeaderTruncated;
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    if (header.entry_num > (maximum - kPackHeaderBytes) / kPackEntryBytes)
        return PackLayoutError::IndexSizeOverflow;
    const auto indexEnd = kPackHeaderBytes + header.entry_num * kPackEntryBytes;
    if (indexEnd > fileBytes)
        return PackLayoutError::IndexTruncated;
    if (header.data_begin < indexEnd)
        return PackLayoutError::DataOverlapsIndex;
    if (header.data_begin > fileBytes)
        return PackLayoutError::DataOffsetOutOfBounds;
    return PackLayoutError::None;
}

// Entry fields can be checked after the caller decodes an index entry. This
// helper deliberately does not handle encryption or change loader policy.
constexpr bool PackEntryRangeInBounds(const PackFileHeader& header, const PackFileEntry& entry,
                                     std::uint64_t fileBytes) noexcept {
    if (ValidatePackHeader(header, fileBytes) != PackLayoutError::None)
        return false;
    const auto payloadBytes = fileBytes - header.data_begin;
    return entry.offset <= payloadBytes && entry.compressed_size <= payloadBytes - entry.offset;
}

} // namespace m2::assets
