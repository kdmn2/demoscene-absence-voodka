# Native Linux build of VOODKA.
#
# This is a standalone project beside the Windows one: it assembles the same
# scene, geometry and tracker NASM sources as ELF64 and links them to a small
# SDL3 host in src/. Nothing under engine/ or demo/ is forked for Linux.
cmake_minimum_required(VERSION 3.24)
project(voodka_linux LANGUAGES CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    message(FATAL_ERROR "This build targets x86-64 Linux: the demo core is x64 assembly.")
endif()
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_ASM_NASM_OBJECT_FORMAT elf64)
enable_language(ASM_NASM)
find_package(SDL3 3.2 REQUIRED CONFIG)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The shared assembly keeps pointer tables in read-only sections, which a
# position-independent executable could only load with text relocations. Some
# files also lack .note.GNU-stack; none of them needs an executable stack.
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-fno-pie>)
add_link_options(-no-pie -Wl,-z,noexecstack)

get_filename_component(PORT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
get_filename_component(REPO "${PORT}/.." ABSOLUTE)
set(GEN "${CMAKE_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${GEN}")

# ---- original data ----------------------------------------------------------
# The DOS manifest and the files on disk disagree about upper/lower case, so
# stage the data under the exact names the manifest uses.
set(LINKER_DIR "${REPO}/demoscene-absence-voodka-master/CODE/LINKER")
set(MANIFEST "${LINKER_DIR}/VODKA.TXT")
set(DANE "${CMAKE_BINARY_DIR}/dane")
set(MUSIC "${REPO}/music/amnezja2.mod")
include(cmake/StageDane.cmake)
voodka_stage_dane("${MANIFEST}" "${LINKER_DIR}/DANE" "${DANE}" DANE_INPUTS)

set(ASSET_IDS "${GEN}/vodka_asset_ids.inc")
# Called in-process: run as a script, it fails before CMake 4 for want of a policy.
include("${PORT}/tools/vodka_pack/vodka_asset_ids.cmake")
voodka_generate_asset_ids("${MANIFEST}" "${DANE}" "${ASSET_IDS}" _ids_ok _ids_error)
if(NOT _ids_ok)
    message(FATAL_ERROR "Cannot generate VODKA asset IDs: ${_ids_error}")
endif()

add_executable(vodka_pack "${PORT}/tools/vodka_pack/vodka_pack.cpp")
add_executable(sin_tables "${PORT}/tools/vodka_pack/sin_tables.cpp")

set(ARCHIVE "${GEN}/vodka.dat")
add_custom_command(OUTPUT "${ARCHIVE}"
    COMMAND vodka_pack "${MANIFEST}" "${DANE}" "${ARCHIVE}" > "${GEN}/vodka_pack.log"
    DEPENDS vodka_pack "${MANIFEST}" ${DANE_INPUTS}
    COMMENT "Packing vodka.dat" VERBATIM)

set(SIN_TABLES "${GEN}/sin_tables.asm")
add_custom_command(OUTPUT "${SIN_TABLES}"
    COMMAND sin_tables
    WORKING_DIRECTORY "${GEN}"
    DEPENDS sin_tables
    COMMENT "Generating sine tables" VERBATIM)

# ---- shared assembly core ---------------------------------------------------
set(DEMO "${PORT}/demo/voodka")
set(ENGINE "${PORT}/engine/core")
set(CORE_ASM
    ${DEMO}/application/demo_scene_orchestrator.asm
    ${DEMO}/compatibility/arena_contract.asm
    ${DEMO}/compatibility/bridge_services.asm
    ${DEMO}/compatibility/demo_runtime_state.asm
    ${DEMO}/compatibility/eos_dispatch.asm
    ${DEMO}/compatibility/voodka_legacy_geometry_state.asm
    ${DEMO}/compatibility/voodka_legacy_rotation_adapter.asm
    ${DEMO}/compatibility/voodka_legacy_sort_adapter.asm
    ${DEMO}/compatibility/voodka_legacy_sort_setup_adapter.asm
    ${DEMO}/compatibility/voodka_mesh_normals_adapter.asm
    ${DEMO}/content/object_loader.asm
    ${DEMO}/content/object_normals.asm
    ${DEMO}/scenes/p1/eye_glass_scene.asm
    ${DEMO}/scenes/p2/camera_path.asm
    ${DEMO}/scenes/p2/temple_city_scene.asm
    ${DEMO}/scenes/p2/temple_city_world_state.asm
    ${DEMO}/scenes/p3/tunnel_table_generator.asm
    ${DEMO}/scenes/p3/tunnel_wiggles_scene.asm
    ${DEMO}/scenes/p4/processor_showcase_scene.asm
    ${DEMO}/scenes/p4/textured_triangle_rasterizer.asm
    ${DEMO}/scenes/p5/torus_village_scene.asm
    ${DEMO}/scenes/p6/bump_mapped_face_scene.asm
    ${DEMO}/scenes/p7/palette_blend.asm
    ${DEMO}/scenes/p7/water_ripple_scene.asm
    ${DEMO}/scenes/p8/red_lamp_scene.asm
    ${DEMO}/scenes/shared_vr/engine_math_compat.asm
    ${DEMO}/scenes/shared_vr/exact_scene_callbacks.asm
    ${DEMO}/scenes/shared_vr/object_rasterizer.asm
    ${DEMO}/scenes/shared_vr/vr_compatibility_state.asm
    ${DEMO}/scenes/shared_vr/vr_object_prepare.asm
    ${DEMO}/scenes/shared_vr/vr_project_vertices.asm
    ${DEMO}/scenes/shared_vr/vr_visibility_compat.asm
    ${DEMO}/scenes/shared_vr/vr_world_render_loop.asm
    ${DEMO}/scenes/shared_vr/world_profile.asm
    ${DEMO}/scenes/shared_water/water_state.asm
    ${ENGINE}/math/camera_matrix_q15.asm
    ${ENGINE}/math/cpu_dispatch.asm
    ${ENGINE}/math/fixed_rotation_q15.asm
    ${ENGINE}/math/rotation_q15.asm
    ${ENGINE}/math/sqrt3_u32.asm
    ${ENGINE}/math/stable_depth_sort_q15.asm
    ${ENGINE}/math/stable_radix_sort_u32.asm
    ${ENGINE}/math/vertex_normals_q15.asm
    ${ENGINE}/math/visibility_q15.asm
    ${ENGINE}/math/xyz_transform_q15.asm
    ${ENGINE}/render/software_sprite_blit.asm
    ${ENGINE}/render/texture_triangle_rasterizer.asm
    ${SIN_TABLES})
set(AUDIO_ASM
    ${ENGINE}/audio/audio_runtime_storage.asm
    ${ENGINE}/audio/module_parser.asm
    ${ENGINE}/audio/module_validate.asm
    ${ENGINE}/audio/pcm_mixer.asm
    ${ENGINE}/audio/tracker_effects.asm
    ${ENGINE}/audio/tracker_event_decoder.asm
    ${ENGINE}/audio/tracker_sequencer.asm)

file(GLOB_RECURSE CORE_INCLUDES CONFIGURE_DEPENDS
    ${DEMO}/*.inc ${DEMO}/*.def ${DEMO}/*.rgb6 ${DEMO}/*_table.asm ${ENGINE}/*.inc)
set_source_files_properties(${CORE_ASM} ${AUDIO_ASM} PROPERTIES
    OBJECT_DEPENDS "${CORE_INCLUDES};${ASSET_IDS}")

add_library(voodka_core STATIC ${CORE_ASM} ${AUDIO_ASM})
file(GLOB SCENE_DIRS LIST_DIRECTORIES true ${DEMO}/scenes/*)
target_include_directories(voodka_core PRIVATE
    "${GEN}" ${SCENE_DIRS}
    ${DEMO}/compatibility ${DEMO}/content ${DEMO}/content/palettes
    ${DEMO}/reference ${DEMO}/render ${DEMO}/render/shared_raster ${DEMO}/timeline
    ${ENGINE} ${ENGINE}/audio ${ENGINE}/math ${ENGINE}/memory
    ${ENGINE}/render ${ENGINE}/water
    ${PORT}/engine/contracts)

# The assembly uses the Microsoft calling convention and the C++ renderer does
# not. Every function they share gets an "ms_" name on the assembly side, and
# src/abi_bridge.cpp connects the two; see there.
file(STRINGS src/abi_bridge_names.inc BRIDGED REGEX "^FROM_ASM")
list(TRANSFORM BRIDGED REPLACE "^FROM_ASM\\((.*)\\)$" "\\1")
list(APPEND BRIDGED
    vk_tm_face vk_p1_draw_triangle vk_p3_draw_triangle vk_p4_draw_triangle vk_p8_draw_triangle
    vk_get_palette voodka_indexed_sprite_blit_v1 voodka_indexed_sprite_backend_v1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS src/abi_bridge_names.inc)
list(TRANSFORM BRIDGED REPLACE "(.+)" "-D\\1=ms_\\1" OUTPUT_VARIABLE BRIDGE_FLAGS)
target_compile_options(voodka_core PRIVATE ${BRIDGE_FLAGS})

# ---- shared Enhanced renderer -----------------------------------------------
set(REFERENCE "${DEMO}/reference")
set(ENHANCED_SOURCES
    ${PORT}/platform/aa_post_filter.cpp
    ${PORT}/platform/enhanced_contract_validation.cpp
    ${PORT}/platform/enhanced_filter_dispatch.cpp
    ${PORT}/platform/enhanced_frame_budget.cpp
    ${PORT}/platform/enhanced_generated_mip_builder.cpp
    ${PORT}/platform/enhanced_generated_mip_cache.cpp
    ${PORT}/platform/enhanced_lighting_contract.cpp
    ${PORT}/platform/enhanced_palette_quantizer.cpp
    ${PORT}/platform/enhanced_perspective_math.cpp
    ${PORT}/platform/enhanced_renderer.cpp
    ${PORT}/platform/enhanced_renderer_avx2.cpp
    ${PORT}/platform/enhanced_scene_frame_contract.cpp
    ${PORT}/platform/enhanced_shadow_map.cpp
    ${PORT}/platform/enhanced_tile_executor.cpp
    ${PORT}/platform/render_resource_adapter.cpp
    ${PORT}/platform/water_renderer.cpp
    ${REFERENCE}/projected_scene_profile.cpp
    ${REFERENCE}/scene_geometry_policy.cpp
    ${REFERENCE}/scene_indexed_compatibility_profile.cpp
    ${REFERENCE}/scene_lighting_profiles.cpp
    ${REFERENCE}/scene_mesh_plan.cpp
    ${REFERENCE}/scene_pass_plan.cpp
    ${REFERENCE}/water_scene_profiles.cpp
    ${REFERENCE}/water_scene_submit.cpp
    ${ENGINE}/render/ambient_occlusion.cpp
    ${ENGINE}/render/area_light_math.cpp
    ${ENGINE}/render/environment_lighting.cpp
    ${ENGINE}/render/geometry_pipeline.cpp
    ${ENGINE}/render/lighting_math.cpp
    ${ENGINE}/render/quality_controller.cpp
    ${ENGINE}/render/screen_roll_lighting_history.cpp
    ${ENGINE}/render/software_sprite_blend_avx2.cpp
    ${ENGINE}/render/software_sprite_blend_sse2.cpp
    ${ENGINE}/render/software_sprite_compositor.cpp
    ${ENGINE}/render/software_sprite_mip_cache.cpp
    ${ENGINE}/render/sprite_color_q16.cpp
    ${ENGINE}/render/sprite_validation.cpp
    ${ENGINE}/render/surface_mapping_math.cpp
    ${ENGINE}/render/temporal_lighting.cpp
    ${ENGINE}/render/triangle_bvh.cpp
    ${ENGINE}/water/water_caustics.cpp
    ${ENGINE}/water/water_reflection.cpp
    ${ENGINE}/water/water_sampler.cpp
    ${ENGINE}/water/water_shading.cpp
    ${ENGINE}/water/water_underwater.cpp)
# Only called after a CPU check.
set_source_files_properties(
    ${PORT}/platform/enhanced_renderer_avx2.cpp ${ENGINE}/render/software_sprite_blend_avx2.cpp
    PROPERTIES COMPILE_OPTIONS "-mavx2")

find_package(Threads REQUIRED)
add_library(voodka_enhanced_config INTERFACE)
target_include_directories(voodka_enhanced_config INTERFACE
    ${PORT}/platform ${REFERENCE} ${ENGINE} ${ENGINE}/memory ${ENGINE}/render ${ENGINE}/water
    ${DEMO}/compatibility ${DEMO}/render ${DEMO}/timeline)
# The renderer does not compile without its benchmarking hooks; the Windows
# reference program enables them too.
target_compile_definitions(voodka_enhanced_config INTERFACE
    VOODKA_REFERENCE_BUILD=1 VOODKA_ENHANCED_RENDERER_BENCHMARKING=1)
target_link_libraries(voodka_enhanced_config INTERFACE Threads::Threads)
# MSVC idioms in the shared sources. Contracting to fused multiply-add would
# also give other results than the Windows build.
set(ENHANCED_FLAGS -ffp-contract=off "-D__declspec(x)=__attribute__((x))" -include cstdint)

add_library(voodka_enhanced STATIC ${ENHANCED_SOURCES})
target_include_directories(voodka_enhanced PRIVATE compat)
target_compile_options(voodka_enhanced PRIVATE ${ENHANCED_FLAGS})
target_link_libraries(voodka_enhanced PUBLIC voodka_enhanced_config)

# ---- the program ------------------------------------------------------------
configure_file(src/assets.asm.in "${GEN}/assets.asm" @ONLY)
set_source_files_properties("${GEN}/assets.asm" PROPERTIES
    OBJECT_DEPENDS "${ARCHIVE};${MUSIC}")

add_library(voodka_host STATIC
    src/abi_bridge.cpp src/audio.cpp src/clock.cpp src/enhanced.cpp src/services.cpp src/settings.cpp src/video.cpp "${GEN}/assets.asm")
target_include_directories(voodka_host PUBLIC src "${DEMO}/timeline" "${ENGINE}/audio")
target_compile_options(voodka_host PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>)
target_link_libraries(voodka_host PUBLIC voodka_core voodka_enhanced SDL3::SDL3)
# These call each other, so the archives are cyclic.
target_link_libraries(voodka_core PUBLIC voodka_host)
target_link_libraries(voodka_enhanced PUBLIC voodka_host)

add_executable(voodka src/main.cpp)
target_compile_options(voodka PRIVATE -Wall -Wextra)
target_link_libraries(voodka PRIVATE voodka_host)

include(GNUInstallDirs)
install(TARGETS voodka RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# ---- tests ------------------------------------------------------------------
enable_testing()
add_executable(audio_golden tests/audio_golden.cpp)
target_link_libraries(audio_golden PRIVATE voodka_host)
add_test(NAME audio.golden COMMAND audio_golden)

# Upstream's own tests of the Enhanced renderer. They need its test hooks, so it
# is compiled a second time.
option(VOODKA_UPSTREAM_TESTS "Also build the Windows port's Enhanced renderer tests" OFF)
if(VOODKA_UPSTREAM_TESTS)
set(VALIDATE "${PORT}/tools/validate")
add_library(voodka_enhanced_testing STATIC
    ${ENHANCED_SOURCES} ${ENGINE}/render/software_sprite_blit.asm)
target_include_directories(voodka_enhanced_testing PUBLIC
    src compat $<TARGET_PROPERTY:voodka_enhanced_config,INTERFACE_INCLUDE_DIRECTORIES>
    ${DEMO}/scenes/p3 ${DEMO}/scenes/p4 ${DEMO}/scenes/p8)
target_compile_definitions(voodka_enhanced_testing PUBLIC
    $<$<COMPILE_LANGUAGE:CXX>:VOODKA_ENHANCED_RENDERER_TESTING>)
target_compile_options(voodka_enhanced_testing PUBLIC
    "$<$<COMPILE_LANGUAGE:CXX>:${ENHANCED_FLAGS}>"
    "$<$<COMPILE_LANGUAGE:ASM_NASM>:${BRIDGE_FLAGS}>")
target_link_libraries(voodka_enhanced_testing PUBLIC Threads::Threads)

function(upstream_test target)
    add_executable(${target} ${ARGN} tests/upstream_bridge.cpp)
    target_link_libraries(${target} PRIVATE voodka_enhanced_testing)
endfunction()

upstream_test(enhanced_renderer_selftest
    ${VALIDATE}/enhanced_renderer_selftest.cpp
    ${VALIDATE}/enhanced_renderer_sampling_selftest.cpp
    ${VALIDATE}/enhanced_renderer_scene_adapter_selftest.cpp
    ${VALIDATE}/enhanced_renderer_scene_depth_selftest.cpp
    ${VALIDATE}/enhanced_renderer_sprite_selftest.cpp
    ${VALIDATE}/enhanced_renderer_test_support.cpp
    ${DEMO}/scenes/shared_vr/world_profile.asm
    ${VALIDATE}/scene_exact_replay_kernel_test_support.asm)
target_compile_definitions(enhanced_renderer_selftest PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:VOODKA_TEST_KERNELS>
    "$<$<COMPILE_LANGUAGE:CXX>:VOODKA_P2_TORUS_FIXTURE_PATH=\"${LINKER_DIR}/DANE/TORUS.V3D\">")
# One test takes the address of a temporary, which MSVC allows.
set_source_files_properties(${VALIDATE}/enhanced_renderer_scene_depth_selftest.cpp
    PROPERTIES COMPILE_OPTIONS "-fpermissive;-w")
# The scene callbacks call stand-ins for the kernels, which in turn may call the
# real kernels under test_ names.
set(TEST_KERNELS p3_exact_face_kernel p8_exact_face_kernel vk_processorek_nevosolek_draw_triangle)
list(TRANSFORM TEST_KERNELS REPLACE "(.+)" "-D\\1=ms_\\1")
add_library(test_callbacks OBJECT
    ${DEMO}/scenes/shared_vr/exact_scene_callbacks.asm)
target_include_directories(test_callbacks PRIVATE ${ENGINE}/render)
target_compile_options(test_callbacks PRIVATE ${BRIDGE_FLAGS} ${TEST_KERNELS})
target_link_libraries(enhanced_renderer_selftest PRIVATE test_callbacks)
set(TEST_ONLY_KERNELS test_vk_tm_face test_p3_exact_face_kernel test_p8_exact_draw_triangle
    test_vk_processorek_nevosolek_draw_triangle)
list(TRANSFORM TEST_ONLY_KERNELS REPLACE "(.+)" "-D\\1=ms_\\1")
set_source_files_properties(${VALIDATE}/scene_exact_replay_kernel_test_support.asm
    PROPERTIES COMPILE_OPTIONS "${TEST_ONLY_KERNELS}")
upstream_test(aa_geometry_selftest ${VALIDATE}/aa_geometry_selftest.cpp)
upstream_test(aa_post_filter_selftest ${VALIDATE}/aa_post_filter_selftest.cpp)
upstream_test(water_surface_command_selftest ${VALIDATE}/water_surface_command_selftest.cpp)
upstream_test(enhanced_lighting_contract_selftest
    ${VALIDATE}/enhanced_lighting_contract_selftest.cpp)

add_test(NAME upstream.enhanced_serial COMMAND enhanced_renderer_selftest --serial)
add_test(NAME upstream.enhanced_parallel COMMAND enhanced_renderer_selftest --parallel)
add_test(NAME upstream.antialiasing COMMAND aa_geometry_selftest)
add_test(NAME upstream.post_filter COMMAND aa_post_filter_selftest)
add_test(NAME upstream.lighting_contract COMMAND enhanced_lighting_contract_selftest)
add_test(NAME upstream.water COMMAND water_surface_command_selftest)
add_test(NAME upstream.water_captures COMMAND water_surface_command_selftest --captures)
add_test(NAME upstream.water_routing COMMAND water_surface_command_selftest --routing)
add_test(NAME upstream.water_fault COMMAND water_surface_command_selftest --fault)
endif()

find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME archive.original
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_archive.py"
                "${ARCHIVE}" "${REPO}/reference/release/abc_voda/VOODKA.EXE")
    foreach(_scene p1 p2 p3 p4 p5 p6 p7 p8)
        add_test(NAME frames.${_scene}
            COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_frames.py"
                    $<TARGET_FILE:voodka> "${REPO}/reference/captures/renderer-contract-baseline"
                    ${_scene})
    endforeach()
    add_test(NAME enhanced.scenes
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_enhanced.py"
                $<TARGET_FILE:voodka>)
    add_test(NAME demo.full_run
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_full_run.py"
                $<TARGET_FILE:voodka>)
    # Recordings are too big for a small /tmp.
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/tmp")
    set_tests_properties(
        frames.p1 frames.p2 frames.p3 frames.p4 frames.p5 frames.p6 frames.p7 frames.p8
        enhanced.scenes demo.full_run
        PROPERTIES ENVIRONMENT "TMPDIR=${CMAKE_BINARY_DIR}/tmp")
endif()
