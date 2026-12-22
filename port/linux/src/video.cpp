// video.cpp - indexed 320x200 presentation, window events and frame recording.
#include "host.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace {

SDL_Window* g_window = nullptr;
SDL_Renderer* g_renderer = nullptr;
SDL_Texture* g_texture = nullptr;
bool g_paused = false;

uint8_t g_palette[kPaletteBytes];       // 6-bit VGA DAC values

std::FILE* g_frames = nullptr;
std::FILE* g_meta = nullptr;

void draw() {
    SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
    SDL_RenderClear(g_renderer);
    SDL_RenderTexture(g_renderer, g_texture, nullptr, nullptr);
    SDL_RenderPresent(g_renderer);
}

std::FILE* createIn(const char* directory, const char* name) {
    const std::string path = std::string(directory) + "/" + name;
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) fatal("cannot create '%s'", path.c_str());
    return file;
}

void write(std::FILE* file, const void* data, size_t bytes) {
    if (std::fwrite(data, 1, bytes, file) != bytes) fatal("frame recording failed (disk full?)");
}

// Same files as the Windows recorder, so frames2img and friends read both.
void record() {
    const uint32_t modpos = lastModPos();
    if (modpos > g_options.recordThrough) quit(0);
    if (modpos < g_options.recordFrom) return;
    write(g_frames, framebuffer(), kFrameBytes);
    write(g_frames, g_palette, kPaletteBytes);
    const uint64_t frame = frameCounter();
    write(g_meta, &frame, sizeof frame);
    write(g_meta, &modpos, sizeof modpos);
}

} // namespace

void videoInit() {
    if (g_options.recordDir) {
        if (!SDL_CreateDirectory(g_options.recordDir))
            fatal("cannot create '%s': %s", g_options.recordDir, SDL_GetError());
        g_frames = createIn(g_options.recordDir, "frames.raw");
        g_meta = createIn(g_options.recordDir, "frames.meta");
        const uint32_t version = 2;
        write(g_meta, "VPMD", 4);
        write(g_meta, &version, 4);
    }
    if (g_options.headless) return;

    SDL_SetAppMetadata("VOODKA", "1.0", "voodka");
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) fatal("no display: %s", SDL_GetError());
    // Mode 13h pixels were taller than wide on a 4:3 monitor.
    const int height = g_options.aspect43 ? 240 : kHeight;
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (g_options.fullscreen) flags |= SDL_WINDOW_FULLSCREEN;
    if (!SDL_CreateWindowAndRenderer("VOODKA - Absence, 1996", kWidth * 4, height * 4, flags,
                                     &g_window, &g_renderer))
        fatal("cannot open a window: %s", SDL_GetError());
    // The 70 Hz retrace clock paces the demo; waiting for the monitor as well
    // would add up both delays.
    SDL_SetRenderVSync(g_renderer, 0);
    SDL_SetRenderLogicalPresentation(g_renderer, kWidth, height,
        g_options.aspect43 ? SDL_LOGICAL_PRESENTATION_LETTERBOX
                           : SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
    g_texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_XRGB8888,
                                  SDL_TEXTUREACCESS_STREAMING, kWidth, kHeight);
    if (!g_texture) fatal("cannot create the screen texture: %s", SDL_GetError());
    SDL_SetTextureScaleMode(g_texture, SDL_SCALEMODE_NEAREST);
    SDL_HideCursor();
}

void videoShutdown() {
    if (g_frames && (std::fclose(g_frames) != 0 || std::fclose(g_meta) != 0))
        std::fputs("voodka: frame recording is incomplete\n", stderr);
    g_frames = g_meta = nullptr;
    SDL_DestroyTexture(g_texture);
    SDL_DestroyRenderer(g_renderer);
    SDL_DestroyWindow(g_window);
    g_texture = nullptr;
    g_renderer = nullptr;
    g_window = nullptr;
}

bool videoPaused() { return g_paused; }

void videoPumpEvents() {
    if (!g_window) return;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) quit(0);
        if (event.type == SDL_EVENT_WINDOW_EXPOSED && g_paused) draw();
        if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat) continue;
        const bool alt = event.key.mod & SDL_KMOD_ALT;
        if (event.key.key == SDLK_ESCAPE) quit(0);
        if (event.key.key == SDLK_SPACE) g_paused = !g_paused;
        if (event.key.key == SDLK_F || event.key.key == SDLK_F11 ||
            (event.key.key == SDLK_RETURN && alt))
            SDL_SetWindowFullscreen(
                g_window, !(SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN));
    }
}

void videoPresent() {
    if (g_frames) record();
    if (!g_window) return;
    videoPumpEvents();

    uint32_t colors[256];
    for (int i = 0; i < 256; ++i) {
        const auto widen = [](uint32_t dac) { return (dac * 255 + 31) / 63; };
        colors[i] = 0xff000000u | widen(g_palette[i * 3]) << 16 |
                    widen(g_palette[i * 3 + 1]) << 8 | widen(g_palette[i * 3 + 2]);
    }
    void* pixels;
    int pitch;
    if (SDL_LockTexture(g_texture, nullptr, &pixels, &pitch)) {
        const uint8_t* source = framebuffer();
        for (int y = 0; y < kHeight; ++y) {
            auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(pixels) + y * pitch);
            for (int x = 0; x < kWidth; ++x) row[x] = colors[*source++];
        }
        SDL_UnlockTexture(g_texture);
    }
    draw();
}

// ---- called by bridge_services.asm ------------------------------------------
VK_EXPORT void vk_renderer_set_palette_impl(const uint8_t* r, const uint8_t* g, const uint8_t* b) {
    for (int i = 0; i < 256; ++i) {
        g_palette[i * 3] = r[i] & 63;
        g_palette[i * 3 + 1] = g[i] & 63;
        g_palette[i * 3 + 2] = b[i] & 63;
    }
}
VK_EXPORT void vk_renderer_get_palette_impl(uint8_t* out) {
    std::memcpy(out, g_palette, kPaletteBytes);
}
VK_EXPORT void vk_renderer_present_frame_impl() { videoPresent(); }
