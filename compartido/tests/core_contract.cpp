#include <m2/net/ControlPackets.h>
#include <m2/net/RingBuffer.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

// The live server uses these packed sizes. Pin the byte-level contract on both
// LLP64 Windows and LP64 Android rather than accepting a successful compilation
// as evidence that packets still match.
static_assert(sizeof(TPacketGCPhase) == 5);
static_assert(sizeof(TPacketGCPing) == 8);
static_assert(sizeof(TPacketCGPong) == 4);
static_assert(sizeof(TPacketGCKeyChallenge) == 72);
static_assert(sizeof(TPacketCGKeyResponse) == 68);
static_assert(sizeof(TPacketGCKeyComplete) == 76);
static_assert(alignof(TPacketGCKeyChallenge) == 1);
static_assert(alignof(TPacketGCKeyComplete) == 1);
static_assert(offsetof(TPacketGCPhase, phase) == 4);
static_assert(offsetof(TPacketGCPing, server_time) == 4);
static_assert(offsetof(TPacketGCKeyChallenge, server_pk) == 4);
static_assert(offsetof(TPacketGCKeyChallenge, challenge) == 36);
static_assert(offsetof(TPacketGCKeyChallenge, server_time) == 68);
static_assert(offsetof(TPacketCGKeyResponse, client_pk) == 4);
static_assert(offsetof(TPacketCGKeyResponse, challenge_response) == 36);
static_assert(offsetof(TPacketGCKeyComplete, encrypted_token) == 4);
static_assert(offsetof(TPacketGCKeyComplete, nonce) == 52);
static_assert(CG::PONG == 0x0006 && CG::KEY_RESPONSE == 0x000a);
static_assert(GC::PING == 0x0007 && GC::PHASE == 0x0008);
static_assert(GC::KEY_CHALLENGE == 0x000b && GC::KEY_COMPLETE == 0x000c);

