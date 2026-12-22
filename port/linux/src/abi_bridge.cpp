// abi_bridge.cpp - every function shared by the assembly and the C++ renderer.
#include "abi_bridge.h"

#include "enhanced_renderer.h"
#include "software_sprite_compositor.h"
#include "texture_triangle_rasterizer.h"
#include "water_scene_submit.h"

extern "C" {
uint32_t vk_submit_legacy_indexed_sprite_v1(const VoodkaLegacyIndexedSpriteV1*);
uint32_t vk_submit_legacy_indexed_span_batch_v1(const VoodkaLegacyIndexedSpanBatchV1*);
uint32_t vk_capture_legacy_indexed_overlay_source_v1(const uint8_t*, uint32_t);
uint32_t vk_capture_legacy_indexed_reveal_mask_v1(const uint8_t*, uint32_t);
}

#include "abi_bridge_names.inc"

TRIANGLE_KERNEL(vk_tm_face)
TRIANGLE_KERNEL(vk_p1_draw_triangle)
TRIANGLE_KERNEL(vk_p3_draw_triangle)
TRIANGLE_KERNEL(vk_p4_draw_triangle)
TRIANGLE_KERNEL(vk_p8_draw_triangle)
TO_ASM(void, vk_get_palette, (uint8_t* out), (out))
TO_ASM(uint32_t, voodka_indexed_sprite_blit_v1, (const VoodkaLegacyIndexedSpriteV1* command),
       (command))
TO_ASM(uint32_t, voodka_indexed_sprite_backend_v1, (), ())
