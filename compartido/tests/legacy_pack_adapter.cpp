#include "PackLib/Pack.h"
#include "EterLib/BufferPool.h"

#include <atomic>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {

void Require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

TPackFile ReadLooseFile(const std::filesystem::path& path)
{
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    Require(static_cast<bool>(stream), "Cannot open the loose fixture");
    const auto size = stream.tellg();
    Require(size >= 0 && size <= 64 * 1024 * 1024, "Invalid loose fixture size");
    TPackFile bytes(static_cast<size_t>(size));
    stream.seekg(0, std::ios::beg);
    if (!bytes.empty())
        Require(static_cast<bool>(stream.read(reinterpret_cast<char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()))), "Cannot read the loose fixture");
    return bytes;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 4)
    {
        std::cerr << "Usage: m2_legacy_pack_adapter <pack.pck> <entry-name> <loose-file>\n";
        return 2;
    }

    try
    {
        CPack pack;
        Require(pack.Load(argv[1]), "CPack::Load rejected the real pack");
        const auto name = m2::assets::PackReader::NormalizeName(argv[2]);
        const TPackFileEntry* fixture = nullptr;
        const TPackFileEntry* encrypted = nullptr;
        for (const auto& entry : pack.GetIndex())
        {
            if (m2::assets::PackReader::NormalizeName(entry.file_name) == name)
                fixture = &entry;
            if (!encrypted && entry.encryption == 1 && entry.compressed_size <= 64 * 1024 * 1024)
                encrypted = &entry;
        }
        Require(fixture != nullptr, "Fixture is absent from CPack::GetIndex");
        const auto* pooled = encrypted ? encrypted : fixture;

        const auto expected = ReadLooseFile(std::filesystem::u8path(argv[3]));
        TPackFile output;
        Require(pack.GetFile(*fixture, output) && output == expected,
            "CPack::GetFile differs from the original loose resource");

        CBufferPool pool;
        Require(pack.GetFileWithPool(*fixture, output, &pool) && output == expected,
            "CPack::GetFileWithPool differs from the original loose resource");

        TPackFile pooledExpected;
        Require(pack.GetFile(*pooled, pooledExpected), "Cannot read the pool fixture");
        Require(pack.GetFileWithPool(*pooled, output, &pool) && output == pooledExpected,
            "Pooled read differs from the direct read");
        if (encrypted)
            Require(pool.GetPoolSize() > 0, "Encrypted scratch was not returned to the real pool");
        else
            Require(pool.GetTotalAllocated() == 0, "Plaintext mapped reads allocated pool scratch");
        const auto allocations = pool.GetTotalAllocated();
        for (int i = 0; i < 16; ++i)
            Require(pack.GetFileWithPool(*pooled, output, &pool) && output == pooledExpected,
                "Repeated pooled read differs from the direct read");
        Require(pool.GetTotalAllocated() == allocations, "Sequential reads did not reuse pooled capacity");

        // The playable client shares CPack and CBufferPool between loader threads.
        std::atomic<bool> concurrentSuccess{true};
        std::vector<std::thread> workers;
        for (int worker = 0; worker < 4; ++worker)
        {
            workers.emplace_back([&] {
                TPackFile local;
                for (int i = 0; i < 16; ++i)
                    if (!pack.GetFileWithPool(*pooled, local, &pool) || local != pooledExpected)
                        concurrentSuccess = false;
            });
        }
        for (auto& worker : workers)
            worker.join();
        Require(concurrentSuccess, "Concurrent reads corrupted bytes or shared decoder state");

        auto invalid = *pooled;
        invalid.compressed_size = std::numeric_limits<uint64_t>::max();
        output.assign(8, 0xff);
        const auto allocationsBeforeInvalid = pool.GetTotalAllocated();
        Require(!pack.GetFileWithPool(invalid, output, &pool) && output.empty(),
            "Invalid size must fail with empty output");
        Require(pool.GetTotalAllocated() == allocationsBeforeInvalid,
            "Invalid size was passed to the pool before validation");
        invalid = *fixture;
        invalid.encryption = 2;
        output.assign(8, 0xff);
        Require(!pack.GetFile(invalid, output) && output.empty(),
            "Unsupported encryption must fail with empty output");

        // A failed reload must not leave a stale index pointing at new bytes.
        Require(!pack.Load(std::string(argv[1]) + ".missing-adapter-fixture"),
            "A nonexistent pack unexpectedly loaded");
        Require(pack.GetFile(*fixture, output) && output == expected,
            "Failed reload damaged the existing mapped pack");

        std::cout << "OK legacy CPack: " << pack.GetIndex().size() << " entries, "
                  << expected.size() << " fixture bytes; "
                  << (encrypted ? "encrypted pool reuse" : "plaintext zero-scratch reads")
                  << " and 64 concurrent reads passed\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "FAILED legacy CPack: " << error.what() << '\n';
        return 1;
    }
}
