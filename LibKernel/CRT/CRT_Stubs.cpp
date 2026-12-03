#define CRT_STUBS_TU
#include "CRT_Stubs.h"

#if defined(_MSC_VER) && !defined(__clang__)
extern "C" void __fastfail(unsigned int);
#pragma intrinsic(__fastfail)
#endif

// Freestanding runtime. Lifecycle and callback registration must be serialized
// by the caller; each independently initialized image needs its own state.
namespace {
    using ExitHandler = void (CDECL*)(int);
    using Address = decltype(sizeof(0)); // Pointer-sized on supported targets.
    static_assert(sizeof(Address) == sizeof(void*), "Unsupported pointer size");
    constexpr int MaxHandlers = 256;
    CRT_PVFV handlers[MaxHandlers] = {};
    int handlerCount = 0;
    int exitCode = 0;
    ExitHandler platformExit = nullptr;
    enum class State { Cold, Initializing, Ready, Terminating, Terminated, Failed };
    State state = State::Cold;
    bool draining = false;

    void RunExitHandlers()
    {
        draining = true;
        while (handlerCount > 0) {
            const auto fn = handlers[--handlerCount];
            handlers[handlerCount] = nullptr;
            if (fn) fn();
        }
        draining = false;
    }

    [[noreturn]] void ExitFallback()
    {
#if defined(_MSC_VER) && !defined(__clang__)
        // Custom OS must treat fast-fail as a fatal trap, never resume it.
        __fastfail(7);
#else
        __builtin_trap();
#endif
    }

    // Linker tables are address ranges, not single C++ array objects.
    template<class F>
    Address TableAddress(F* p) { return reinterpret_cast<Address>(p); }

#if defined(CRT_FORMAT_ELF)
    void RunReverse(CRT_PVFV* start, CRT_PVFV* end)
    {
        const Address first = TableAddress(start);
        Address pos = TableAddress(end);
        while (pos > first) {
            pos -= sizeof(CRT_PVFV);
            const auto fn = *reinterpret_cast<CRT_PVFV*>(pos);
            if (fn) fn();
        }
    }
#endif
}

extern "C" {
    int CDECL atexit(CRT_PVFV fn)
    {
        if (!fn || handlerCount >= MaxHandlers || state == State::Terminated ||
            state == State::Failed || (state == State::Terminating && !draining))
            return 1;
        handlers[handlerCount++] = fn;
        return 0;
    }

    [[noreturn]] void CDECL exit(int status)
    {
        exitCode = status;
        CRT_Terminate();
        if (platformExit) platformExit(status);
        ExitFallback();
    }

    void CDECL SetPlatformExitHandler(void (CDECL* handler)(int))
    {
        platformExit = handler;
    }

    int CDECL GetExitCode(void) { return exitCode; }

    int CDECL CRT_Initialize(void)
    {
        if (state == State::Ready) return 0;
        if (state != State::Cold) return -1;
        state = State::Initializing;
        const int status = _CRT_INIT();
        if (status != 0) {
            // No automatic rollback: caller owns the failed boot/load policy.
            state = State::Failed;
            return status;
        }
        state = State::Ready;
        return 0;
    }

    void CDECL CRT_Terminate(void)
    {
        if (state != State::Ready) return;
        state = State::Terminating;
        RunExitHandlers();
        _CRT_TERM();
        state = State::Terminated;
    }

    void CDECL _initterm(CRT_PVFV* start, CRT_PVFV* end)
    {
        const Address last = TableAddress(end);
        for (Address pos = TableAddress(start); pos < last; pos += sizeof(CRT_PVFV)) {
            const auto fn = *reinterpret_cast<CRT_PVFV*>(pos);
            if (fn) fn();
        }
    }

    int CDECL _initterm_e(CRT_PIFV* start, CRT_PIFV* end)
    {
        const Address last = TableAddress(end);
        for (Address pos = TableAddress(start); pos < last; pos += sizeof(CRT_PIFV)) {
            const auto fn = *reinterpret_cast<CRT_PIFV*>(pos);
            if (fn) {
                const int status = fn();
                if (status != 0) return status;
            }
        }
        return 0;
    }
}

#if defined(CRT_FORMAT_PE)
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
    __declspec(allocate(".CRT$XCA")) CRT_PVFV __xc_a[] = { nullptr };
    __declspec(allocate(".CRT$XCZ")) CRT_PVFV __xc_z[] = { nullptr };
    __declspec(allocate(".CRT$XIA")) CRT_PIFV __xi_a[] = { nullptr };
    __declspec(allocate(".CRT$XIZ")) CRT_PIFV __xi_z[] = { nullptr };
    __declspec(allocate(".CRT$XPA")) CRT_PVFV __xp_a[] = { nullptr };
    __declspec(allocate(".CRT$XPZ")) CRT_PVFV __xp_z[] = { nullptr };
    __declspec(allocate(".CRT$XTA")) CRT_PVFV __xt_a[] = { nullptr };
    __declspec(allocate(".CRT$XTZ")) CRT_PVFV __xt_z[] = { nullptr };

    int CDECL _CRT_INIT(void)
    {
        const int status = _initterm_e(__xi_a, __xi_z);
        if (status != 0) return status;
        _initterm(__xc_a, __xc_z);
        return 0;
    }
    void CDECL _CRT_TERM(void)
    {
        _initterm(__xp_a, __xp_z);
        _initterm(__xt_a, __xt_z);
    }
}
#elif defined(CRT_FORMAT_ELF)
extern "C" {
    int CDECL _CRT_INIT(void)
    {
        _initterm(__preinit_array_start, __preinit_array_end);
        _initterm(__init_array_start, __init_array_end);
        return 0;
    }
    void CDECL _CRT_TERM(void)
    {
        RunReverse(__fini_array_start, __fini_array_end);
    }
}
#endif

extern "C" {
    unsigned int __CRT_ANCHORS_DEFINED = 1;
    void CRT_STUBS_SENTINEL(void) {}
}
