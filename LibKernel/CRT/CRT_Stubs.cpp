#include "CRT_Stubs.h"
// Mark this TU as the CRT stubs implementation so it may define anchors
#define CRT_STUBS_TU

// We implement explicit CRT init/term handling in this translation unit.
// Other modules should use CRT_ALLOCATE to place constructors/destructors
// into the proper sections.

// Minimal freestanding implementation of atexit/exit without using the
// C++ standard library (STL). Suitable for freestanding boot or kernel
// environments.

extern "C"
{
    void* CDECL memset(void* destination, int value, UINTN count)
    {
        volatile UINT8* bytes = static_cast<volatile UINT8*>(destination);
        for (UINTN index = 0; index < count; ++index)
        {
            bytes[index] = static_cast<UINT8>(value);
        }
        return destination;
    }

    // Platform exit handler can be registered by the bootloader to perform
    // environment-specific termination (reboot, halt, etc.).
    static void (CDECL* _platform_exit_handler)(int) = nullptr;

    // Simple fixed-capacity storage for registered handlers to avoid dynamic
    // allocations and any dependency on the C++ runtime.
    static const int __ATEXIT_MAX = 256;
    static void (CDECL* __atexit_handlers[256])(void) = { 0 };
    static int __atexit_count = 0;
    static int __exit_code = 0;
    static int __crt_state = 0;

    // Register a function to be called on exit. Returns 0 on success, non-zero on failure.
    int CDECL atexit(void (CDECL* func)(void))
    {
        if (func == nullptr)
        {
            return 1; // failure
        }
        if (__atexit_count >= __ATEXIT_MAX)
        {
            return 1; // capacity exhausted
        }
        __atexit_handlers[__atexit_count++] = func;
        return 0; // success
    }

    // Run registered handlers in reverse order (as required by the C runtime)
    static void __run_atexit_handlers()
    {
        while (__atexit_count > 0)
        {
            --__atexit_count;
            void (CDECL * fn)(void) = __atexit_handlers[__atexit_count];
            if (fn != nullptr)
            {
                fn();
            }
            __atexit_handlers[__atexit_count] = nullptr;
        }
    }

    // exit: store status, run handlers, call CRT termination, and invoke
    // platform exit if provided. In freestanding environments this function
    // should not attempt to return control to an OS; the platform handler
    // should perform system reset/shutdown. If none is provided, exit simply
    // returns after running handlers and CRT terminators.
    void CDECL exit(int status)
    {
        __exit_code = status;
        CRT_Terminate();

        if (_platform_exit_handler)
        {
            _platform_exit_handler(status);
        }

        // Otherwise, return to caller. Caller is expected to handle the stored
        // exit code appropriately in freestanding boot or kernel environments.
    }

    void CDECL SetPlatformExitHandler(void (CDECL* handler)(int))
    {
        _platform_exit_handler = handler;
    }

    int CDECL GetExitCode()
    {
        return __exit_code;
    }
}

// Convenience wrappers
extern "C" {
    int CDECL CRT_Initialize(void)
    {
        if (__crt_state == 2)
        {
            return 0;
        }
        if (__crt_state != 0)
        {
            return -1;
        }

        __crt_state = 1;
        const int status = _CRT_INIT();
        if (status != 0)
        {
            __crt_state = -1;
            return status;
        }

        __crt_state = 2;
        return 0;
    }

    void CDECL CRT_Terminate(void)
	{
        if (__crt_state != 2)
        {
            return;
        }

        __crt_state = 3;
        __run_atexit_handlers();
		_CRT_TERM();
	}
}

// Provide CRT initialization/termination arrays and functions here so that
// the same library that provides atexit/exit also supplies _CRT_INIT/_CRT_TERM.
#if defined(_MSC_VER)
// Define the sections for initializers and terminators
#pragma section(".CRT$XCA", long, read)
#pragma section(".CRT$XCZ", long, read)
#pragma section(".CRT$XIA", long, read)
#pragma section(".CRT$XIZ", long, read)
#pragma section(".CRT$XPA", long, read)
#pragma section(".CRT$XPZ", long, read)
#pragma section(".CRT$XTA", long, read)
#pragma section(".CRT$XTZ", long, read)

