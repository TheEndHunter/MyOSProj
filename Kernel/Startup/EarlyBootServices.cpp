#include "EarlyBootServices.h"

#include <System/IO/KernelSerial.h>

namespace Kernel::Startup
{
	void WriteEarlyText(const CHAR8* text)
	{
		if (text == nullptr || !Kernel::System::KernelSerial::IsInitialized())
			return;
		UINTN length = 0;
		while (text[length] != u8'\0')
			++length;
		Kernel::System::KernelSerial::Write(text, length);
	}

	void WriteEarlyDecimal(UINTN value)
	{
		CHAR8 digits[sizeof(UINTN) * 3]{};
		UINTN length = 0;
		do
		{
			digits[length++] = static_cast<CHAR8>(u8'0' + value % 10);
			value /= 10;
		} while (value != 0);
		while (length != 0)
			Kernel::System::KernelSerial::Write(&digits[--length], 1);
	}
}