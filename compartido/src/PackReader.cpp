#include <m2/assets/PackReader.h>

#include <sodium.h>
#define ZSTD_STATIC_LINKING_ONLY
#include <zstd.h>

#include <cstring>
#include <fstream>
#include <limits>
#include <memory>
#include <mutex>
#include <stdexcept>

namespace m2::assets {
namespace {

bool Fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

void ClearError(std::string* error) {
    if (error)
        error->clear();
}

bool FitsMemory(std::uint64_t size) {
    return size <= static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()) &&
           size <= static_cast<std::uint64_t>(std::numeric_limits<std::streamsize>::max());
}

std::size_t NameLength(const PackFileEntry& entry) {
    const auto* end = static_cast<const char*>(std::memchr(entry.file_name, '\0', kPackFileNameBytes));
    return end ? static_cast<std::size_t>(end - entry.file_name) : kPackFileNameBytes;
}

struct FileSource {
    std::ifstream stream;
    std::mutex mutex;
};

} // namespace

PackReader::PackReader(PackReaderLimits limits, std::array<std::uint8_t, 32> key)
    : limits_(limits), key_(key) {
    static_assert(kPackNonceBytes == crypto_stream_xchacha20_NONCEBYTES);
    static_assert(kPackKey.size() == crypto_stream_xchacha20_KEYBYTES);
}

void PackReader::Close() noexcept {
    readAt_ = {};
    memory_ = nullptr;
    index_.clear();
    names_.clear();
    header_ = {};
    fileBytes_ = 0;
}

bool PackReader::OpenFile(const std::filesystem::path& path, std::string* error) {
    Close();
    ClearError(error);
    try {
        auto file = std::make_shared<FileSource>();
        file->stream.open(path, std::ios::binary | std::ios::ate);
        if (!file->stream)
            return Fail(error, "Cannot open pack file");
        const auto end = file->stream.tellg();
        if (end < 0)
            return Fail(error, "Cannot determine pack size");
        const auto size = static_cast<std::uint64_t>(end);
        return OpenSource(size, [file, size](std::uint64_t offset, std::uint8_t* destination,
                                             std::size_t count) {
            if (offset > size || count > size - offset || !FitsMemory(count) ||
                offset > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max()))
                return false;
            std::lock_guard<std::mutex> lock(file->mutex);
            file->stream.clear();
            file->stream.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
            if (!file->stream)
                return false;
            if (!count)
                return true;
            return static_cast<bool>(file->stream.read(reinterpret_cast<char*>(destination),
                                                        static_cast<std::streamsize>(count)));
        }, error);
    } catch (const std::exception& exception) {
        Close();
        return Fail(error, std::string("Cannot open pack: ") + exception.what());
    }
}

bool PackReader::ValidateEntry(const PackFileEntry& entry, std::string* error) const {
    const auto length = NameLength(entry);
    if (!length || length == kPackFileNameBytes)
        return Fail(error, "Pack entry has an empty or unterminated name");
    if (entry.encryption > 1)
        return Fail(error, "Pack entry uses an unsupported encryption mode");
    if (!PackEntryRangeInBounds(header_, entry, fileBytes_))
        return Fail(error, "Pack entry payload is outside the file");
    if (!entry.compressed_size || entry.compressed_size > limits_.maxCompressedBytes ||
        entry.file_size > limits_.maxResourceBytes || !FitsMemory(entry.compressed_size) ||
        !FitsMemory(entry.file_size))
        return Fail(error, "Pack entry exceeds resource limits");
    return true;
}

bool PackReader::CanRead(const PackFileEntry& entry, std::string* error) const {
    ClearError(error);
    return IsOpen() ? ValidateEntry(entry, error) : Fail(error, "Pack is not open");
}

bool PackReader::OpenMemory(const std::uint8_t* bytes, std::size_t size, std::string* error) {
    if (!bytes) {
        Close();
        return Fail(error, "Pack memory source is null");
    }
    if (!OpenSource(size, [bytes, size](std::uint64_t offset, std::uint8_t* destination,
                                       std::size_t count) {
            if (offset > size || count > size - offset)
                return false;
            std::memcpy(destination, bytes + static_cast<std::size_t>(offset), count);
            return true;
        }, error))
        return false;
    memory_ = bytes;
    return true;
}

bool PackReader::OpenSource(std::uint64_t fileBytes, ReadAt readAt, std::string* error) {
    Close();
    ClearError(error);
    try {
        if (!readAt)
            return Fail(error, "Pack source has no read callback");
        if (fileBytes < kPackHeaderBytes)
            return Fail(error, "Pack header is truncated");
        if (sodium_init() < 0)
            return Fail(error, "Cannot initialize pack cryptography");
        if (!readAt(0, reinterpret_cast<std::uint8_t*>(&header_), kPackHeaderBytes)) {
            Close();
            return Fail(error, "Cannot read pack header");
        }
        if (ValidatePackHeader(header_, fileBytes) != PackLayoutError::None) {
            Close();
            return Fail(error, "Pack header has invalid index or data bounds");
        }
        if (header_.entry_num > limits_.maxEntries ||
            header_.entry_num > limits_.maxIndexBytes / kPackEntryBytes ||
            !FitsMemory(header_.entry_num * kPackEntryBytes) ||
            limits_.maxWindowLog < 10 || limits_.maxWindowLog > 30) {
            Close();
            return Fail(error, "Pack index or decoder configuration exceeds limits");
        }

        fileBytes_ = fileBytes;
        index_.resize(static_cast<std::size_t>(header_.entry_num));
        names_.reserve(index_.size());
        for (std::size_t i = 0; i < index_.size(); ++i) {
            auto& entry = index_[i];
            const auto offset = kPackHeaderBytes + static_cast<std::uint64_t>(i) * kPackEntryBytes;
            if (!readAt(offset, reinterpret_cast<std::uint8_t*>(&entry), kPackEntryBytes)) {
                Close();
                return Fail(error, "Cannot read pack index");
            }
            // PackMaker restarts the stream for EACH index entry with header nonce.
            if (crypto_stream_xchacha20_xor(reinterpret_cast<std::uint8_t*>(&entry),
                    reinterpret_cast<const std::uint8_t*>(&entry), kPackEntryBytes,
                    header_.nonce, key_.data()) != 0) {
                Close();
                return Fail(error, "Cannot decrypt pack index entry");
            }
            if (!ValidateEntry(entry, error)) {
                Close();
                return false;
            }
            auto name = NormalizeName(std::string_view(entry.file_name, NameLength(entry)));
            if (!names_.emplace(std::move(name), i).second) {
                Close();
                return Fail(error, "Pack index has duplicate normalized names");
            }
        }
        readAt_ = std::move(readAt);
        return true;
    } catch (const std::exception& exception) {
        Close();
        return Fail(error, std::string("Cannot load pack index: ") + exception.what());
    }
}

