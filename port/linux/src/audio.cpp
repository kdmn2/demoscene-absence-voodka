// audio.cpp - plays the demo's own NASM tracker/mixer through SDL.
//
// The song position is the demo's clock, so it has to follow what is audible
// rather than what has been mixed: see audiblePosition().
#include "host.h"

#include "engine_audio_contract.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <vector>

namespace {

constexpr uint32_t kRate = 44100;
constexpr uint32_t kChannels = 14;
constexpr uint32_t kTicksPerChunk = 4;

#pragma pack(push, 1)
struct TickState {                      // one channel for one tracker tick
    uint8_t voice[36];
    uint32_t tickFrames;
    uint8_t mixerVolume;
};
#pragma pack(pop)
static_assert(sizeof(TickState) == 41);

struct Storage {                        // filled by engine_audio_storage_prepare
    const uint8_t* module;
    uint32_t moduleSize, stateFrames, totalFrames, maxTickFrames;
    uint32_t orderCount, rowsPerLoop, scratchFrames;
    const uint32_t* tickStarts;
    const uint32_t* modposByTick;
    const uint32_t* tickTimesMs;
    TickState* states;
    int16_t* ringSamples;
    void* ringMarkers;
    TickState* producerStates;
    int16_t* producerPcm;
    void* producerHistory;
};
static_assert(sizeof(Storage) == 112);

struct alignas(16) Tracker { uint8_t opaque[1184]; };

VK_ASM uint32_t engine_audio_storage_prepare(const EngineAudioModuleView*,
                                             const EngineAudioConfig*, Storage*);
VK_ASM uint32_t asm_audio_live_init(const uint8_t*, uint32_t, Tracker*);
VK_ASM uint32_t asm_audio_live_next(Tracker*, TickState*);
VK_ASM uint32_t asm_audio_mix_tick_states_continuous(
    const uint8_t*, uint32_t, const TickState*, uint32_t, int16_t*, uint32_t, void*);

Storage g_storage;
Tracker g_tracker;
uint32_t g_nextTick = 0;
std::vector<int16_t> g_mixed;           // interleaved output of the last chunk
size_t g_mixedUsed = 0;

SDL_AudioStream* g_stream = nullptr;
uint64_t g_startFrame = 0;              // song frame at the entry point
uint32_t g_deviceFrames = 0;            // device buffer, in song frames

// Written by the audio thread, read by the demo thread.
std::mutex g_clockMutex;
uint64_t g_submitted = 0;               // song frames handed over before the last pull
uint64_t g_pullNs = 0;
uint64_t g_lastAudible = 0;

// Without a device the position is wall-clock time minus pauses.
uint64_t g_silentStartNs = 0;
uint64_t g_pausedAtNs = 0;

uint64_t framesFromNs(uint64_t ns) { return ns * kRate / SDL_NS_PER_SECOND; }

void mixChunk() {
    const uint32_t ticks = std::min(kTicksPerChunk, g_storage.stateFrames - g_nextTick);
    for (uint32_t i = 0; i < ticks; ++i)
        if (asm_audio_live_next(&g_tracker, g_storage.producerStates + i * kChannels) != 1)
            fatal("tracker stopped at tick %u", g_nextTick + i);
    g_mixed.resize(size_t(ticks) * g_storage.maxTickFrames * 2);
    const uint32_t frames = asm_audio_mix_tick_states_continuous(
        g_storage.module, g_storage.moduleSize, g_storage.producerStates, ticks,
        g_mixed.data(), uint32_t(g_mixed.size() / 2), g_storage.producerHistory);
    if (frames != g_storage.tickStarts[g_nextTick + ticks] - g_storage.tickStarts[g_nextTick])
        fatal("mixer failed at tick %u", g_nextTick);
    g_mixed.resize(size_t(frames) * 2);
    g_mixedUsed = 0;
    g_nextTick += ticks;
}

void SDLCALL onAudio(void*, SDL_AudioStream* stream, int additional, int) {
    static std::vector<int16_t> buffer;
    const uint32_t frames = uint32_t(additional) / 4;
    if (frames == 0) return;
    {
        std::lock_guard<std::mutex> lock(g_clockMutex);
        static uint64_t total = g_startFrame;
        g_submitted = total;
        g_pullNs = SDL_GetTicksNS();
        total += frames;
    }
    buffer.resize(size_t(frames) * 2);
    audioRender(buffer.data(), frames);
    SDL_PutAudioStreamData(stream, buffer.data(), int(frames * 4));
}

// SDL pulls one device buffer ahead of the speaker. Interpolating from the last
// pull keeps the position smooth between pulls, which can be 20+ ms apart.
uint64_t audiblePosition() {
    std::lock_guard<std::mutex> lock(g_clockMutex);
    if (g_pullNs == 0) return g_startFrame;
    const uint64_t elapsed =
        std::min<uint64_t>(framesFromNs(SDL_GetTicksNS() - g_pullNs), g_deviceFrames);
    const uint64_t ahead = g_submitted + elapsed;
    const uint64_t position =
        ahead > g_startFrame + g_deviceFrames ? ahead - g_deviceFrames : g_startFrame;
    g_lastAudible = std::max(g_lastAudible, position);
    return g_lastAudible;
}

uint64_t songPosition() {
    if (g_options.fast) return g_startFrame + frameCounter() * kRate / 70;
    if (g_stream) return audiblePosition();
    if (g_silentStartNs == 0) return g_startFrame;
    const uint64_t now = g_pausedAtNs ? g_pausedAtNs : SDL_GetTicksNS();
    return g_startFrame + framesFromNs(now - g_silentStartNs);
}

void seekTick(uint32_t tick) {
    tick = std::min(tick, g_storage.stateFrames - 1);
    X87Precision53 precision;
    if (asm_audio_live_init(g_storage.module, g_storage.moduleSize, &g_tracker) != 0)
        fatal("tracker initialization failed");
    for (uint32_t i = 0; i < tick; ++i) asm_audio_live_next(&g_tracker, g_storage.producerStates);
    std::memset(g_storage.producerHistory, 0, 224);
    g_nextTick = tick;
    g_mixed.clear();
    g_mixedUsed = 0;
    g_startFrame = g_storage.tickStarts[tick];
}

} // namespace

