// upstream_bridge.cpp - abi_bridge.cpp for upstream's own renderer self-tests.
#include "abi_bridge.h"

#include "enhanced_renderer.h"
#include "software_sprite_compositor.h"

TO_ASM(uint32_t, voodka_indexed_sprite_blit_v1, (const VoodkaLegacyIndexedSpriteV1* command),
       (command))
TO_ASM(uint32_t, voodka_indexed_sprite_backend_v1, (), ())

#ifdef VOODKA_TEST_KERNELS
// The test replaces the kernels behind the scene callbacks with its own.
#include "texture_triangle_rasterizer.h"
#include "textured_triangle_raster_abi.h"

extern "C" {
void p3_exact_face_kernel(VoodkaRenderWorkerContext*, const VoodkaRenderTriangle*,
                          const VoodkaRenderMaterial*);
void p8_exact_face_kernel(VoodkaRenderWorkerContext*, const VoodkaRenderTriangle*,
                          const VoodkaRenderMaterial*);
void vk_processorek_nevosolek_draw_triangle(const DemoP4RasterTriangleArgsV1*);
}
FROM_ASM(vk_tm_face)
FROM_ASM(p3_exact_face_kernel)
FROM_ASM(p8_exact_face_kernel)
FROM_ASM(vk_processorek_nevosolek_draw_triangle)

TRIANGLE_KERNEL(vk_p1_draw_triangle)
TRIANGLE_KERNEL(vk_p3_draw_triangle)
TRIANGLE_KERNEL(vk_p4_draw_triangle)
TRIANGLE_KERNEL(vk_p8_draw_triangle)
TRIANGLE_KERNEL(test_vk_tm_face)
TRIANGLE_KERNEL(test_p3_exact_face_kernel)
TRIANGLE_KERNEL(test_p8_exact_draw_triangle)
TO_ASM(void, test_vk_processorek_nevosolek_draw_triangle,
       (const DemoP4RasterTriangleArgsV1* arguments), (arguments))
#endif
