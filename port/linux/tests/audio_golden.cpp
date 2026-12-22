// Streams the whole soundtrack through the host in uneven pieces and compares
// it with the hash frozen by the Windows port (golden/audio_native_golden.txt).
#include "host.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>

Options g_options;

int main() {
    audioInit();
    uint64_t hash = UINT64_C(14695981039346656037);
    uint32_t left = audioTotalFrames(), piece = 1;
    const uint32_t total = left;
    int16_t buffer[4096 * 2];
    while (left) {
        const uint32_t frames = std::min(left, piece);
        audioRender(buffer, frames);
        const auto* bytes = reinterpret_cast<const uint8_t*>(buffer);
        for (size_t i = 0; i < size_t(frames) * 4; ++i)
            hash = (hash ^ bytes[i]) * UINT64_C(1099511628211);
        left -= frames;
        piece = piece * 7 % 4093 + 1;
    }
    std::printf("frames=%" PRIu32 " fnv1a64=%016" PRIX64 "\n", total, hash);
    return total == 11613525 && hash == UINT64_C(0x18C7451650A7C772) ? 0 : 1;
}
