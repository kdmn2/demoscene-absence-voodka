// Windows.h - the few thread-timing calls that enhanced_tile_executor.cpp's
// diagnostics use, on top of POSIX clocks. Only the shared sources include it.
#pragma once

#include <cstdint>
#include <ctime>

using ULONG64 = uint64_t;
struct FILETIME { uint32_t dwLowDateTime, dwHighDateTime; };
union LARGE_INTEGER { int64_t QuadPart; };
union ULARGE_INTEGER {
    struct { uint32_t LowPart, HighPart; };
    uint64_t QuadPart;
};

inline uint64_t compatClockNs(clockid_t clock) {
    timespec now{};
    clock_gettime(clock, &now);
    return uint64_t(now.tv_sec) * 1000000000u + uint64_t(now.tv_nsec);
}

inline int GetCurrentThread() { return 0; }
inline bool GetThreadTimes(int, FILETIME*, FILETIME*, FILETIME* kernel, FILETIME* user) {
    const uint64_t ticks = compatClockNs(CLOCK_THREAD_CPUTIME_ID) / 100;
    *kernel = {};
    *user = {uint32_t(ticks), uint32_t(ticks >> 32)};
    return true;
}
inline bool QueryThreadCycleTime(int, ULONG64* cycles) {
    *cycles = compatClockNs(CLOCK_THREAD_CPUTIME_ID);   // nanoseconds, not cycles
    return true;
}
inline bool QueryPerformanceFrequency(LARGE_INTEGER* value) {
    value->QuadPart = 1000000000;
    return true;
}
inline bool QueryPerformanceCounter(LARGE_INTEGER* value) {
    value->QuadPart = int64_t(compatClockNs(CLOCK_MONOTONIC));
    return true;
}
