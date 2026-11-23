#include <m2/assets/PackReader.h>

#include <sodium.h>
#include <zstd.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <future>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace m2::assets;
using Bytes = PackReader::Bytes;

void Require(bool condition, const std::string& message) {
    if (!condition)
        throw std::runtime_error(message);
}

template<class T> T Load(const Bytes& bytes, std::size_t offset = 0) {
    T value;
    std::memcpy(&value, bytes.data() + offset, sizeof(value));
    return value;
}

template<class T> void Store(Bytes& bytes, const T& value, std::size_t offset = 0) {
    std::memcpy(bytes.data() + offset, &value, sizeof(value));
}

struct Resource {
    std::string name;
    Bytes data;
    bool encrypted;
};

Bytes MakePack(const std::vector<Resource>& resources) {
    PackFileHeader header{};
    header.entry_num = resources.size();
    header.data_begin = kPackHeaderBytes + resources.size() * kPackEntryBytes;
    for (std::size_t i = 0; i < kPackNonceBytes; ++i)
        header.nonce[i] = static_cast<std::uint8_t>(i + 11);
    Bytes bytes(static_cast<std::size_t>(header.data_begin));
    Store(bytes, header);
    for (std::size_t i = 0; i < resources.size(); ++i) {
        const auto& resource = resources[i];
        PackFileEntry entry{};
        Require(resource.name.size() < kPackFileNameBytes, "Fixture name too long");
        std::memcpy(entry.file_name, resource.name.data(), resource.name.size());
        entry.offset = bytes.size() - header.data_begin;
        entry.file_size = resource.data.size();
        entry.encryption = resource.encrypted ? 1 : 0;
        for (std::size_t j = 0; j < kPackNonceBytes; ++j)
            entry.nonce[j] = static_cast<std::uint8_t>(j + 57 + i);
        Bytes compressed(ZSTD_compressBound(resource.data.size()));
        const auto size = ZSTD_compress(compressed.data(), compressed.size(), resource.data.data(),
                                         resource.data.size(), 3);
        Require(!ZSTD_isError(size), "Fixture compression failed");
        compressed.resize(size);
        entry.compressed_size = compressed.size();
        if (entry.encryption)
            Require(crypto_stream_xchacha20_xor(compressed.data(), compressed.data(), size,
                        entry.nonce, kPackKey.data()) == 0, "Fixture payload encryption failed");
        bytes.insert(bytes.end(), compressed.begin(), compressed.end());
        Require(crypto_stream_xchacha20_xor(reinterpret_cast<std::uint8_t*>(&entry),
                    reinterpret_cast<const std::uint8_t*>(&entry), sizeof(entry), header.nonce,
                    kPackKey.data()) == 0, "Fixture index encryption failed");
        Store(bytes, entry, kPackHeaderBytes + i * kPackEntryBytes);
    }
    return bytes;
}

template<class Change> Bytes ChangeEntry(Bytes bytes, Change change, std::size_t index = 0) {
    const auto header = Load<PackFileHeader>(bytes);
    const auto offset = kPackHeaderBytes + index * kPackEntryBytes;
    auto entry = Load<PackFileEntry>(bytes, offset);
    crypto_stream_xchacha20_xor(reinterpret_cast<std::uint8_t*>(&entry),
        reinterpret_cast<const std::uint8_t*>(&entry), sizeof(entry), header.nonce, kPackKey.data());
    change(entry);
    crypto_stream_xchacha20_xor(reinterpret_cast<std::uint8_t*>(&entry),
        reinterpret_cast<const std::uint8_t*>(&entry), sizeof(entry), header.nonce, kPackKey.data());
    Store(bytes, entry, offset);
    return bytes;
}

void Reject(const Bytes& bytes, PackReaderLimits limits = {}) {
    PackReader reader(limits);
    std::string error;
    Require(!reader.OpenMemory(bytes.data(), bytes.size(), &error), "Invalid pack was accepted");
    Require(!reader.IsOpen() && reader.Index().empty(), "Failed open left partial reader state");
    Require(!error.empty(), "Failed open omitted diagnostic");
}

