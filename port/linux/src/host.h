// host.h - the Linux host behind the shared NASM demo core.
#pragma once

#include "enhanced.h"

#include <cstddef>
#include <cstdint>

// The core is written for the Microsoft x64 calling convention.
// VK_ASM declares a function implemented in assembly; VK_EXPORT defines one the
// assembly calls. Exports realign the stack themselves because not every shared
// call site does (P8's vk_key_map_copy call is 8 bytes off), which only matters
// once the callee is compiled code.
#define VK_ASM extern "C" __attribute__((ms_abi))
#define VK_EXPORT extern "C" __attribute__((ms_abi, force_align_arg_pointer))

constexpr int kWidth = 320;
constexpr int kHeight = 200;
constexpr size_t kFrameBytes = size_t(kWidth) * kHeight;
constexpr size_t kPaletteBytes = 768;

struct Options {
    int scene = 0;                      // 0 = the whole demo, else 1..8
    int64_t startModPos = -1;
    int64_t startMs = -1;
    bool fullscreen = false;
    bool aspect43 = false;
    bool noAudio = false;
    bool fast = false;                  // unpaced; the frame counter is the clock
    bool headless = false;              // no window
    EnhancedOptions enhanced;
    const char* recordDir = nullptr;
    const char* replayPath = nullptr;   // per-retrace ModPos trace
    uint32_t recordFrom = 0;            // ModPos window, inclusive
    uint32_t recordThrough = UINT32_MAX;
};
extern Options g_options;

// The original ran x87 code with whatever precision Windows gives the port:
// 53 bits. Linux threads start at 64, which changes low-order results.
class X87Precision53 {
public:
    X87Precision53() {
        asm volatile("fnstcw %0" : "=m"(saved_));
        const uint16_t wanted = 0x027f;
        asm volatile("fldcw %0" : : "m"(wanted));
    }
    ~X87Precision53() { asm volatile("fldcw %0" : : "m"(saved_)); }
    X87Precision53(const X87Precision53&) = delete;
    X87Precision53& operator=(const X87Precision53&) = delete;

private:
    uint16_t saved_;
};

// ---- embedded data ----------------------------------------------------------
extern "C" const uint8_t voodka_archive[], voodka_archive_end[];
extern "C" const uint8_t voodka_module[], voodka_module_end[];

// ---- services.cpp -----------------------------------------------------------
constexpr uint64_t kArenaBytes = 64u << 20;
uint8_t* arenaInit();                   // maps the arena and loads the archive
const uint8_t* framebuffer();
uint32_t lastModPos();                  // most recent value handed to the demo
[[noreturn]] void quit(int status);     // orderly exit, callable from any depth
[[noreturn]] void fatal(const char* format, ...) __attribute__((format(printf, 1, 2)));

// ---- clock.cpp --------------------------------------------------------------
void clockInit();                       // also loads --timeline-replay
void waitRetrace();
uint64_t frameCounter();
bool replayModPos(uint32_t* modpos);

// ---- audio.cpp --------------------------------------------------------------
void audioInit();                       // prepares the tracker; no device yet
void audioSeekModPos(uint32_t modpos);
void audioSeekMs(uint32_t ms);
void audioStart();
void audioSetPaused(bool paused);
void audioShutdown();
uint32_t audioModPos();
uint32_t audioTotalFrames();
// Produces the next sample-continuous stereo frames; silence after the end.
void audioRender(int16_t* out, uint32_t frames);

// ---- settings.cpp -----------------------------------------------------------
void settingsLoad();                    // what --gui saved last time, if anything
void settingsScreen();                  // edits g_options; may not return: quits on Esc

// ---- video.cpp --------------------------------------------------------------
void videoInit();
void videoShutdown();
void videoPumpEvents();                 // may not return: quits on Esc/close
bool videoPaused();
void videoPresent();
