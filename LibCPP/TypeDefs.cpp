#include "TypeDefs.h"

extern "C"
{
	void* CDECL memset(void* destination, int value, UINTN count)
	{
		volatile UINT8* bytes = static_cast<volatile UINT8*>(destination);
		for (UINTN index = 0; index < count; ++index)
			bytes[index] = static_cast<UINT8>(value);

		return destination;
	}
}