void audioInit() {
    EngineAudioModuleView view{};
    view.struct_size = sizeof view;
    view.abi_version = ENGINE_AUDIO_ABI_VERSION;
    view.data = voodka_module;
    view.byte_size = uint32_t(voodka_module_end - voodka_module);
    EngineAudioConfig config{};
    config.struct_size = sizeof config;
    config.abi_version = ENGINE_AUDIO_ABI_VERSION;
    config.profile_id = ENGINE_AUDIO_PROFILE_FT2_14CH_44100_S16_STEREO;

    X87Precision53 precision;
    if (const uint32_t status = engine_audio_storage_prepare(&view, &config, &g_storage))
        fatal("soundtrack preparation failed (%u)", status);
    seekTick(0);
}

uint32_t audioTotalFrames() { return g_storage.totalFrames; }

void audioSeekModPos(uint32_t modpos) {
    const uint32_t* begin = g_storage.modposByTick;
    seekTick(uint32_t(std::lower_bound(begin, begin + g_storage.stateFrames, modpos) - begin));
}

void audioSeekMs(uint32_t ms) {
    const uint32_t* begin = g_storage.tickStarts;
    const uint32_t frame = uint32_t(uint64_t(ms) * kRate / 1000);
    seekTick(uint32_t(std::lower_bound(begin, begin + g_storage.stateFrames, frame) - begin));
}

void audioRender(int16_t* out, uint32_t frames) {
    X87Precision53 precision;
    size_t wanted = size_t(frames) * 2;
    while (wanted > 0) {
        if (g_mixedUsed == g_mixed.size()) {
            if (g_nextTick >= g_storage.stateFrames) {
                std::memset(out, 0, wanted * sizeof *out);
                return;
            }
            mixChunk();
        }
        const size_t count = std::min(wanted, g_mixed.size() - g_mixedUsed);
        std::memcpy(out, g_mixed.data() + g_mixedUsed, count * sizeof *out);
        g_mixedUsed += count;
        out += count;
        wanted -= count;
    }
}

void audioStart() {
    if (g_options.fast) return;
    if (!g_options.noAudio) {
        const SDL_AudioSpec spec{SDL_AUDIO_S16LE, 2, int(kRate)};
        if (SDL_InitSubSystem(SDL_INIT_AUDIO))
            g_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec,
                                                 onAudio, nullptr);
        if (g_stream) {
            SDL_AudioSpec device{};
            int samples = 0;
            if (SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(g_stream), &device, &samples) &&
                device.freq > 0)
                g_deviceFrames = uint32_t(uint64_t(samples) * kRate / uint32_t(device.freq));
            if (SDL_ResumeAudioStreamDevice(g_stream)) return;
            SDL_DestroyAudioStream(g_stream);
            g_stream = nullptr;
        }
        SDL_Log("no audio output, continuing silently: %s", SDL_GetError());
    }
    g_silentStartNs = SDL_GetTicksNS();
}

void audioSetPaused(bool paused) {
    if (g_stream) {
        if (paused) {
            SDL_PauseAudioStreamDevice(g_stream);
        } else {
            // The buffer already queued plays first; restart interpolation there.
            {
                std::lock_guard<std::mutex> lock(g_clockMutex);
                if (g_pullNs) g_pullNs = SDL_GetTicksNS();
            }
            SDL_ResumeAudioStreamDevice(g_stream);
        }
    } else if (g_silentStartNs) {
        const uint64_t now = SDL_GetTicksNS();
        if (paused) {
            g_pausedAtNs = now;
        } else if (g_pausedAtNs) {
            g_silentStartNs += now - g_pausedAtNs;
            g_pausedAtNs = 0;
        }
    }
}

void audioShutdown() {
    SDL_DestroyAudioStream(g_stream);
    g_stream = nullptr;
}

uint32_t audioModPos() {
    const uint32_t* begin = g_storage.tickStarts;
    const uint64_t position = songPosition();
    const uint32_t* next = std::upper_bound(begin, begin + g_storage.stateFrames, position,
        [](uint64_t value, uint32_t start) { return value < start; });
    return g_storage.modposByTick[next == begin ? 0 : next - begin - 1];
}
