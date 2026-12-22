// settings.cpp - the --gui settings screen and the file it remembers them in.
#include "host.h"
#include "scene_catalog.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct Setting {
    const char* key;                    // name in the settings file
    const char* label;
    const char* help;                   // up to two lines of 38 characters
    std::vector<std::string> choices;
    int (*get)(const Options&);
    void (*set)(Options&, int);
    bool enhancedOnly = false;
};

std::vector<std::string> sceneChoices() {
    std::vector<std::string> names{"Whole demo"};
    for (const auto& scene : vk::kSceneCatalog)
        names.push_back(std::to_string(int(scene.id)) + " " + scene.token);
    return names;
}

const std::vector<Setting>& settings() {
    static const std::vector<Setting> all{
        {"scene", "Play", "The whole demo or a single scene.", sceneChoices(),
         [](const Options& o) { return o.scene; }, [](Options& o, int v) { o.scene = v; }},
        {"fullscreen", "Display", "F switches while the demo runs.", {"Window", "Fullscreen"},
         [](const Options& o) { return int(o.fullscreen); },
         [](Options& o, int v) { o.fullscreen = v; }},
        {"aspect", "Picture", "4:3 stretches the picture to the shape\nit had on a 1996 monitor.",
         {"Square pixels", "4:3"},
         [](const Options& o) { return int(o.aspect43); },
         [](Options& o, int v) { o.aspect43 = v; }},
        {"sound", "Sound", "Music on or off.", {"Off", "On"},
         [](const Options& o) { return int(!o.noAudio); },
         [](Options& o, int v) { o.noAudio = !v; }},
        {"renderer", "Renderer", "Original is the exact 1996 look.\nEnhanced smooths the 3D scenes.",
         {"Original", "Enhanced"},
         [](const Options& o) { return int(o.enhanced.enabled); },
         [](Options& o, int v) { o.enhanced.enabled = v; }},
        {"aa", "Antialiasing", "Smooths edges. 2x is the default,\n4x needs a very fast computer.",
         {"Off", "Coverage", "Adaptive", "Supersample 2x", "Supersample 4x"},
         [](const Options& o) { return int(o.enhanced.aa); },
         [](Options& o, int v) { o.enhanced.aa = AntiAliasing(v); }, true},
        {"fxaa", "Edge filter", "Extra edge smoothing after drawing.", {"Off", "FXAA"},
         [](const Options& o) { return int(o.enhanced.fxaa); },
         [](Options& o, int v) { o.enhanced.fxaa = v; }, true},
        {"textures", "Textures", "Smooth or blocky textures.", {"Smooth", "Blocky"},
         [](const Options& o) { return int(o.enhanced.nearest); },
         [](Options& o, int v) { o.enhanced.nearest = v; }, true},
        {"lighting", "Lighting", "Experimental. Has visible glitches in\nscenes 3 and 4.",
         {"Off", "Experimental"},
         [](const Options& o) { return int(o.enhanced.lighting); },
         [](Options& o, int v) { o.enhanced.lighting = v; }, true},
        {"quality", "Quality", "Automatic drops the quality for a\nmoment when the computer is too slow.",
         {"Automatic", "Always full"},
         [](const Options& o) { return int(o.enhanced.fixedQuality); },
         [](Options& o, int v) { o.enhanced.fixedQuality = v; }, true},
        {"threads", "Threads", "Automatic uses one per CPU, up to 8.",
         {"Automatic", "1", "2", "3", "4", "5", "6", "7", "8"},
         [](const Options& o) { return int(o.enhanced.workers); },
         [](Options& o, int v) { o.enhanced.workers = uint32_t(v); }, true},
    };
    return all;
}

std::string filePath() {
    char* folder = SDL_GetPrefPath(nullptr, "voodka");
    if (!folder) return {};
    const std::string path = std::string(folder) + "settings.ini";
    SDL_free(folder);
    return path;
}

