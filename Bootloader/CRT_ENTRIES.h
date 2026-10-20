#pragma once
#include <TypeDefs.h>

extern "C" {
    // Called to run static initializers; returns a nonzero initializer status.
    int CDECL _CRT_INIT(void);

    // Called to run static terminators
    void CDECL _CRT_TERM(void);
}
