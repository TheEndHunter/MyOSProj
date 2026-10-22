#pragma once
#include <TypeDefs.h>

// Public freestanding CRT API used by bootloader and kernel. Use standard
// C signatures to avoid conflicts with compiler-provided declarations.
extern "C" {
    int CDECL atexit(void (CDECL* func)(void));
    void CDECL exit(int status);
    void CDECL SetPlatformExitHandler(void (CDECL* handler)(int));
    int CDECL GetExitCode(void);

    int CDECL _CRT_INIT(void);
    void CDECL _CRT_TERM(void);

    int CDECL CRT_Initialize(void);
    void CDECL CRT_Terminate(void);
}

// MSVC-compatible init helpers
extern "C" {
    typedef void (CDECL* CRT_PVFV)(void);
    typedef int (CDECL* CRT_PIFV)(void);

    void CDECL _initterm(CRT_PVFV* start, CRT_PVFV* end);
    int CDECL _initterm_e(CRT_PIFV* start, CRT_PIFV* end);
}

// Macro to place objects into a specific section so they are picked up by
// the CRT init/term iterators. Works for MSVC and GCC/Clang.
#if defined(_MSC_VER)
#define CRT_ALLOCATE(section) __declspec(allocate(section))
#elif defined(__GNUC__)
#define CRT_ALLOCATE(section) __attribute__((section(section)))
#else
#define CRT_ALLOCATE(section)
#endif

// Prevent accidental definition of anchors in other TUs. Only CRT_Stubs.cpp
// may define the anchor arrays and the guard symbol.
#if defined(CRT_ANCHORS_DEFINE) && !defined(CRT_STUBS_TU)
#error "CRT_ANCHORS_DEFINE may only be defined in CRT_Stubs.cpp (define CRT_STUBS_TU there)"
#endif

// Extern declarations for section anchor arrays so other modules can reference
// them without defining them. These are defined in CRT_Stubs.cpp.
extern "C" {
    extern void (CDECL* __xc_a[])(void);
    extern void (CDECL* __xc_z[])(void);
    extern CRT_PIFV __xi_a[];
    extern CRT_PIFV __xi_z[];
    extern void (CDECL* __xp_a[])(void);
    extern void (CDECL* __xp_z[])(void);
    extern void (CDECL* __xt_a[])(void);
    extern void (CDECL* __xt_z[])(void);

    extern unsigned int __CRT_ANCHORS_DEFINED;
}

#if defined(_MSC_VER)
// Force-link the TU that defines this custom CRT's anchors. This does not make
// the linker infer that a custom kernel entry point invokes CRT_Initialize.
#if defined(_M_IX86)
#pragma comment(linker, "/include:___CRT_ANCHORS_DEFINED")
#else
#pragma comment(linker, "/include:__CRT_ANCHORS_DEFINED")
#endif

// Also force-link this CRT's section anchors and its sentinel.
#if defined(_M_IX86)
#pragma comment(linker, "/include:___xc_a")
#pragma comment(linker, "/include:___xc_z")
#pragma comment(linker, "/include:___xi_a")
#pragma comment(linker, "/include:___xi_z")
#pragma comment(linker, "/include:___xp_a")
#pragma comment(linker, "/include:___xp_z")
#pragma comment(linker, "/include:___xt_a")
#pragma comment(linker, "/include:___xt_z")
#pragma comment(linker, "/include:___CRT_STUBS_SENTINEL")
#else
#pragma comment(linker, "/include:__xc_a")
#pragma comment(linker, "/include:__xc_z")
#pragma comment(linker, "/include:__xi_a")
#pragma comment(linker, "/include:__xi_z")
#pragma comment(linker, "/include:__xp_a")
#pragma comment(linker, "/include:__xp_z")
#pragma comment(linker, "/include:__xt_a")
#pragma comment(linker, "/include:__xt_z")
#pragma comment(linker, "/include:CRT_STUBS_SENTINEL")
#endif
#endif

// Notes:
// - Only one TU (LibKernel/CRT/CRT_Stubs.cpp) should define the anchor
//   arrays and the guard symbol. Other TUs should include this header to
//   reference them.
// - Use `CRT_ALLOCATE(".CRT$XCU")` to place constructor pointers into the
//   proper MSVC subsection.
