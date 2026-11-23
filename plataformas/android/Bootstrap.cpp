#include <android/log.h>
#include <android_native_app_glue.h>
#include <m2/net/ControlPackets.h>
#include <m2/net/RingBuffer.h>
#include <m2/assets/PackFormat.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <mutex>
#include "PythonRuntime.h"

extern "C" void m2_graphics_demo_main(android_app* state);

void android_main(android_app* state)
{
    // Android may start the replacement NativeActivity before the previous
    // native worker has finalized Python. Keep the entire runtime lifetime
    // (including its destructor) on one owner at a time.
    static std::mutex nativeLifetime;
    const std::lock_guard<std::mutex> lifetime(nativeLifetime);
    // The same declarations and byte buffer are consumed by the desktop client.
    const TPacketGCPhase outgoing{GC::PHASE, sizeof(TPacketGCPhase), 5};
    RingBuffer stream(2);
    stream.Write(&outgoing, 2);
    const bool fragmented = !stream.HasBytes(sizeof(outgoing));
    stream.Write(reinterpret_cast<const unsigned char*>(&outgoing) + 2, sizeof(outgoing) - 2);
    TPacketGCPhase incoming{};
    const bool ok = fragmented && stream.Read(&incoming, sizeof(incoming)) &&
        incoming.header == outgoing.header && incoming.length == outgoing.length &&
        incoming.phase == outgoing.phase && stream.ReadableBytes() == 0;
    __android_log_print(ok ? ANDROID_LOG_INFO : ANDROID_LOG_ERROR, "M2Portable",
        "shared core: %s; phase=%zu; ping=%zu; pack-header=%zu; pack-entry=%zu",
        ok ? "PASS" : "FAIL", sizeof(TPacketGCPhase), sizeof(TPacketGCPing),
        sizeof(m2::assets::PackFileHeader), sizeof(m2::assets::PackFileEntry));
    const char* directory = state->activity->internalDataPath;
    if (directory) {
        const std::string path = std::string(directory) + "/shared-core.json";
        if (FILE* file = std::fopen(path.c_str(), "w")) {
            std::fprintf(file,
                "{\"shared_core\":%s,\"phase_bytes\":%zu,\"pack_entry_bytes\":%zu,\"gameplay_ready\":false}\n",
                ok ? "true" : "false", sizeof(TPacketGCPhase), sizeof(m2::assets::PackFileEntry));
            std::fclose(file);
        }
    }
    if (!ok) return;
    PythonRuntime python;
    python.Initialize(state->activity);
    m2_graphics_demo_main(state);
}
