// abi_bridge.h - calls between the assembly (Microsoft x64 convention) and the
// shared C++ renderer (System V convention).
//
// CMake assembles the shared sources with the name of every function that
// crosses the boundary prefixed "ms_". The assembly thus calls ms_NAME, which
// FROM_ASM forwards to the C++ NAME, and C++ calls NAME, which TO_ASM forwards
// to the assembly's ms_NAME.
#pragma once

#include "host.h"

template <auto Function> struct FromAsm;
template <class R, class... A, R (*Function)(A...)> struct FromAsm<Function> {
    __attribute__((ms_abi, force_align_arg_pointer)) static R call(A... args) {
        return Function(args...);
    }
};

// The symbol has to be a plain C name, which a template member cannot have, so
// ms_NAME is a jump through a pointer to the generated function.
#define FROM_ASM(name)                                                        \
    extern "C" { extern void* const bridge_##name;                            \
    void* const bridge_##name = reinterpret_cast<void*>(&FromAsm<&name>::call); } \
    asm(".pushsection .text\n.globl ms_" #name "\nms_" #name ":\n"           \
        "    jmp *bridge_" #name "(%rip)\n.popsection");

#define TO_ASM(result, name, parameters, arguments)                             \
    VK_ASM result ms_##name parameters;                                        \
    extern "C" result name parameters {                                        \
        X87Precision53 precision;           /* may run on a worker thread */   \
        return ms_##name arguments;                                            \
    }

#define TRIANGLE_KERNEL(name)                                                  \
    TO_ASM(void, name, (VoodkaRenderWorkerContext* worker,                     \
                        const VoodkaRenderTriangle* triangle,                  \
                        const VoodkaRenderMaterial* material),                 \
           (worker, triangle, material))
