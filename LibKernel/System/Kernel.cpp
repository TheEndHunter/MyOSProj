#include <TypeDefs.h>

#if defined(KERNEL_ARCH_X64)
extern "C" void CDECL PanicWriteSerialByte(UINT8 value);

extern "C" void CDECL KernelDiagnosticWriteSerial(const CHAR8* text, UINTN length)
{
	if (text == nullptr)
		return;
	for (UINTN index = 0; index < length; ++index)
		PanicWriteSerialByte(static_cast<UINT8>(text[index]));
}
#endif
