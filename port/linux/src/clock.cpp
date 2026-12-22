// clock.cpp - 70 Hz retrace emulation and recorded-timeline replay.
#include "host.h"

#include <cinttypes>
#include <cstdio>
#include <ctime>
#include <vector>

namespace {

constexpr int64_t kPeriodNs = 1000000000 / 70;

uint64_t g_frames = 0;
int64_t g_deadline = 0;
std::vector<uint32_t> g_replay;

int64_t nowNs() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * INT64_C(1000000000) + ts.tv_nsec;
}

void loadReplay(const char* path) {
    std::FILE* file = std::fopen(path, "r");
    if (!file) fatal("cannot open timeline '%s'", path);
    char line[256];
    while (std::fgets(line, sizeof line, file)) {
        uint64_t frame;
        uint32_t modpos;
        if (line[0] == '#') continue;
        if (std::sscanf(line, "%" SCNu64 " %*u %" SCNu32, &frame, &modpos) != 2 ||
            frame != g_replay.size() + 1)
            fatal("'%s' is not a contiguous timeline", path);
        g_replay.push_back(modpos);
    }
    std::fclose(file);
    if (g_replay.empty()) fatal("'%s' is empty", path);
}

} // namespace

void clockInit() {
    if (g_options.replayPath) loadReplay(g_options.replayPath);
    g_deadline = nowNs();
}

uint64_t frameCounter() { return g_frames; }

bool replayModPos(uint32_t* modpos) {
    if (g_replay.empty() || g_frames == 0) return false;
    const size_t last = g_replay.size() - 1;
    *modpos = g_replay[g_frames - 1 < last ? g_frames - 1 : last];
    return true;
}

void waitRetrace() {
    videoPumpEvents();
    if (videoPaused()) {
        audioSetPaused(true);
        while (videoPaused()) {
            timespec nap{0, 5000000};
            nanosleep(&nap, nullptr);
            videoPumpEvents();
        }
        audioSetPaused(false);
        g_deadline = nowNs();
    }

    // Late frames do not skip ticks: the counter catches up one call at a
    // time, exactly as the Windows timer does.
    g_deadline += kPeriodNs;
    if (!g_options.fast) {
        const timespec until{time_t(g_deadline / 1000000000), long(g_deadline % 1000000000)};
        while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &until, nullptr) != 0) {}
    }
    ++g_frames;
}
