// enhanced.h - the optional Enhanced renderer.
#pragma once

#include <cstdint>

enum class AntiAliasing { None, Coverage4, Adaptive, Ssaa2, Ssaa4 };

struct EnhancedOptions {
    bool enabled = false;               // false = the original look
    AntiAliasing aa = AntiAliasing::Ssaa2;
    bool fxaa = false;
    bool nearest = false;               // unfiltered textures
    bool lighting = false;
    bool fixedQuality = false;          // never lower the scale to keep up
    uint32_t workers = 0;               // 0 = one per CPU, up to 8
};

void enhancedInit();
// The frame to show as 320x200 RGBA, or null to show the indexed one.
const uint8_t* enhancedFrame(const uint8_t* indexed, const uint8_t* palette);