extern "C"
{
    // Define the anchor arrays in this TU only
#if defined(_MSC_VER)
    __declspec(allocate(".CRT$XCA")) CRT_PVFV __xc_a[] = { nullptr };
    __declspec(allocate(".CRT$XCZ")) CRT_PVFV __xc_z[] = { nullptr };
    __declspec(allocate(".CRT$XIA")) CRT_PIFV __xi_a[] = { nullptr };
    __declspec(allocate(".CRT$XIZ")) CRT_PIFV __xi_z[] = { nullptr };
    __declspec(allocate(".CRT$XPA")) CRT_PVFV __xp_a[] = { nullptr };
    __declspec(allocate(".CRT$XPZ")) CRT_PVFV __xp_z[] = { nullptr };
    __declspec(allocate(".CRT$XTA")) CRT_PVFV __xt_a[] = { nullptr };
    __declspec(allocate(".CRT$XTZ")) CRT_PVFV __xt_z[] = { nullptr };
#else
    __attribute__((weak)) CRT_PVFV __xc_a[] __attribute__((section(".CRT$XCA"))) = { nullptr };
    __attribute__((weak)) CRT_PVFV __xc_z[] __attribute__((section(".CRT$XCZ"))) = { nullptr };
    __attribute__((weak)) CRT_PIFV __xi_a[] __attribute__((section(".CRT$XIA"))) = { nullptr };
    __attribute__((weak)) CRT_PIFV __xi_z[] __attribute__((section(".CRT$XIZ"))) = { nullptr };
    __attribute__((weak)) CRT_PVFV __xp_a[] __attribute__((section(".CRT$XPA"))) = { nullptr };
    __attribute__((weak)) CRT_PVFV __xp_z[] __attribute__((section(".CRT$XPZ"))) = { nullptr };
    __attribute__((weak)) CRT_PVFV __xt_a[] __attribute__((section(".CRT$XTA"))) = { nullptr };
    __attribute__((weak)) CRT_PVFV __xt_z[] __attribute__((section(".CRT$XTZ"))) = { nullptr };
#endif
    int CDECL _CRT_INIT(void) {
        const int status = _initterm_e(__xi_a, __xi_z);
        if (status != 0) {
            return status;
        }
        _initterm(__xc_a, __xc_z);
        return 0;
	}

    void CDECL _CRT_TERM() {
		// Run pre-terminators and terminators
        _initterm(__xp_a, __xp_z);
        _initterm(__xt_a, __xt_z);
	}

    // MSVC-compatible helpers for initializing linker-collected function ranges.
    void CDECL _initterm(CRT_PVFV* start, CRT_PVFV* end) {
		while (start < end) {
			if (*start != nullptr) {
                (*start)();
			}
			++start;
		}
	}

    int CDECL _initterm_e(CRT_PIFV* start, CRT_PIFV* end) {
        while (start < end) {
            if (*start != nullptr) {
                const int status = (*start)();
                if (status != 0) {
                    return status;
                }
            }
            ++start;
        }
		return 0;
	}
}

#else
extern "C"
{
    // Define anchor arrays for non-MSVC toolchains (weak symbols not necessary
    // since this TU is the unique definition).
    CRT_PVFV __xc_a[] = { nullptr };
    CRT_PVFV __xc_z[] = { nullptr };
    CRT_PIFV __xi_a[] = { nullptr };
    CRT_PIFV __xi_z[] = { nullptr };
    CRT_PVFV __xp_a[] = { nullptr };
    CRT_PVFV __xp_z[] = { nullptr };
    CRT_PVFV __xt_a[] = { nullptr };
    CRT_PVFV __xt_z[] = { nullptr };

    // In non-MSVC freestanding builds we don't expect C++ exceptions.
    // Provide simple stubs for the MSVC-compatible helpers that call the
    // init ranges if present.
    void CDECL _initterm(CRT_PVFV* start, CRT_PVFV* end) {
        while (start < end) {
            if (*start != nullptr) {
                (*start)();
            }
            ++start;
        }
    }

    int CDECL _initterm_e(CRT_PIFV* start, CRT_PIFV* end) {
        while (start < end) {
            if (*start != nullptr) {
                const int status = (*start)();
                if (status != 0) {
                    return status;
                }
            }
            ++start;
        }
        return 0;
    }

    int CDECL _CRT_INIT() {
        const int status = _initterm_e(__xi_a, __xi_z);
        if (status != 0) {
            return status;
        }
        _initterm(__xc_a, __xc_z);
        return 0;
    }

    void CDECL _CRT_TERM() {
        _initterm(__xp_a, __xp_z);
        _initterm(__xt_a, __xt_z);
    }
}
#endif

// Link-time guard and sentinel ensure this TU is included exactly once.
extern "C" {
    unsigned int __CRT_ANCHORS_DEFINED = 1;
    void CRT_STUBS_SENTINEL(void) { }
}