Bytes ReadDisk(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    Require(static_cast<bool>(file), "Cannot open expected fixture");
    const auto size = file.tellg();
    Require(size >= 0, "Cannot measure expected fixture");
    Bytes bytes(static_cast<std::size_t>(size));
    file.seekg(0);
    Require(static_cast<bool>(file.read(reinterpret_cast<char*>(bytes.data()), bytes.size())),
            "Cannot read expected fixture");
    return bytes;
}

void SyntheticContracts() {
    const std::vector<Resource> resources = {
        {"d:/ymir work/ui/test.tga", {1, 5, 9, 3, 7}, false},
        {"game.py", {'p', 'r', 'i', 'n', 't', '(', ')', '\n'}, true},
        {"empty", {}, true}
    };
    const auto good = MakePack(resources);
    PackReader reader;
    std::string error;
    Require(reader.OpenMemory(good.data(), good.size(), &error), error.c_str());
    Require(reader.Index().size() == resources.size(), "Wrong index count");
    Bytes result{99}, scratch{88};
    Require(reader.Read("D:\\YMIR WORK\\UI\\TEST.TGA", result, &error, &scratch), error.c_str());
    Require(result == resources[0].data, "Plain payload mismatch");
    Require(scratch == Bytes{88}, "Mapped plain payload copied unnecessarily");
    Require(reader.Read("GAME.PY", result, &error, &scratch), error.c_str());
    Require(result == resources[1].data, "Encrypted payload mismatch");
    Require(reader.Read("empty", result, &error), error.c_str());
    Require(result.empty(), "Empty resource mismatch");
    Require(!reader.Read("missing", result, &error) && result.empty(), "Missing read kept output");
    Require(!reader.Read("game.py", result, &error, &result), "Aliased scratch accepted");
    auto concurrentRead = [&reader, &resources]() {
        for (int i = 0; i < 40; ++i) {
            Bytes output;
            Require(reader.Read("game.py", output), "Concurrent read failed");
            Require(output == resources[1].data, "Concurrent read corrupted output");
        }
    };
    auto first = std::async(std::launch::async, concurrentRead);
    auto second = std::async(std::launch::async, concurrentRead);
    first.get();
    second.get();

    // Callback source owns no bulk copy and fails cleanly after a payload read error.
    bool failPayload = false;
    const auto header = Load<PackFileHeader>(good);
    Require(reader.OpenSource(good.size(), [&good, &failPayload, header](std::uint64_t offset,
                                std::uint8_t* destination, std::size_t count) {
        if ((failPayload && offset >= header.data_begin) || offset > good.size() ||
            count > good.size() - offset)
            return false;
        std::memcpy(destination, good.data() + static_cast<std::size_t>(offset), count);
        return true;
    }, &error), error.c_str());
    Require(reader.Read("game.py", result), "Callback payload failed");
    failPayload = true;
    Require(!reader.Read("game.py", result, &error) && result.empty(), "Failed callback kept output");

    Reject(Bytes(39));
    auto broken = good;
    broken.resize(kPackHeaderBytes + kPackEntryBytes - 1);
    Reject(broken);
    auto changedHeader = header;
    changedHeader.entry_num = std::numeric_limits<std::uint64_t>::max();
    broken = good; Store(broken, changedHeader); Reject(broken);
    changedHeader = header; changedHeader.data_begin = 0;
    broken = good; Store(broken, changedHeader); Reject(broken);
    changedHeader = header; changedHeader.data_begin = std::numeric_limits<std::uint64_t>::max();
    broken = good; Store(broken, changedHeader); Reject(broken);
    broken = good; broken.pop_back(); Reject(broken);
    Reject(ChangeEntry(good, [](auto& entry) { std::memset(entry.file_name, 'x', kPackFileNameBytes); }));
    Reject(ChangeEntry(good, [](auto& entry) { entry.file_name[0] = '\0'; }));
    Reject(ChangeEntry(good, [](auto& entry) { entry.encryption = 2; }));
    Reject(ChangeEntry(good, [](auto& entry) { entry.offset = std::numeric_limits<std::uint64_t>::max(); }));
    Reject(ChangeEntry(good, [](auto& entry) { entry.compressed_size = std::numeric_limits<std::uint64_t>::max(); }));
    Reject(ChangeEntry(good, [](auto& entry) { entry.file_size = std::numeric_limits<std::uint64_t>::max(); }));
    Reject(ChangeEntry(good, [](auto& entry) { entry.compressed_size = 0; }));
    Reject(MakePack({{"SAME", {1}, false}, {"same", {2}, false}}));
    PackReaderLimits limits;
    limits.maxEntries = 2; Reject(good, limits);
    limits = {}; limits.maxIndexBytes = 310; Reject(good, limits);
    limits = {}; limits.maxResourceBytes = 1; Reject(good, limits);
    limits = {}; limits.maxCompressedBytes = 1; Reject(good, limits);
    limits = {}; limits.maxWindowLog = 31; Reject(good, limits);

    auto wrongKey = kPackKey;
    wrongKey[0] ^= 1;
    PackReader wrong({}, wrongKey);
    Require(!wrong.OpenMemory(good.data(), good.size(), &error), "Wrong index key accepted");
    const auto largeWindow = MakePack({{"window", Bytes(8192, 42), false}});
    limits = {}; limits.maxWindowLog = 10;
    PackReader limitedWindow(limits);
    Require(limitedWindow.OpenMemory(largeWindow.data(), largeWindow.size(), &error), error.c_str());
    Require(!limitedWindow.Read("window", result, &error) && result.empty(), "Zstd window cap ignored");

    auto corrupt = good;
    corrupt[static_cast<std::size_t>(header.data_begin)] ^= 0xFF;
    Require(reader.OpenMemory(corrupt.data(), corrupt.size(), &error), error.c_str());
    result = {66};
    Require(!reader.Read(resources[0].name, result, &error) && result.empty(), "Bad Zstd accepted");
    corrupt = ChangeEntry(good, [](auto& entry) { ++entry.file_size; });
    Require(reader.OpenMemory(corrupt.data(), corrupt.size(), &error), error.c_str());
    Require(!reader.Read(resources[0].name, result, &error) && result.empty(), "False output size accepted");
    auto forged = reader.Index()[0];
    forged.offset = std::numeric_limits<std::uint64_t>::max();
    Require(!reader.CanRead(forged, &error), "Forged entry accepted before pool allocation");
    Require(!reader.ReadEntry(forged, result, &error) && result.empty(), "Forged entry read accepted");
    Require(!reader.OpenMemory(good.data(), 1, &error), "Truncated reopen succeeded");
    Require(!reader.Read("game.py", result, &error), "Failed reopen retained previous source");
}