void save() {
    const std::string path = filePath();
    std::FILE* file = path.empty() ? nullptr : std::fopen(path.c_str(), "w");
    bool saved = file;
    if (file) {
        for (const Setting& setting : settings())
            std::fprintf(file, "%s=%d\n", setting.key, setting.get(g_options));
        saved = std::fclose(file) == 0;
    }
    if (!saved) std::fprintf(stderr, "voodka: cannot save the settings in '%s'\n", path.c_str());
}

// ---- the screen, laid out on 320x200 with SDL's 8x8 font ----------------------
constexpr float kChar = 8, kRowTop = 28, kRowHeight = 10;
constexpr float kLeftArrow = 112, kValueLeft = 120, kRightArrow = 304, kButtonTop = 172;
constexpr const char* kButtons[] = {"Start", "Defaults", "Quit"};
constexpr float kButtonLeft[] = {24, 112, 232}, kButtonWidth[] = {64, 96, 64};
constexpr float kButtonHeight = 14;

SDL_Renderer* g_screen = nullptr;
int g_selected = 0;                     // a setting, then the buttons

int rowCount() { return int(settings().size()); }
bool usable(int item) {
    return item >= rowCount() || !settings()[item].enhancedOnly || g_options.enhanced.enabled;
}

void color(uint32_t rgb) {
    SDL_SetRenderDrawColor(g_screen, rgb >> 16, rgb >> 8 & 255, rgb & 255, 255);
}
void text(float x, float y, const std::string& line) {
    SDL_RenderDebugText(g_screen, x, y, line.c_str());
}
void bar(float x, float y, float width, float height) {
    const SDL_FRect area{x, y, width, height};
    SDL_RenderFillRect(g_screen, &area);
}

void drawScreen() {
    color(0x0c0a08);
    SDL_RenderClear(g_screen);
    color(0xff9a3c);
    text(8, 8, "VOODKA");
    color(0x9a8f84);
    text(64, 8, "Absence, 1996");
    bar(8, 20, 304, 1);

    for (int i = 0; i < rowCount(); ++i) {
        const Setting& setting = settings()[i];
        const float y = kRowTop + float(i) * kRowHeight;
        const bool selected = i == g_selected;
        if (selected) {
            color(0x4a2a10);
            bar(4, y - 1, 312, kRowHeight);
        }
        color(!usable(i) ? 0x5a534c : selected ? 0xffffff : 0xd8cfc6);
        text(8, y, setting.label);
        const std::string& value = setting.choices[setting.get(g_options)];
        text(kValueLeft + (kRightArrow - kValueLeft - float(value.size()) * kChar) / 2, y, value);
        if (usable(i)) {
            color(0xff9a3c);
            text(kLeftArrow, y, "<");
            text(kRightArrow, y, ">");
        }
    }

    color(0x9a8f84);
    if (g_selected < rowCount()) {
        const std::string help = settings()[g_selected].help;
        const size_t split = help.find('\n');
        text(8, 146, help.substr(0, split));
        if (split != std::string::npos) text(8, 156, help.substr(split + 1));
    }
    for (int i = 0; i < 3; ++i) {
        const bool selected = g_selected == rowCount() + i;
        color(selected ? 0xff9a3c : 0x3a2c20);
        bar(kButtonLeft[i], kButtonTop, kButtonWidth[i], kButtonHeight);
        color(selected ? 0x0c0a08 : 0xffffff);
        text(kButtonLeft[i] + (kButtonWidth[i] - float(std::strlen(kButtons[i])) * kChar) / 2,
             kButtonTop + 3, kButtons[i]);
    }
    color(0x6e655c);
    text(12, 190, "Arrows: change Enter: start Esc: quit");
    SDL_RenderPresent(g_screen);
}

void change(int item, int step) {
    if (item >= rowCount() || !usable(item)) return;
    const Setting& setting = settings()[item];
    const int count = int(setting.choices.size());
    setting.set(g_options, (setting.get(g_options) + step + count) % count);
}

void move(int step) {
    const int count = rowCount() + 3;
    do g_selected = (g_selected + step + count) % count;
    while (!usable(g_selected));
}

