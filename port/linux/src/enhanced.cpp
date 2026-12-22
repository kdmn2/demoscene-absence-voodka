// enhanced.cpp - sets up the shared Enhanced renderer and collects its frames.
#include "enhanced.h"
#include "host.h"

#include "enhanced_renderer.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>

extern "C" uint32_t vk_render_active_scene_id;

// The shared renderer logs through this; VOODKA_LOG=1 shows it.
namespace vk {
void logPrint(const char* format, ...) {
    static const bool enabled = std::getenv("VOODKA_LOG") != nullptr;
    if (!enabled) return;
    va_list args;
    va_start(args, format);
    std::vfprintf(stderr, format, args);
    va_end(args);
}
} // namespace vk

void enhancedInit() {
    const EnhancedOptions& chosen = g_options.enhanced;
    if (!chosen.enabled) return;        // unconfigured, every hook declines

    VoodkaEnhancedAAConfigV1 aa{
        sizeof aa, VK_ENHANCED_AA_CONFIG_VERSION_1, VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES | VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    uint32_t scale = 1;
    switch (chosen.aa) {
    case AntiAliasing::None: break;
    case AntiAliasing::Coverage4: aa.mode = VK_ENHANCED_AA_COVERAGE4; break;
    case AntiAliasing::Adaptive:
        aa.mode = VK_ENHANCED_AA_ADAPTIVE;
        aa.refinement_budget = 262144;
        break;
    case AntiAliasing::Ssaa2: scale = 2; break;
    case AntiAliasing::Ssaa4: scale = 4; break;
    }

    const VoodkaEnhancedRendererOptions renderer{
        VK_ENHANCED_RENDERER_TILED, scale, 1,
        chosen.nearest ? VK_ENHANCED_FILTER_NEAREST : VK_ENHANCED_FILTER_BILINEAR,
        chosen.workers,
        chosen.lighting ? VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT
                        : VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB};
    const VoodkaEnhancedPostFilterConfigV1 post{
        sizeof post, VK_ENHANCED_POST_FILTER_CONFIG_VERSION_1,
        chosen.fxaa ? VK_ENHANCED_POST_FILTER_FXAA : VK_ENHANCED_POST_FILTER_NONE, 0};
    const VoodkaWaterRuntimeConfigV1 water{
        VK_WATER_RUNTIME_CONFIG_V1_SIZE, VK_WATER_RUNTIME_CONFIG_VERSION_1,
        VK_WATER_RUNTIME_REFLECTION | VK_WATER_RUNTIME_CAUSTICS, 0, 0};

    bool ready = vk_enhanced_configure_aa_v1(&aa) && vk_enhanced_configure(&renderer) &&
        vk_enhanced_set_scene_input_mode_v1(VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) &&
        vk_enhanced_set_scene_transform_mode_v1(VK_ENHANCED_SCENE_TRANSFORM_MODE_SCENE_AWARE) &&
        vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) &&
        vk_enhanced_configure_post_filter_v1(&post) && vk_enhanced_configure_water_v1(&water);
    if (ready && chosen.lighting) {
        ready = vk_enhanced_set_scene_lighting_profile_v1(
            VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW);
        // Optional: without it P3 only loses its lighting history.
        if (ready) vk_enhanced_prepare_scene_v1(VK_RENDER_SCENE_P3);
    }

    // Drops to scale 1 while frames miss 60 Hz. It reacts to wall time, so
    // unpaced runs leave it off to stay reproducible. Values match Windows.
    if (ready && scale > 1 && !chosen.fixedQuality && !g_options.fast) {
        const VoodkaEnhancedQualityControllerSettingsV1 quality{
            sizeof quality, VK_ENHANCED_QUALITY_CONTROLLER_SETTINGS_VERSION_1,
            1000000000ull / 60, 16, 1, 8, 1100000,
            std::min(800000u, 1000000u / (scale * scale)),
            VK_ENHANCED_QUALITY_ACTION_LOWER_RASTER_SCALE, {0, 0}};
        ready = vk_enhanced_configure_quality_controller_v1(&quality);
    }
    if (!ready) fatal("the Enhanced renderer rejected its settings");
}

const uint8_t* enhancedFrame(const uint8_t* indexed, const uint8_t* palette) {
    if (!g_options.enhanced.enabled) return nullptr;
    vk_enhanced_prepare_present_frame_v1(indexed, kWidth, palette,
        vk_render_get_indexed_compatibility_profile_v1(vk_render_active_scene_id));
    VoodkaEnhancedRgbaFrameV1 frame{};
    if (!vk_enhanced_take_rgba_frame(&frame)) return nullptr;
    if (!frame.pixels || frame.width != kWidth || frame.height != kHeight ||
        frame.row_stride != kWidth * 4 || frame.format != VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB)
        fatal("the Enhanced renderer returned an unexpected frame");
    return frame.pixels;
}