std::string PackReader::NormalizeName(std::string_view name) {
    std::string result(name);
    for (auto& character : result) {
        if (character == '\\')
            character = '/';
        else if (character >= 'A' && character <= 'Z')
            character = static_cast<char>(character + ('a' - 'A'));
    }
    return result;
}

bool PackReader::Read(std::string_view name, Bytes& output, std::string* error, Bytes* scratch) const {
    output.clear();
    ClearError(error);
    if (!IsOpen())
        return Fail(error, "Pack is not open");
    if (name.empty() || name.size() >= kPackFileNameBytes || name.find('\0') != std::string_view::npos)
        return Fail(error, "Invalid pack lookup name");
    const auto found = names_.find(NormalizeName(name));
    if (found == names_.end())
        return Fail(error, "Resource is absent from pack");
    return ReadEntry(index_[found->second], output, error, scratch);
}

bool PackReader::ReadEntry(const PackFileEntry& entry, Bytes& output, std::string* error,
                           Bytes* scratch) const {
    output.clear();
    ClearError(error);
    if (!IsOpen())
        return Fail(error, "Pack is not open");
    if (scratch == &output)
        return Fail(error, "Pack output and scratch must be separate buffers");
    if (!ValidateEntry(entry, error))
        return false;
    try {
        Bytes temporary;
        auto& compressed = scratch ? *scratch : temporary;
        const auto compressedSize = static_cast<std::size_t>(entry.compressed_size);
        const std::uint8_t* data = nullptr;
        if (memory_ && entry.encryption == 0) {
            data = memory_ + static_cast<std::size_t>(header_.data_begin + entry.offset);
        } else {
            compressed.resize(compressedSize);
            if (!readAt_(header_.data_begin + entry.offset, compressed.data(), compressed.size()))
                return Fail(error, "Cannot read pack payload");
            if (entry.encryption == 1 && crypto_stream_xchacha20_xor(compressed.data(),
                    compressed.data(), compressed.size(), entry.nonce, key_.data()) != 0)
                return Fail(error, "Cannot decrypt pack payload");
            data = compressed.data();
        }

        const auto frameSize = ZSTD_getFrameContentSize(data, compressedSize);
        if (frameSize == ZSTD_CONTENTSIZE_ERROR ||
            (frameSize != ZSTD_CONTENTSIZE_UNKNOWN && frameSize != entry.file_size))
            return Fail(error, "Pack payload has an invalid or mismatched Zstd frame size");
        const auto frameBytes = ZSTD_findFrameCompressedSize(data, compressedSize);
        if (ZSTD_isError(frameBytes) || frameBytes != compressedSize)
            return Fail(error, "Pack payload must contain exactly one complete Zstd frame");
        ZSTD_frameHeader frameHeader{};
        const auto parsed = ZSTD_getFrameHeader(&frameHeader, data, compressedSize);
        if (parsed != 0 || frameHeader.windowSize > (1ULL << limits_.maxWindowLog))
            return Fail(error, "Pack Zstd frame exceeds the decoder window limit");

        // The legacy format has no authentication tag. Bounds plus strict Zstd
        // checks detect invalid data, but cannot provide cryptographic integrity.
        static thread_local std::unique_ptr<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)>
            context(ZSTD_createDCtx(), &ZSTD_freeDCtx);
        if (!context)
            return Fail(error, "Cannot allocate Zstd decoder");
        if (ZSTD_isError(ZSTD_DCtx_reset(context.get(), ZSTD_reset_session_and_parameters)))
            return Fail(error, "Cannot reset Zstd decoder");
        const auto parameter = ZSTD_DCtx_setParameter(context.get(), ZSTD_d_windowLogMax,
                                                       limits_.maxWindowLog);
        if (ZSTD_isError(parameter))
            return Fail(error, "Cannot set Zstd decoder limit");
        output.resize(static_cast<std::size_t>(entry.file_size));
        const auto decoded = ZSTD_decompressDCtx(context.get(), output.data(), output.size(),
                                                 data, compressedSize);
        if (ZSTD_isError(decoded) || decoded != entry.file_size) {
            output.clear();
            return Fail(error, "Cannot decompress pack payload to its declared size");
        }
        return true;
    } catch (const std::exception& exception) {
        output.clear();
        return Fail(error, std::string("Cannot read pack resource: ") + exception.what());
    }
}

} // namespace m2::assets
