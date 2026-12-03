#pragma once
#include <TypeDefs.h>

// Public freestanding CRT API used by bootloader and kernel. Use standard
// C signatures to avoid conflicts with compiler-provided declarations.
extern "C" {
    int CDECL atexit(void (CDECL* func)(void));
    [[noreturn]] void CDECL exit(int status);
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

// Select the executable format independently of the compiler.
// PE support here specifically targets the Microsoft C++ ABI.
#if defined(__ELF__)
#define CRT_FORMAT_ELF 1
#elif defined(_WIN32) && defined(_MSC_VER)
#define CRT_FORMAT_PE 1
#else
#error "Unsupported CRT target: use ELF or Microsoft-ABI PE/COFF"
#endif

// Macro to place objects into a specific section so they are picked up by
// the CRT init/term iterators. Works for MSVC and GCC/Clang.
#if defined(CRT_FORMAT_PE)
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
#if defined(CRT_FORMAT_PE)
extern "C" {
    extern void (CDECL* __xc_a[])(void);
    extern void (CDECL* __xc_z[])(void);
    extern CRT_PIFV __xi_a[];
    extern CRT_PIFV __xi_z[];
    extern void (CDECL* __xp_a[])(void);
    extern void (CDECL* __xp_z[])(void);
    extern void (CDECL* __xt_a[])(void);
    extern void (CDECL* __xt_z[])(void);

}
#else
extern "C" {
    extern CRT_PVFV __preinit_array_start[], __preinit_array_end[];
    extern CRT_PVFV __init_array_start[], __init_array_end[];
    extern CRT_PVFV __fini_array_start[], __fini_array_end[];
}
#endif
extern "C" {
    extern unsigned int __CRT_ANCHORS_DEFINED;
    void CRT_STUBS_SENTINEL(void);
}

#if defined(CRT_FORMAT_PE)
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
#pragma comment(linker, "/include:_CRT_STUBS_SENTINEL")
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
// - PE: CRT_ALLOCATE(".CRT$XCU") for explicit constructor entries.
// - ELF: compiler-generated .init_array or explicit .init_array entries.
// - Runtime lifecycle and atexit access must be externally serialized.
