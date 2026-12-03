#pragma once
#include <TypeDefs.h>
#include <Numerics/NumberBase.h>

namespace Kernel::System
{
	VOID MemSet(VOID* dest, UINT8 value, UINT64 length);
	VOID MemCpy(VOID* dest, const VOID* src, UINT64 length);
	VOID MemMove(VOID* dest, const VOID* src, UINT64 length);
	VOID MemZero(VOID* dest, UINT64 length);
	VOID MemReverse(VOID* dest, UINT64 length);
	BOOLEAN MemCmp(const VOID* cmpA, const VOID* cmpB, UINT64 length);

	template<typename T>
	VOID MemSet(T* dest, T value, UINT64 length)
	{
		T* p = dest;
		for (UINT64 i = 0; i < length; i++)
		{
			p[i] = value;
		}
	}
	template<typename T>
	VOID MemCpy(T* dest, const T* src, UINT64 length)
	{
		for (UINT64 i = 0; i < length; i++)
			dest[i] = src[i];
	}

	template<typename T>
	VOID MemMove(T* dest, const T* src, UINT64 length)
	{
		if (length == 0 || dest == src)
			return;
		if (dest == nullptr || src == nullptr || length > static_cast<UINT64>(MAX_UINTN) / sizeof(T))
			return;

		const UINTN byteCount = static_cast<UINTN>(length * sizeof(T));
		const UINTN destinationAddress = reinterpret_cast<UINTN>(dest);
		const UINTN sourceAddress = reinterpret_cast<UINTN>(src);
		if (destinationAddress > sourceAddress && destinationAddress - sourceAddress < byteCount)
		{
			for (UINT64 i = length; i != 0; --i)
				dest[i - 1] = src[i - 1];
		}
		else
		{
			for (UINT64 i = 0; i < length; ++i)
				dest[i] = src[i];
		}
	}
	template<typename T>
	VOID MemZero(T* dest, UINT64 length)
	{
		for (UINT64 i = 0; i < length; i++)
			dest[i] = T{};
	}
	template<typename T>
	VOID MemReverse(T* dest, UINT64 length)
	{
		if (dest == nullptr || length < 2)
			return;

		for (UINT64 left = 0, right = length - 1; left < right; ++left, --right)
		{
			T value = dest[left];
			dest[left] = dest[right];
			dest[right] = value;
		}
	}
	template<typename T>
	BOOLEAN MemCmp(const T* cmpA, const T* cmpB, UINT64 length)
	{
		for (UINT64 i = 0; i < length; i++)
		{
			if (cmpA[i] != cmpB[i])
			{
				return FALSE;
			}
		}

		return TRUE;
	}


}

inline void memcpy(void* dest, const void* src, UINT64 length)
{
	Kernel::System::MemCpy(dest, src, length);
}

inline void memmove(void* dest, const void* src, UINT64 length)
{
	Kernel::System::MemMove(dest, src, length);
}

inline void memset(void* dest, UINT8 value, UINT64 length)
{
	Kernel::System::MemSet(dest, value, length);
}

inline void memzero(void* dest, UINT64 length)
{
	Kernel::System::MemZero(dest, length);
}

inline void memreverse(void* dest, UINT64 length)
{
	Kernel::System::MemReverse(dest, length);
}

inline BOOLEAN memcmp(const void* cmpA, const void* cmpB, UINT64 length)
{
	return Kernel::System::MemCmp(cmpA, cmpB, length);
}