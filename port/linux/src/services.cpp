// services.cpp - the functions the NASM demo core imports from its platform.
#include "host.h"

#include <SDL3/SDL.h>
#include <sys/mman.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>

namespace {

// The first 256 KiB hold the VGA overlays; see demo_memory_contract.h.
constexpr uint32_t kReservedPrefix = 0x40000;
constexpr uint32_t kFramebufferOffset = 0x20000;

uint8_t* g_arena = nullptr;
uint32_t g_cursor = kReservedPrefix;
uint32_t g_archiveOffset = 0;
uint32_t g_lastModPos = 0;

uint32_t allocate(uint32_t bytes) {
    const uint64_t rounded = (uint64_t(bytes) + 15) & ~UINT64_C(15);
    if (g_cursor + rounded > kArenaBytes) fatal("demo arena exhausted");
    const uint32_t offset = g_cursor;
    g_cursor += uint32_t(rounded);
    return offset;                      // fresh anonymous pages are already zero
}

} // namespace

uint8_t* arenaInit() {
    void* memory = mmap(nullptr, kArenaBytes, PROT_READ | PROT_WRITE,
                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (memory == MAP_FAILED) fatal("cannot map the demo arena");
    g_arena = static_cast<uint8_t*>(memory);
    const size_t bytes = size_t(voodka_archive_end - voodka_archive);
    g_archiveOffset = allocate(uint32_t(bytes));
    std::memcpy(g_arena + g_archiveOffset, voodka_archive, bytes);
    return g_arena;
}

const uint8_t* framebuffer() { return g_arena + kFramebufferOffset; }
uint32_t lastModPos() { return g_lastModPos; }

void quit(int status) {
    audioShutdown();
    videoShutdown();
    SDL_Quit();
    std::exit(status);
}

void fatal(const char* format, ...) {
    va_list args;
    va_start(args, format);
    std::fputs("voodka: ", stderr);
    std::vfprintf(stderr, format, args);
    std::fputc('\n', stderr);
    va_end(args);
    std::_Exit(1);                      // may be on the audio thread
}

// ---- memory and files -------------------------------------------------------
VK_EXPORT uint8_t* asm_arena_base() { return g_arena; }
VK_EXPORT uint32_t asm_arena_alloc(uint32_t bytes) { return allocate(bytes); }
VK_EXPORT void asm_arena_free(uint32_t) {}

VK_EXPORT uint32_t vk_load_internal_file(const char* name) {
    // The packer writes "vodka.dat" and the demo opens "voodka.dat".
    if (name && (!strcasecmp(name, "voodka.dat") || !strcasecmp(name, "vodka.dat")))
        return g_archiveOffset;
    fatal("unknown internal file '%s'", name ? name : "(null)");
}

// ---- time and music ---------------------------------------------------------
VK_EXPORT uint64_t vk_wait_vbl() {         // retraces since the previous call
    static uint64_t previous = 0;
    waitRetrace();
    const uint64_t now = frameCounter();
    const uint64_t delta = now - previous;
    previous = now;
    return delta;
}

VK_EXPORT uint32_t vk_get_modpos() {
    if (!replayModPos(&g_lastModPos)) g_lastModPos = audioModPos();
    return g_lastModPos;
}

// The host starts and stops the soundtrack around the whole demo.
VK_EXPORT int vk_audio_play() { return 0; }
VK_EXPORT int vk_audio_stop() { return 0; }
VK_EXPORT void vk_audio_clear() {}
VK_EXPORT void vk_audio_set_pattern(int) {}

// ---- scene selection and input ----------------------------------------------
VK_EXPORT int vk_get_entry_scene() { return g_options.scene; }

// Only the P8 scene asks, once, for the DOS key map. The Windows host releases
// every key as soon as it is pressed, so the snapshot is always empty.
VK_EXPORT void vk_key_map_copy(uint8_t* destination) { std::memset(destination, 0, 128); }

// ---- Windows-side profiler hooks --------------------------------------------
extern "C" { uint32_t perf_scene_id; }
VK_EXPORT void vk_perf_stamp_begin(uint32_t) {}
VK_EXPORT void vk_perf_stamp_end(uint32_t, uint32_t) {}
VK_EXPORT void vk_perf_report() {}
