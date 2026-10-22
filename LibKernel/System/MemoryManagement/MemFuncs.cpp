#include "MemFuncs.h"

namespace Common::System
{
    VOID MemSet(VOID* dest, UINT8 value, UINT64 length)
    {
        UINT8* p = (UINT8*)dest;
		for (UINT64 i = 0; i < length; i++)
		{
			p[i] = value;
		}
    }

	VOID MemCpy(VOID* dest, const VOID* src, UINT64 length)
	{
		UINT8* p = (UINT8*)dest;
		const UINT8* q = (const UINT8*)src;

		for (UINT64 i = 0; i < length; i++)
		{
			p[i] = q[i];
		}
	}

	VOID MemMove(VOID* dest, const VOID* src, UINT64 length)
	{
		if (length == 0 || dest == src)
			return;

		UINT8* destination = static_cast<UINT8*>(dest);
		const UINT8* source = static_cast<const UINT8*>(src);
		const UINTN destinationAddress = reinterpret_cast<UINTN>(destination);
		const UINTN sourceAddress = reinterpret_cast<UINTN>(source);

		if (destinationAddress > sourceAddress && destinationAddress - sourceAddress < length)
		{
			for (UINT64 index = length; index != 0; --index)
				destination[index - 1] = source[index - 1];
		}
		else
		{
			for (UINT64 index = 0; index < length; ++index)
				destination[index] = source[index];
		}
	}

	VOID MemZero(VOID* dest, UINT64 length)
	{
		UINT8* p = (UINT8*)dest;
		for (UINT64 i = 0; i < length; i++)
		{
			p[i] = 0;
		}
	}

	VOID MemReverse(VOID* dest, UINT64 length)
	{
		UINT8* p = (UINT8*)dest;

		if (length == 0) return;

		for (UINT64 left = 0, right = length - 1; left < right; ++left, --right)
		{
			const UINT8 value = p[left];
			p[left] = p[right];
			p[right] = value;
		}
	}

	BOOLEAN MemCmp(const VOID* cmpA, const VOID* cmpB, UINT64 length)
	{
		const UINT8* p = (const UINT8*)cmpA;
		const UINT8* q = (const UINT8*)cmpB;

		for (UINT64 i = 0; i < length; i++)
		{
			if (p[i] != q[i])
			{
				return FALSE;
			}
		}

		return TRUE;
	}

}