namespace {
using Bytes = std::vector<std::uint8_t>;

void Require(bool condition, const char* message)
{
    if(!condition) throw std::runtime_error(message);
}

template<typename T>
void Exact(const T& packet, const Bytes& expected, const char* message)
{
    Require(expected.size() == sizeof(packet), "Invalid fixture size");
    Require(std::memcmp(&packet, expected.data(), sizeof(packet)) == 0, message);
}

void Append(Bytes& bytes, std::size_t count, unsigned first)
{
    for(std::size_t i = 0; i < count; ++i)
        bytes.push_back(static_cast<std::uint8_t>(first + i));
}

void CheckControlPackets()
{
    const std::uint32_t endian = 0x78563412;
    const std::array<std::uint8_t, 4> little = {0x12, 0x34, 0x56, 0x78};
    Require(std::memcmp(&endian, little.data(), little.size()) == 0,
        "The existing PC/server wire format requires little endian");

    const TPacketGCPhase phase = {GC::PHASE, sizeof(TPacketGCPhase), 5};
    Exact(phase, {0x08, 0x00, 0x05, 0x00, 0x05}, "Phase bytes differ from the live protocol");
    const TPacketGCPing ping = {GC::PING, sizeof(TPacketGCPing), endian};
    Exact(ping, {0x07, 0x00, 0x08, 0x00, 0x12, 0x34, 0x56, 0x78}, "Ping bytes differ from the live protocol");
    const TPacketCGPong pong = {CG::PONG, sizeof(TPacketCGPong)};
    Exact(pong, {0x06, 0x00, 0x04, 0x00}, "Pong bytes differ from the live protocol");

    TPacketGCKeyChallenge challenge{};
    challenge.header = GC::KEY_CHALLENGE;
    challenge.length = sizeof(challenge);
    challenge.server_time = endian;
    for(unsigned i = 0; i < 32; ++i) {
        challenge.server_pk[i] = static_cast<std::uint8_t>(i);
        challenge.challenge[i] = static_cast<std::uint8_t>(0xa0 + i);
    }
    Bytes expected = {0x0b, 0x00, 0x48, 0x00};
    Append(expected, 32, 0);
    Append(expected, 32, 0xa0);
    expected.insert(expected.end(), little.begin(), little.end());
    Exact(challenge, expected, "Key challenge bytes differ from the live protocol");

    TPacketCGKeyResponse response{};
    response.header = CG::KEY_RESPONSE;
    response.length = sizeof(response);
    for(unsigned i = 0; i < 32; ++i) {
        response.client_pk[i] = static_cast<std::uint8_t>(0x80 + i);
        response.challenge_response[i] = static_cast<std::uint8_t>(0x40 + i);
    }
    expected = {0x0a, 0x00, 0x44, 0x00};
    Append(expected, 32, 0x80);
    Append(expected, 32, 0x40);
    Exact(response, expected, "Key response bytes differ from the live protocol");

    TPacketGCKeyComplete complete{};
    complete.header = GC::KEY_COMPLETE;
    complete.length = sizeof(complete);
    for(unsigned i = 0; i < 48; ++i) complete.encrypted_token[i] = static_cast<std::uint8_t>(i);
    for(unsigned i = 0; i < 24; ++i) complete.nonce[i] = static_cast<std::uint8_t>(0x50 + i);
    expected = {0x0c, 0x00, 0x4c, 0x00};
    Append(expected, 48, 0);
    Append(expected, 24, 0x50);
    Exact(complete, expected, "Key complete bytes differ from the live protocol");
}

void CheckBufferStorage()
{
    RingBuffer empty;
    std::uint8_t value = 0;
    Require(empty.Capacity() == 0 && empty.ReadableBytes() == 0, "Default buffer is not empty");
    Require(!empty.Read(&value, 1) && !empty.Discard(1), "Empty reads consumed bytes");
    empty.Write(nullptr, 0);

    RingBuffer buffer(8);
    const std::array<std::uint8_t, 8> original = {0, 1, 2, 3, 4, 5, 6, 7};
    const std::array<std::uint8_t, 3> second = {20, 21, 22};
    buffer.Write(original.data(), original.size());
    Require(buffer.Discard(3), "Cannot consume prefix");
    buffer.Write(second.data(), second.size());
    const std::array<std::uint8_t, 8> compacted = {3, 4, 5, 6, 7, 20, 21, 22};
    std::array<std::uint8_t, 8> read{};
    Require(buffer.Capacity() == 8, "Compaction unnecessarily grew the buffer");
    Require(buffer.Peek(read.data(), read.size()) && read == compacted, "Compaction lost unread data");
    Require(buffer.Discard(5), "Cannot retain tail");
    buffer.Write(original.data(), 6);
    const std::array<std::uint8_t, 9> grown = {20, 21, 22, 0, 1, 2, 3, 4, 5};
    Require(buffer.Capacity() >= grown.size(), "Buffer did not grow");
    Require(buffer.ReadableBytes() == grown.size(), "Growth changed readable size");
    Require(std::memcmp(buffer.ReadPtr(), grown.data(), grown.size()) == 0, "Growth lost unread data");
    std::array<std::uint8_t, 3> middle{};
    Require(buffer.PeekAt(3, middle.data(), middle.size()) && middle == std::array<std::uint8_t, 3>{0, 1, 2}, "Offset peek returned wrong bytes");
    Require(!buffer.PeekAt(8, middle.data(), middle.size()), "Incomplete offset peek was accepted");
    Require(buffer.Discard(grown.size()), "Cannot drain buffer");
    Require(buffer.ReadableBytes() == 0 && buffer.ReadPos() == 0 && buffer.WritePos() == 0, "Empty buffer did not reset positions");

    buffer.Write(original.data(), 4);
    Require(buffer.Discard(1), "Cannot prepare reserve test");
    buffer.Reserve(64);
    Require(buffer.Capacity() == 64 && buffer.ReadableBytes() == 3, "Reserve changed unread size");
    Require(std::memcmp(buffer.ReadPtr(), original.data() + 1, 3) == 0, "Reserve lost bytes");
    buffer.Clear();
    buffer.EnsureWritable(4);
    std::memcpy(buffer.WritePtr(), original.data(), 4);
    buffer.CommitWrite(4);
    buffer.DataAt(1)[0] = 0xaa;
    Require(buffer.ReadableBytes() == 4 && buffer.ReadPtr()[1] == 0xaa, "Socket/encryption pointer API changed");
    buffer.Clear();
    buffer.Write(second.data(), second.size());
    std::array<std::uint8_t, 3> roundtrip{};
    Require(buffer.Read(roundtrip.data(), roundtrip.size()) && roundtrip == second, "Buffer cannot be reused after clear");
    Require(buffer.ReadableBytes() == 0, "Read did not consume data");
}

void CheckFragmentedFrames()
{
    // Actual phase/ping/pong frames, fragmented at every possible byte boundary.
    // A header or payload split across recv() calls must stay buffered intact.
    const std::vector<Bytes> frames = {
        {0x08, 0x00, 0x05, 0x00, 0x05},
        {0x07, 0x00, 0x08, 0x00, 0x12, 0x34, 0x56, 0x78},
        {0x06, 0x00, 0x04, 0x00}
    };
    Bytes wire;
    for(const auto& frame : frames) wire.insert(wire.end(), frame.begin(), frame.end());
    for(std::size_t chunkSize = 1; chunkSize <= wire.size(); ++chunkSize) {
        RingBuffer received(6);
        std::size_t completed = 0;
        for(std::size_t offset = 0; offset < wire.size();) {
            const auto count = std::min(chunkSize, wire.size() - offset);
            received.Write(wire.data() + offset, count);
            offset += count;
            while(received.HasBytes(4)) {
                std::array<std::uint8_t, 4> header{};
                Require(received.Peek(header.data(), header.size()), "Buffered header unavailable");
                const std::size_t length = header[2] | (std::size_t(header[3]) << 8);
                if(!received.HasBytes(length)) break;
                Require(completed < frames.size(), "Fragmentation created extra frames");
                Require(length == frames[completed].size(), "Fragmentation changed packet size");
                Bytes packet(length);
                Require(received.Read(packet.data(), packet.size()), "Complete frame unavailable");
                Require(packet == frames[completed], "Fragmentation changed packet bytes/order");
                ++completed;
            }
        }
        Require(completed == frames.size() && received.ReadableBytes() == 0,
            "Partial frames were dropped or retained after completion");
    }
}
}

int main()
{
    try {
        CheckControlPackets();
        CheckBufferStorage();
        CheckFragmentedFrames();
        std::cout << "PASS M2 core: live control bytes/layout, fragmented frames, buffer compaction/growth/reuse\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr << "FAIL M2 core: " << error.what() << '\n';
        return 1;
    }
}