void CurrentRootContract(const std::filesystem::path& pack, const std::filesystem::path& game) {
    PackReader reader;
    std::string error;
    Require(reader.OpenFile(pack, &error), error.c_str());
    const auto expected = ReadDisk(game);
    Bytes actual;
    Require(reader.Read("game.py", actual, &error), error.c_str());
    Require(actual == expected, "Current root.pck/game.py differs from installed client assets");
    auto concurrentFileRead = [&reader, &expected]() {
        for (int i = 0; i < 4; ++i) {
            Bytes output;
            Require(reader.Read("game.py", output), "Concurrent file-backed read failed");
            Require(output == expected, "Concurrent file-backed read corrupted output");
        }
    };
    auto first = std::async(std::launch::async, concurrentFileRead);
    auto second = std::async(std::launch::async, concurrentFileRead);
    first.get();
    second.get();
    // Decode every resource, including both index and payload encryption paths.
    std::uint64_t total = 0;
    for (const auto& entry : reader.Index()) {
        Require(reader.ReadEntry(entry, actual, &error), error.c_str());
        total += actual.size();
    }
    std::cout << "Current root: " << reader.Index().size() << " resources, " << total
              << " decoded bytes; game.py matches installed assets\n";
}
} // namespace

int main(int argc, char** argv) {
    try {
        Require(sodium_init() >= 0, "Sodium initialization failed");
        SyntheticContracts();
        if (argc == 3)
            CurrentRootContract(argv[1], argv[2]);
        else
            Require(argc == 1, "Usage: m2_pack_reader_test [root.pck extracted-game.py]");
        std::cout << "Portable PCK reader contracts passed\n";
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "PCK reader contract failed: " << exception.what() << '\n';
        return 1;
    }
}
