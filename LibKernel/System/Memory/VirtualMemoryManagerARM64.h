#pragma once

#include <TypeDefs.h>

#if defined(KERNEL_ARCH_ARM64)
extern "C" UINT64 VmmArm64ReadCurrentEl();
extern "C" UINT64 VmmArm64ReadMair();
extern "C" UINT64 VmmArm64ReadSctlr();
extern "C" UINT64 VmmArm64ReadTcr();
#endif