int itemAt(float x, float y) {
    for (int i = 0; i < 3; ++i)
        if (x >= kButtonLeft[i] && x < kButtonLeft[i] + kButtonWidth[i] && y >= kButtonTop &&
            y < kButtonTop + kButtonHeight)
            return rowCount() + i;
    const float row = (y - kRowTop + 1) / kRowHeight;
    if (x < 4 || x >= 316 || row < 0 || row >= float(rowCount()) || !usable(int(row))) return -1;
    return int(row);
}

enum class Outcome { Continue, Start, Quit };

Outcome press(int item) {
    switch (item - rowCount()) {
    case 1: {
        const Options defaults;
        for (const Setting& setting : settings()) setting.set(g_options, setting.get(defaults));
        return Outcome::Continue;
    }
    case 2: return Outcome::Quit;
    default: return Outcome::Start;
    }
}

Outcome handle(SDL_Event& event) {
    SDL_ConvertEventToRenderCoordinates(g_screen, &event);
    switch (event.type) {
    case SDL_EVENT_QUIT: return Outcome::Quit;
    case SDL_EVENT_KEY_DOWN:
        switch (event.key.key) {
        case SDLK_ESCAPE: return Outcome::Quit;
        case SDLK_UP: move(-1); break;
        case SDLK_DOWN: move(1); break;
        case SDLK_TAB: move(event.key.mod & SDL_KMOD_SHIFT ? -1 : 1); break;
        case SDLK_LEFT:
        case SDLK_RIGHT: {
            const int step = event.key.key == SDLK_LEFT ? -1 : 1;
            if (g_selected < rowCount()) change(g_selected, step);
            else g_selected = std::clamp(g_selected + step, rowCount(), rowCount() + 2);
            break;
        }
        case SDLK_SPACE:
            if (g_selected < rowCount()) { change(g_selected, 1); break; }
            [[fallthrough]];
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (!event.key.repeat) return press(g_selected);
            break;
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (const int item = itemAt(event.motion.x, event.motion.y); item >= 0) g_selected = item;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        const int item = itemAt(event.button.x, event.button.y);
        if (item < 0) break;
        g_selected = item;
        if (item >= rowCount()) return press(item);
        const bool back = event.button.button == SDL_BUTTON_RIGHT ||
            (event.button.x >= kLeftArrow - 4 && event.button.x < kValueLeft + 8);
        change(item, back ? -1 : 1);
        break;
    }
    }
    return Outcome::Continue;
}

} // namespace

void settingsLoad() {
    std::FILE* file = std::fopen(filePath().c_str(), "r");
    if (!file) return;                  // nothing saved yet
    char line[128], key[32];
    int value;
    while (std::fgets(line, sizeof line, file)) {
        if (std::sscanf(line, "%31[^=]=%d", key, &value) != 2) continue;
        for (const Setting& setting : settings())
            if (!std::strcmp(key, setting.key) && value >= 0 && value < int(setting.choices.size()))
                setting.set(g_options, value);
    }
    std::fclose(file);
}

void settingsScreen() {
    SDL_SetAppMetadata("VOODKA", "1.0", "voodka");
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) fatal("no display: %s", SDL_GetError());
    SDL_Window* window;
    if (!SDL_CreateWindowAndRenderer("VOODKA settings", kWidth * 3, kHeight * 3,
                                     SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY,
                                     &window, &g_screen))
        fatal("cannot open a window: %s", SDL_GetError());
    SDL_SetRenderLogicalPresentation(g_screen, kWidth, kHeight,
                                     SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);

    Outcome outcome = Outcome::Continue;
    while (outcome == Outcome::Continue) {
        drawScreen();
        SDL_Event event;
        if (!SDL_WaitEvent(&event)) fatal("lost the window: %s", SDL_GetError());
        do outcome = handle(event);
        while (outcome == Outcome::Continue && SDL_PollEvent(&event));
    }
    SDL_DestroyRenderer(g_screen);
    SDL_DestroyWindow(window);
    if (outcome == Outcome::Quit) {
        SDL_Quit();
        std::exit(0);
    }
    save();
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);   // not meant for the demo
}
