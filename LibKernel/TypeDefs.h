#pragma once

#if defined(_M_IX86) || defined(__i386__) || defined(x86)
#define KERNEL_ARCH_X86 1
#elif defined(_M_X64) || defined(__x86_64__) || defined(x64)
#define KERNEL_ARCH_X64 1
#elif defined(_M_ARM64) || defined(__aarch64__) || defined(ARM64)
#define KERNEL_ARCH_ARM64 1
#elif defined(_M_RISCV64) || defined(RISCV64) || (defined(__riscv) && __riscv_xlen == 64)
#define KERNEL_ARCH_RISCV64 1
#endif

#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64) || defined(KERNEL_ARCH_RISCV64) || defined(_WIN64)
#define BITS_64
#else
#define BITS_32
#endif

#if defined(_MSC_VER)
using INT64 = __int64;
using UINT64 = unsigned __int64;
#else
using INT64 = long long;
using UINT64 = unsigned long long;
#endif
using INT8 = signed char;
using INT16 = short;
using INT32 = int;
#if defined(BITS_64)
using UINTN = UINT64;
using INTN = INT64;
#else
using UINTN = UINT32;
using INTN = INT32;
#endif
using BOOLEAN = bool;

using VOID = void;
using VOID_PTR = void*;
using VOID_PTR_PTR = void**;
#define  PTR_SIZE (UINTN)sizeof(VOID_PTR)
using CHAR = char;

using CHAR8 = char8_t;
using CHAR16 = char16_t;
using CHAR32 = char32_t;
using WCHAR = char16_t;
using UINT8 = unsigned char;
using UINT16 = unsigned short;
using UINT32 = unsigned int;

#if defined(_MSC_VER)
#if !defined(STRUCT_INT128)
#define  STRUCT_INT128
struct int128
{
	UINT64 Low;
	INT64 High;
};
#define INT128 int128
#endif
#if !defined(STRUCT_UINT128)
#define  STRUCT_UINT128
struct uint128
{
	UINT64 Low;
	UINT64 High;
};
#define UINT128 uint128
#endif
#define MAX_UINT128 0xffffffffffffffffffffffffffffffff
#define MIN_INT128 0x80000000000000000000000000000000
#elif defined(__GNUC__) & defined(__int128)
#define UNICODE
#define UINT128 unsigned __int128
#define INT128 __int128
#else
#define MAX_UINT128 0xffffffffffffffffffffffffffffffff
#define MIN_INT128 0x80000000000000000000000000000000
#endif

#define TRUE true
#define FALSE false

#if defined(_MSC_VER)
#define ALIGN(x) __declspec(align(x))
#define CDECL __cdecl
#define STDCALL __stdcall
#define VECTORCALL __vectorcall
#define INLINE __inline
#define NORETURN __declspec(noreturn)
#define ALLOCATE(x) __declspec(allocate(x))
#else
#define ALIGN(x) __attribute__((aligned(x)))
#define CDECL __attribute__((cdecl))
#define STDCALL __attribute__((stdcall))
#define VECTORCALL __attribute__((ms_abi))
#define INLINE inline
#define NORETURN __attribute__((noreturn))
#define ALLOCATE(x) __attribute__((section(x)))
#endif

#define VARARGS CDECL
#define STATIC static
#define CONST const
#define IN
#define OUT
#define INOUT
#define OPTIONAL
#define DllImport
#define DllExport
#define API_DLL

#define MAX_UINT8 0xff
#define MAX_UINT16 0xffff
#define MAX_UINT32 0xffffffff
#define MAX_UINT64 0xffffffffffffffffULL
#define MAX_INT8 0x7f
#define MAX_INT16 0x7fff
#define MAX_INT32 0x7fffffff
#define MAX_INT64 0x7fffffffffffffffLL
#define MIN_UINT8 0x00
#define MIN_UINT16 0x0000
#define MIN_UINT32 0x00000000
#define MIN_UINT64 0x0000000000000000ULL
#define MIN_INT8 0x80
#define MIN_INT16 0x8000
#define MIN_INT32 0x80000000
#define MIN_INT64 0x8000000000000000LL

#if defined(BITS_64)
#define MAX_UINTN MAX_UINT64
#define MAX_INTN MAX_INT64
#define MIN_UINTN MIN_UINT64
#define MIN_INTN MIN_INT64
#else
#define MAX_UINTN MAX_UINT32
#define MAX_INTN MAX_INT32
#define MIN_UINTN MIN_UINT32
#define MIN_INTN MIN_INT32
#endif


/*
*  Per compiler definitions for dllexport and dllimport with switch for detecting static imports
*/

#if defined(_MSC_VER)
#if defined(StaticLibrary)
#define DllExport __declspec(dllexport)
#define DllImport __declspec(dllimport)
#elif defined(DynamicLibrary)
#define DllImport __declspec(dllimport)
#define DllExport __declspec(dllexport)
#else
#define DllImport 
#define DllExport
#endif
#elif defined(__GNUC__)
#if(_WINDLL)
#define DllExport __attribute__((visibility("default")))
#define DllImport __attribute__((visibility("default")))
#else
#define DllImport
#define DllExport
#endif
#else
#error "Unknown compiler"
#endif

#ifndef StaticLibrary
#ifdef IMPORT_DLL
#define API_DLL DllImport
#else
#define API_DLL DllExport
#endif // IMPORT_DLL
#else
#define API_DLL
#endif // !StaticLibary