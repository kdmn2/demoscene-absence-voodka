// main.cpp - command line and startup.
#include "host.h"
#include "scene_catalog.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

Options g_options;

VK_ASM int DemoStart32(void* arena, uint64_t bytes);
VK_ASM int vk_simd_init(int request);   // 0 = pick the best backend

namespace {

void usage(std::FILE* out) {
    std::fputs(
        "VOODKA by Absence (1996), native Linux port\n\n"
        "usage: voodka [options]\n"
        "  --gui                  choose the settings on a screen first\n"
        "  --fullscreen           start in fullscreen\n"
        "  --aspect               4:3 picture, as on a CRT (default: square pixels)\n"
        "  --no-audio             run without sound (also VOODKA_NOAUDIO=1)\n"
        "  --scene NAME|1-8       play one scene\n"
        "  --modpos N             start the music at order<<8|row\n"
        "  --ms N                 start the music at N milliseconds\n"
        "  --help                 show this text\n\n"
        "renderer:\n"
        "  --renderer NAME        exact (the original look, default) or enhanced\n"
        "  --aa MODE              none, coverage4, adaptive, ssaa2 (default) or ssaa4\n"
        "  --post-aa MODE         none (default) or fxaa\n"
        "  --texture-filter MODE  bilinear (default) or nearest\n"
        "  --lighting             experimental lighting; changes the look\n"
        "  --fixed-quality        never lower the resolution to keep up\n"
        "  --workers N            render threads, 1-8 (default: one per CPU)\n\n"
        "keys: Esc quits, Space pauses, F or F11 toggles fullscreen\n\n"
        "development:\n"
        "  --record DIR           write frames.raw and frames.meta (plus frames.rgba\n"
        "                         with the Enhanced renderer)\n"
        "  --record-from N        first ModPos to record\n"
        "  --record-through N     last ModPos to record, then exit\n"
        "  --fast                 run unpaced and silent, 70 frames per song second\n"
        "  --headless             no window (implies --fast)\n"
        "  --timeline-replay FILE take ModPos from a recorded trace (implies --fast)\n\n"
        "scenes:\n", out);
    for (const auto& scene : vk::kSceneCatalog)
        std::fprintf(out, "  %d  %s\n", int(scene.id), scene.token);
}

[[noreturn]] void badUsage(const char* message, const char* what) {
    std::fprintf(stderr, "voodka: %s '%s' (try --help)\n", message, what);
    std::exit(2);
}

uint32_t number(const char* text) {
    char* end;
    const unsigned long value = std::strtoul(text, &end, 0);
    if (end == text || *end || text[0] == '-' || value > 0x7fffffff)
        badUsage("not a valid number:", text);
    return uint32_t(value);
}

int sceneNumber(const char* text) {
    for (const auto& scene : vk::kSceneCatalog)
        if (!std::strcmp(text, scene.token) ||
            (text[0] == '0' + int(scene.id) && text[1] == '\0'))
            return int(scene.id);
    badUsage("no such scene:", text);
}

template <class T> struct Choice { const char* name; T value; };
template <class T, size_t N>
T choose(const char* text, const Choice<T> (&choices)[N]) {
    for (const auto& choice : choices)
        if (!std::strcmp(text, choice.name)) return choice.value;
    badUsage("unknown value", text);
}

// Returns whether to show the settings screen.
bool parse(int argc, char** argv) {
    bool gui = false;
    for (int i = 1; i < argc; ++i) gui |= !std::strcmp(argv[i], "--gui");
    if (gui) settingsLoad();            // first, so that other options override it
    EnhancedOptions& enhanced = g_options.enhanced;
    const char* needsEnhanced = nullptr;
    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];
        const auto is = [&](const char* name) { return !std::strcmp(arg, name); };
        const auto value = [&] {
            if (++i >= argc) badUsage("missing value for", arg);
            return argv[i];
        };
        if (is("--help") || is("-h")) { usage(stdout); std::exit(0); }
        else if (is("--gui")) continue;
        else if (is("--fullscreen")) g_options.fullscreen = true;
        else if (is("--aspect")) g_options.aspect43 = true;
        else if (is("--no-audio")) g_options.noAudio = true;
        else if (is("--scene")) g_options.scene = sceneNumber(value());
        else if (is("--modpos")) g_options.startModPos = number(value());
        else if (is("--ms")) g_options.startMs = number(value());
        else if (is("--renderer"))
            enhanced.enabled = choose<bool>(value(), {{"exact", false}, {"enhanced", true}});
        else if (is("--aa")) {
            needsEnhanced = arg;
            enhanced.aa = choose<AntiAliasing>(value(), {
                {"none", AntiAliasing::None}, {"coverage4", AntiAliasing::Coverage4},
                {"adaptive", AntiAliasing::Adaptive}, {"ssaa2", AntiAliasing::Ssaa2},
                {"ssaa4", AntiAliasing::Ssaa4}});
        } else if (is("--post-aa")) {
            needsEnhanced = arg;
            enhanced.fxaa = choose<bool>(value(), {{"none", false}, {"fxaa", true}});
        } else if (is("--texture-filter")) {
            needsEnhanced = arg;
            enhanced.nearest = choose<bool>(value(), {{"bilinear", false}, {"nearest", true}});
        } else if (is("--lighting")) {
            needsEnhanced = arg;
            enhanced.lighting = true;
        } else if (is("--fixed-quality")) {
            needsEnhanced = arg;
            enhanced.fixedQuality = true;
        } else if (is("--workers")) {
            needsEnhanced = arg;
            enhanced.workers = number(value());
            if (enhanced.workers < 1 || enhanced.workers > 8) badUsage("not 1 to 8:", argv[i]);
        }
        else if (is("--record")) g_options.recordDir = value();
        else if (is("--record-from")) g_options.recordFrom = number(value());
        else if (is("--record-through")) g_options.recordThrough = number(value());
        else if (is("--fast")) g_options.fast = true;
        else if (is("--headless")) g_options.headless = g_options.fast = true;
        else if (is("--timeline-replay")) {
            g_options.replayPath = value();
            g_options.fast = true;
        }
        else badUsage("unknown option", arg);
    }
    if (gui && g_options.headless) badUsage("--headless has no window for", "--gui");
    if (needsEnhanced && !enhanced.enabled && !gui)
        badUsage("--renderer enhanced is required for", needsEnhanced);
    const char* silent = std::getenv("VOODKA_NOAUDIO");
    if (silent && *silent && std::strcmp(silent, "0")) g_options.noAudio = true;
    return gui;
}

} // namespace

int main(int argc, char** argv) {
    if (parse(argc, argv)) settingsScreen();

    uint8_t* arena = arenaInit();
    audioInit();
    if (g_options.startModPos >= 0) audioSeekModPos(uint32_t(g_options.startModPos));
    else if (g_options.startMs >= 0) audioSeekMs(uint32_t(g_options.startMs));
    else if (g_options.scene) audioSeekModPos(vk::kSceneCatalog[g_options.scene - 1].startModPos);

    videoInit();
    enhancedInit();
    if (vk_simd_init(0) < 0) fatal("CPU detection failed");
    clockInit();
    audioStart();
    {
        X87Precision53 precision;
        DemoStart32(arena, kArenaBytes);
    }
    quit(0);
}
