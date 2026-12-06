#pragma once

#include <Guid.h>
#include <MemoryAddress.h>
#include <Status.h>

namespace Efi
{
	constinit const ALIGN(8) Guid MemoryAttributeProtocolGuid =
		{ 0xf4560cf6, 0x40ec, 0x4b4a, { 0xa1, 0x92, 0xbf, 0x1d, 0x57, 0xd0, 0xb1, 0x89 } };

	typedef Status(EFIAPI* GetMemoryAttributesFunc)(VOID_PTR This, PhysicalAddress BaseAddress, UINT64 Length, UINT64* Attributes);
	typedef Status(EFIAPI* SetMemoryAttributesFunc)(VOID_PTR This, PhysicalAddress BaseAddress, UINT64 Length, UINT64 Attributes);
	typedef Status(EFIAPI* ClearMemoryAttributesFunc)(VOID_PTR This, PhysicalAddress BaseAddress, UINT64 Length, UINT64 Attributes);

	struct MemoryAttributeProtocol
	{
		GetMemoryAttributesFunc GetMemoryAttributes;
		SetMemoryAttributesFunc SetMemoryAttributes;
		ClearMemoryAttributesFunc ClearMemoryAttributes;
	};
}