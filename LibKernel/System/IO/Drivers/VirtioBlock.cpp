#include "VirtioBlock.h"

#include <System/IO/PciEcam.h>
#include <System/Memory/PageAllocator.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/Synchronization/SpinLock.h>

#if defined(KERNEL_ARCH_ARM64)
extern "C" BOOLEAN VmmArm64IsDeviceMemoryRange(UINT64 virtualAddress, UINT64 byteCount);
#endif

namespace
{
	using Kernel::IO::BlockDevice;
	using Kernel::IO::BlockDeviceOperations;
	using Kernel::IO::BlockIoStatus;
	using Kernel::IO::Pci::PciDeviceIdentity;
	using Kernel::IO::Pci::PciEcam;
	using Kernel::IO::Pci::PciEcamRegion;
	using Kernel::IO::Pci::PciEcamStatus;
	using Kernel::Memory::DmaBuffer;
	using Kernel::Memory::DmaDirection;
	using Kernel::Memory::PageAllocator;
	using Kernel::Memory::Status;

	constexpr UINT16 VirtioVendorId = 0x1AF4;
	constexpr UINT16 VirtioBlockDeviceId = 0x1042;
	constexpr UINT16 VirtioBlockTransitionalDeviceId = 0x1001;
	constexpr UINT8 PciCapabilityVendorSpecific = 0x09;
	constexpr UINT8 VirtioCapabilityCommon = 1;
	constexpr UINT8 VirtioCapabilityNotify = 2;
	constexpr UINT8 VirtioCapabilityIsr = 3;
	constexpr UINT8 VirtioCapabilityDevice = 4;
	constexpr UINT8 DeviceStatusAcknowledge = 1;
	constexpr UINT8 DeviceStatusDriver = 2;
	constexpr UINT8 DeviceStatusDriverOk = 4;
	constexpr UINT8 DeviceStatusFeaturesOk = 8;
	constexpr UINT8 VirtqueueDescriptorNext = 1;
	constexpr UINT8 VirtqueueDescriptorWrite = 2;
	constexpr UINT32 VirtioBlockRequestIn = 0;
	constexpr UINTN MaximumDevices = 32;
	constexpr UINTN MaximumReadBytes = 64 * 1024;
	constexpr UINTN MaximumReadBlocks = MaximumReadBytes / 512;
	constexpr UINTN QueueMemoryBytes = 4096;
	constexpr UINTN TransferPageCount = MaximumReadBytes / Kernel::Memory::VirtualMemoryPageSize;
	constexpr UINTN MaximumQueueSize = 8;
	constexpr UINTN WaitLimit = 0x02000000;
	constexpr UINT64 VirtioVersion1Feature = 1ULL;
	constexpr UINT16 PciCommandMemorySpace = 1U << 1;
	constexpr UINT16 PciCommandBusMaster = 1U << 2;
	constexpr UINT16 PciCommandInterruptDisable = 1U << 10;

	struct VirtqueueDescriptor
	{
		UINT64 Address;
		UINT32 Length;
		UINT16 Flags;
		UINT16 Next;
	};

	struct VirtioBlockRequest
	{
		UINT32 Type;
		UINT32 Reserved;
		UINT64 Sector;
	};

	struct BarRange
	{
		UINT64 Base = 0;
		UINT64 Size = 0;
		BOOLEAN IsMemory = FALSE;
		BOOLEAN Is64Bit = FALSE;
	};

	struct CapabilityRange
	{
		UINT8 Bar = 0xFF;
		UINT32 Offset = 0;
		UINT32 Length = 0;
	};

	struct VirtioController
	{
		PciEcamRegion Region{};
		PciDeviceIdentity Identity{};
		volatile UINT8* Common = nullptr;
		volatile UINT8* Notify = nullptr;
		volatile UINT8* Isr = nullptr;
		volatile UINT8* DeviceConfig = nullptr;
		UINT32 NotifyLength = 0;
		UINT32 NotifyMultiplier = 0;
		UINT16 QueueSize = 0;
		UINT16 QueueNotifyOffset = 0;
		UINT16 AvailableIndex = 0;
		UINTN AvailableOffset = 0;
		UINTN UsedOffset = 0;
		VirtqueueDescriptor* Descriptors = nullptr;
		volatile UINT16* AvailableFlags = nullptr;
		volatile UINT16* AvailableIndexAddress = nullptr;
		volatile UINT16* AvailableRing = nullptr;
		volatile UINT16* UsedIndexAddress = nullptr;
		volatile UINT32* UsedElements = nullptr;
		VirtioBlockRequest* Request = nullptr;
		UINT8* RequestStatus = nullptr;
		DmaBuffer QueueAllocation;
		DmaBuffer TransferAllocation;
		BlockDevice Device{};
		Kernel::System::Synchronization::SpinLock Lock;
		BOOLEAN QueueEnabled = FALSE;
		BOOLEAN Ready = FALSE;
		BOOLEAN Failed = FALSE;
	};

	VirtioController Controllers[MaximumDevices]{};
	UINTN ControllerSlotCount = 0;
	UINTN DeviceCount = 0;
	BOOLEAN InitializationAttempted = FALSE;

	UINT8 ReadMmio8(volatile UINT8* address)
	{
		return *address;
	}

	UINT16 ReadMmio16(volatile UINT8* address)
	{
		return *reinterpret_cast<volatile UINT16*>(address);
	}

	UINT32 ReadMmio32(volatile UINT8* address)
	{
		return *reinterpret_cast<volatile UINT32*>(address);
	}

	void WriteMmio8(volatile UINT8* address, UINT8 value)
	{
		*address = value;
	}

	void WriteMmio16(volatile UINT8* address, UINT16 value)
	{
		*reinterpret_cast<volatile UINT16*>(address) = value;
	}

	void WriteMmio32(volatile UINT8* address, UINT32 value)
	{
		*reinterpret_cast<volatile UINT32*>(address) = value;
	}

	void WriteMmio64(volatile UINT8* address, UINT64 value)
	{
		WriteMmio32(address, static_cast<UINT32>(value));
		WriteMmio32(address + 4, static_cast<UINT32>(value >> 32));
	}

	BOOLEAN IsRangeMapped(UINT64 address, UINT64 length)
	{
		if (length == 0 || address > ~static_cast<UINT64>(0) - (length - 1) ||
			address > static_cast<UINT64>(static_cast<UINTN>(-1)))
			return FALSE;
		UINT64 physicalAddress = 0;
		if (Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(address, &physicalAddress) !=
			Kernel::Memory::VirtualMemoryStatus::Success || physicalAddress != address)
			return FALSE;
#if defined(KERNEL_ARCH_ARM64)
		return VmmArm64IsDeviceMemoryRange(address, length);
#else
		return TRUE;
#endif
	}

	BOOLEAN ReadConfig32(const PciEcamRegion& region, const PciDeviceIdentity& device,
		UINT16 offset, UINT32* value)
	{
		return PciEcam::ReadConfig32(region, device.Bus, device.Device, device.Function, offset, value) ==
			PciEcamStatus::Success;
	}

	BOOLEAN WriteConfig32(const PciEcamRegion& region, const PciDeviceIdentity& device,
		UINT16 offset, UINT32 value)
	{
		return PciEcam::WriteConfig32(region, device.Bus, device.Device, device.Function, offset, value) ==
			PciEcamStatus::Success;
	}

	BOOLEAN ReadConfig16(const PciEcamRegion& region, const PciDeviceIdentity& device,
		UINT16 offset, UINT16* value)
	{
		if (value == nullptr || (offset & 1) != 0)
			return FALSE;
		UINT32 dword = 0;
		if (!ReadConfig32(region, device, static_cast<UINT16>(offset & ~3U), &dword))
			return FALSE;
		*value = static_cast<UINT16>(dword >> ((offset & 2U) * 8));
		return TRUE;
	}

	BOOLEAN SetPciCommand(const PciEcamRegion& region, const PciDeviceIdentity& device,
		UINT16 setBits, UINT16 clearBits)
	{
		UINT32 commandStatus = 0;
		if (!ReadConfig32(region, device, 0x04, &commandStatus))
			return FALSE;
		UINT16 command = static_cast<UINT16>(commandStatus);
		command = static_cast<UINT16>((command | setBits) & ~clearBits);
		return WriteConfig32(region, device, 0x04, command);
	}

	BOOLEAN ReadBarRange(const PciEcamRegion& region, const PciDeviceIdentity& device,
		UINT8 barIndex, BarRange* range)
	{
		if (range == nullptr || barIndex >= 6)
			return FALSE;
		UINT16 command = 0;
		if (!ReadConfig16(region, device, 0x04, &command) ||
			!WriteConfig32(region, device, 0x04, static_cast<UINT16>(command & ~PciCommandBusMaster)))
			return FALSE;

		const UINT16 barOffset = static_cast<UINT16>(0x10 + barIndex * 4);
		UINT32 originalLow = 0;
		if (!ReadConfig32(region, device, barOffset, &originalLow) || originalLow == 0xFFFFFFFFU)
			return FALSE;
		const BOOLEAN isMemory = (originalLow & 1U) == 0;
		const UINT32 memoryType = (originalLow >> 1) & 3U;
		if (!isMemory || (memoryType != 0 && memoryType != 2) || (memoryType == 2 && barIndex == 5))
			return FALSE;
		const BOOLEAN is64Bit = memoryType == 2;
		UINT32 originalHigh = 0;
		if (is64Bit && !ReadConfig32(region, device, static_cast<UINT16>(barOffset + 4), &originalHigh))
			return FALSE;

		BOOLEAN probeSucceeded = WriteConfig32(region, device, barOffset, 0xFFFFFFFFU);
		if (is64Bit)
			probeSucceeded = probeSucceeded && WriteConfig32(region, device,
				static_cast<UINT16>(barOffset + 4), 0xFFFFFFFFU);
		UINT32 maskLow = 0;
		UINT32 maskHigh = 0;
		probeSucceeded = probeSucceeded && ReadConfig32(region, device, barOffset, &maskLow);
		if (is64Bit)
			probeSucceeded = probeSucceeded && ReadConfig32(region, device,
				static_cast<UINT16>(barOffset + 4), &maskHigh);
		const BOOLEAN restoreSucceeded = WriteConfig32(region, device, barOffset, originalLow) &&
			(!is64Bit || WriteConfig32(region, device, static_cast<UINT16>(barOffset + 4), originalHigh));
		if (!probeSucceeded || !restoreSucceeded)
			return FALSE;

		const UINT64 base = is64Bit
			? (static_cast<UINT64>(originalHigh) << 32) | (originalLow & 0xFFFFFFF0U)
			: originalLow & 0xFFFFFFF0U;
		const UINT64 addressMask = is64Bit
			? (static_cast<UINT64>(maskHigh) << 32) | (maskLow & 0xFFFFFFF0U)
			: static_cast<UINT64>(maskLow & 0xFFFFFFF0U);
		const UINT64 size = is64Bit ? ~addressMask + 1 :
			static_cast<UINT32>(~static_cast<UINT32>(addressMask) + 1U);
		if (base == 0 || size == 0 || (size & (size - 1)) != 0 ||
			base > ~static_cast<UINT64>(0) - size || (base & (size - 1)) != 0)
			return FALSE;
		*range = { base, size, TRUE, is64Bit };
		return TRUE;
	}

	BOOLEAN AddRangeToBar(const PciEcamRegion& region, const PciDeviceIdentity& device,
		const CapabilityRange& capability, BarRange bars[6], BOOLEAN barResolved[6],
		UINT32 requiredLength, volatile UINT8** mappedAddress)
	{
		if (mappedAddress == nullptr || capability.Bar >= 6 || capability.Length < requiredLength)
			return FALSE;
		if (!barResolved[capability.Bar])
		{
			if (!ReadBarRange(region, device, capability.Bar, &bars[capability.Bar]))
				return FALSE;
			barResolved[capability.Bar] = TRUE;
		}
		const BarRange& bar = bars[capability.Bar];
		if (!bar.IsMemory || capability.Offset > bar.Size || capability.Length > bar.Size - capability.Offset)
			return FALSE;
		const UINT64 address = bar.Base + capability.Offset;
		if (address < bar.Base || !IsRangeMapped(address, requiredLength))
			return FALSE;
		*mappedAddress = reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(address));
		return TRUE;
	}

	BOOLEAN FindCapabilities(VirtioController& controller)
	{
		UINT32 commandStatus = 0;
		if (!ReadConfig32(controller.Region, controller.Identity, 0x04, &commandStatus) ||
			((commandStatus >> 16) & (1U << 4)) == 0)
			return FALSE;
		UINT32 capabilityPointerDword = 0;
		if (!ReadConfig32(controller.Region, controller.Identity, 0x34, &capabilityPointerDword))
			return FALSE;

		CapabilityRange common{}, notify{}, isr{}, device{};
		UINT32 notifyMultiplier = 0;
		BOOLEAN hasCommon = FALSE, hasNotify = FALSE, hasIsr = FALSE, hasDevice = FALSE;
		BOOLEAN visited[64]{};
		UINT8 pointer = static_cast<UINT8>(capabilityPointerDword);
		for (UINTN count = 0; pointer != 0 && count < 48; ++count)
		{
			if (pointer < 0x40 || pointer > 0xFC || (pointer & 3) != 0 || visited[pointer / 4])
				return FALSE;
			visited[pointer / 4] = TRUE;
			UINT32 header = 0;
			if (!ReadConfig32(controller.Region, controller.Identity, pointer, &header))
				return FALSE;
			const UINT8 capabilityId = static_cast<UINT8>(header);
			const UINT8 next = static_cast<UINT8>(header >> 8);
			const UINT8 length = static_cast<UINT8>(header >> 16);
			const UINT8 type = static_cast<UINT8>(header >> 24);
			if (next != 0 && (next < 0x40 || next > 0xFC || (next & 3) != 0))
				return FALSE;
			if (capabilityId == PciCapabilityVendorSpecific)
			{
				if (length < 16 || static_cast<UINT16>(pointer) + length > 0x100)
					return FALSE;
				UINT32 barAndId = 0, offset = 0, regionLength = 0;
				if (!ReadConfig32(controller.Region, controller.Identity, static_cast<UINT16>(pointer + 4), &barAndId) ||
					!ReadConfig32(controller.Region, controller.Identity, static_cast<UINT16>(pointer + 8), &offset) ||
					!ReadConfig32(controller.Region, controller.Identity, static_cast<UINT16>(pointer + 12), &regionLength))
					return FALSE;
				CapabilityRange* target = nullptr;
				BOOLEAN* present = nullptr;
				switch (type)
				{
				case VirtioCapabilityCommon: target = &common; present = &hasCommon; break;
				case VirtioCapabilityNotify: target = &notify; present = &hasNotify; break;
				case VirtioCapabilityIsr: target = &isr; present = &hasIsr; break;
				case VirtioCapabilityDevice: target = &device; present = &hasDevice; break;
				default: break;
				}
				if (target != nullptr)
				{
					if (*present || regionLength == 0)
						return FALSE;
					*target = { static_cast<UINT8>(barAndId), offset, regionLength };
					*present = TRUE;
					if (type == VirtioCapabilityNotify)
					{
						if (length < 20 || !ReadConfig32(controller.Region, controller.Identity,
							static_cast<UINT16>(pointer + 16), &notifyMultiplier))
							return FALSE;
					}
				}
			}
			pointer = next;
		}
		if (pointer != 0 || !hasCommon || !hasNotify || !hasIsr || !hasDevice ||
			common.Length < 56 || notify.Length < 2 || isr.Length < 1 || device.Length < 8 ||
			notifyMultiplier == 0)
			return FALSE;

		BarRange bars[6]{};
		BOOLEAN barResolved[6]{};
		if (!AddRangeToBar(controller.Region, controller.Identity, common, bars, barResolved, 56, &controller.Common) ||
			!AddRangeToBar(controller.Region, controller.Identity, notify, bars, barResolved, 2, &controller.Notify) ||
			!AddRangeToBar(controller.Region, controller.Identity, isr, bars, barResolved, 1, &controller.Isr) ||
			!AddRangeToBar(controller.Region, controller.Identity, device, bars, barResolved, 8, &controller.DeviceConfig))
			return FALSE;
		controller.NotifyLength = notify.Length;
		controller.NotifyMultiplier = notifyMultiplier;
		return TRUE;
	}

	BOOLEAN ResetDevice(VirtioController& controller)
	{
		if (controller.Common == nullptr)
			return FALSE;
		WriteMmio8(controller.Common + 20, 0);
		for (UINTN attempt = 0; attempt < WaitLimit; ++attempt)
			if (ReadMmio8(controller.Common + 20) == 0)
				return TRUE;
		return FALSE;
	}

	void ReleaseUnstartedAllocations(VirtioController& controller)
	{
		if (controller.Common == nullptr || !ResetDevice(controller))
			return;
		controller.QueueEnabled = FALSE;
		SetPciCommand(controller.Region, controller.Identity, 0, PciCommandBusMaster);
		if (controller.TransferAllocation.IsValid())
			controller.TransferAllocation.Release();
		if (controller.QueueAllocation.IsValid())
			controller.QueueAllocation.Release();
	}

	BOOLEAN ReadCapacity(VirtioController& controller, UINT64* capacity)
	{
		if (capacity == nullptr)
			return FALSE;
		*capacity = 0;
		for (UINTN attempt = 0; attempt < 8; ++attempt)
		{
			const UINT8 initialGeneration = ReadMmio8(controller.Common + 21);
			const UINT32 low = ReadMmio32(controller.DeviceConfig);
			const UINT32 high = ReadMmio32(controller.DeviceConfig + 4);
			if (initialGeneration == ReadMmio8(controller.Common + 21))
			{
				*capacity = (static_cast<UINT64>(high) << 32) | low;
				return *capacity != 0;
			}
		}
		return FALSE;
	}

	BOOLEAN SelectQueue(VirtioController& controller)
	{
		if (ReadMmio16(controller.Common + 18) == 0)
			return FALSE;
		WriteMmio16(controller.Common + 22, 0);
		const UINT16 maximumSize = ReadMmio16(controller.Common + 24);
		if (maximumSize < 4)
			return FALSE;
		UINT16 queueSize = 1;
		while (queueSize < MaximumQueueSize && queueSize <= maximumSize / 2)
			queueSize = static_cast<UINT16>(queueSize * 2);
		if (queueSize < 4)
			return FALSE;
		controller.QueueSize = queueSize;
		WriteMmio16(controller.Common + 24, queueSize);
		WriteMmio16(controller.Common + 26, 0xFFFF);
		controller.QueueNotifyOffset = ReadMmio16(controller.Common + 30);
		const UINT64 notifyByteOffset = static_cast<UINT64>(controller.QueueNotifyOffset) *
			controller.NotifyMultiplier;
		return notifyByteOffset <= controller.NotifyLength - 2 &&
			IsRangeMapped(reinterpret_cast<UINT64>(controller.Notify) + notifyByteOffset, 2);
	}

	BOOLEAN ConfigureQueue(VirtioController& controller)
	{
		if (DmaBuffer::Allocate(controller.QueueAllocation, 1) != Status::Success ||
			DmaBuffer::Allocate(controller.TransferAllocation, TransferPageCount) != Status::Success)
			return FALSE;
		UINT8* const queueMemory = static_cast<UINT8*>(controller.QueueAllocation.GetVirtualAddress());
		if (queueMemory == nullptr || controller.QueueAllocation.GetSize() < QueueMemoryBytes)
			return FALSE;

		controller.AvailableOffset = sizeof(VirtqueueDescriptor) * controller.QueueSize;
		const UINTN availableBytes = 4 + controller.QueueSize * sizeof(UINT16);
		controller.UsedOffset = (controller.AvailableOffset + availableBytes + 3) & ~static_cast<UINTN>(3);
		const UINTN usedBytes = 4 + controller.QueueSize * 8;
		const UINTN requestOffset = (controller.UsedOffset + usedBytes + 15) & ~static_cast<UINTN>(15);
		if (requestOffset > QueueMemoryBytes - sizeof(VirtioBlockRequest) - 1)
			return FALSE;
		controller.Descriptors = reinterpret_cast<VirtqueueDescriptor*>(queueMemory);
		controller.AvailableFlags = reinterpret_cast<volatile UINT16*>(queueMemory + controller.AvailableOffset);
		controller.AvailableIndexAddress = controller.AvailableFlags + 1;
		controller.AvailableRing = controller.AvailableIndexAddress + 1;
		controller.UsedIndexAddress = reinterpret_cast<volatile UINT16*>(queueMemory + controller.UsedOffset + 2);
		controller.UsedElements = reinterpret_cast<volatile UINT32*>(queueMemory + controller.UsedOffset + 4);
		controller.Request = reinterpret_cast<VirtioBlockRequest*>(queueMemory + requestOffset);
		controller.RequestStatus = queueMemory + requestOffset + sizeof(VirtioBlockRequest);
		controller.AvailableIndex = 0;

		const UINT64 queuePhysical = controller.QueueAllocation.GetPhysicalAddress();
		if (queuePhysical > ~static_cast<UINT64>(0) - QueueMemoryBytes)
			return FALSE;
		WriteMmio64(controller.Common + 32, queuePhysical);
		WriteMmio64(controller.Common + 40, queuePhysical + controller.AvailableOffset);
		WriteMmio64(controller.Common + 48, queuePhysical + controller.UsedOffset);
		WriteMmio16(controller.Common + 28, 1);
		controller.QueueEnabled = ReadMmio16(controller.Common + 28) == 1;
		return controller.QueueEnabled;
	}

	BOOLEAN InitializeDevice(VirtioController& controller, const PciEcamRegion& region,
		const PciDeviceIdentity& identity)
	{
		controller.Region = region;
		controller.Identity = identity;
		if (!FindCapabilities(controller) ||
			!SetPciCommand(region, identity, PciCommandMemorySpace | PciCommandBusMaster |
				PciCommandInterruptDisable, 0) || !ResetDevice(controller))
			return FALSE;

		WriteMmio8(controller.Common + 20, DeviceStatusAcknowledge);
		WriteMmio8(controller.Common + 20, DeviceStatusAcknowledge | DeviceStatusDriver);
		WriteMmio32(controller.Common, 0);
		(void)ReadMmio32(controller.Common + 4);
		WriteMmio32(controller.Common, 1);
		const UINT32 deviceFeaturesHigh = ReadMmio32(controller.Common + 4);
		if ((deviceFeaturesHigh & VirtioVersion1Feature) == 0)
			return FALSE;
		WriteMmio32(controller.Common + 8, 0);
		WriteMmio32(controller.Common + 12, 0);
		WriteMmio32(controller.Common + 8, 1);
		WriteMmio32(controller.Common + 12, static_cast<UINT32>(VirtioVersion1Feature));
		WriteMmio8(controller.Common + 20, DeviceStatusAcknowledge | DeviceStatusDriver |
			DeviceStatusFeaturesOk);
		if ((ReadMmio8(controller.Common + 20) & DeviceStatusFeaturesOk) == 0 ||
			!SelectQueue(controller))
			return FALSE;

		UINT64 capacity = 0;
		if (!ReadCapacity(controller, &capacity) || !ConfigureQueue(controller))
		{
			ReleaseUnstartedAllocations(controller);
			return FALSE;
		}
		WriteMmio16(controller.Common + 16, 0xFFFF);
		WriteMmio8(controller.Common + 20, DeviceStatusAcknowledge | DeviceStatusDriver |
			DeviceStatusFeaturesOk | DeviceStatusDriverOk);
		if ((ReadMmio8(controller.Common + 20) & DeviceStatusDriverOk) == 0)
		{
			ReleaseUnstartedAllocations(controller);
			return FALSE;
		}
		controller.Device = { &controller, nullptr, capacity, 512, TRUE };
		controller.Ready = TRUE;
		return TRUE;
	}

	void QuarantineAfterFailure(VirtioController& controller)
	{
		controller.Failed = TRUE;
		SetPciCommand(controller.Region, controller.Identity, PciCommandInterruptDisable,
			PciCommandBusMaster);
		ResetDevice(controller);
	}

	BlockIoStatus ReadBlocks(void* context, UINT64 firstBlock, UINTN blockCount, void* buffer)
	{
		auto* controller = static_cast<VirtioController*>(context);
		if (controller == nullptr || buffer == nullptr || blockCount == 0)
			return BlockIoStatus::InvalidParameters;
		if (!controller->Ready || controller->Failed)
			return BlockIoStatus::NotReady;
		if (firstBlock >= controller->Device.BlockCount ||
			static_cast<UINT64>(blockCount) > controller->Device.BlockCount - firstBlock)
			return BlockIoStatus::OutOfRange;

		Kernel::System::Synchronization::ScopedLock lock(controller->Lock);
		UINT8* destination = static_cast<UINT8*>(buffer);
		while (blockCount != 0)
		{
			const UINTN transferBlocks = blockCount > MaximumReadBlocks ? MaximumReadBlocks : blockCount;
			const UINTN transferBytes = transferBlocks * 512;
			controller->Request->Type = VirtioBlockRequestIn;
			controller->Request->Reserved = 0;
			controller->Request->Sector = firstBlock;
			*controller->RequestStatus = 0xFF;
			controller->Descriptors[0] = { controller->QueueAllocation.GetPhysicalAddress() +
				static_cast<UINTN>(reinterpret_cast<UINT8*>(controller->Request) -
					static_cast<UINT8*>(controller->QueueAllocation.GetVirtualAddress())),
				static_cast<UINT32>(sizeof(VirtioBlockRequest)), VirtqueueDescriptorNext, 1 };
			controller->Descriptors[1] = { controller->TransferAllocation.GetPhysicalAddress(),
				static_cast<UINT32>(transferBytes), VirtqueueDescriptorNext | VirtqueueDescriptorWrite, 2 };
			controller->Descriptors[2] = { controller->QueueAllocation.GetPhysicalAddress() +
				static_cast<UINTN>(reinterpret_cast<UINT8*>(controller->RequestStatus) -
					static_cast<UINT8*>(controller->QueueAllocation.GetVirtualAddress())),
				1, VirtqueueDescriptorWrite, 0 };
			const UINT16 availableSlot = static_cast<UINT16>(controller->AvailableIndex % controller->QueueSize);
			controller->AvailableRing[availableSlot] = 0;
			const UINT16 currentUsedIndex = *controller->UsedIndexAddress;
			const UINT16 expectedUsedIndex = static_cast<UINT16>(currentUsedIndex + 1);
			const UINTN usedElementOffset = static_cast<UINTN>(currentUsedIndex % controller->QueueSize) * 2;
			++controller->AvailableIndex;
			*controller->AvailableIndexAddress = controller->AvailableIndex;

			if (controller->QueueAllocation.PrepareForDevice(DmaDirection::Bidirectional) != Status::Success)
			{
				controller->Failed = TRUE;
				return BlockIoStatus::IoError;
			}
			if (controller->TransferAllocation.PrepareForDevice(DmaDirection::FromDevice) != Status::Success)
			{
				controller->QueueAllocation.CompleteDeviceAccess();
				controller->Failed = TRUE;
				return BlockIoStatus::IoError;
			}
			(void)ReadMmio8(controller->Isr);
			if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
				Kernel::Memory::CacheMaintenanceStatus::Success)
			{
				controller->QueueAllocation.CompleteDeviceAccess();
				controller->TransferAllocation.CompleteDeviceAccess();
				controller->Failed = TRUE;
				return BlockIoStatus::IoError;
			}
			const UINT64 notifyByteOffset = static_cast<UINT64>(controller->QueueNotifyOffset) *
				controller->NotifyMultiplier;
			WriteMmio16(controller->Notify + notifyByteOffset, 0);

			BOOLEAN completed = FALSE;
			for (UINTN attempt = 0; attempt < WaitLimit; ++attempt)
				if ((ReadMmio8(controller->Isr) & 1U) != 0)
				{
					completed = TRUE;
					break;
				}
			if (!completed)
			{
				QuarantineAfterFailure(*controller);
				return BlockIoStatus::IoError;
			}
			if (controller->QueueAllocation.CompleteDeviceAccess() != Status::Success ||
				controller->TransferAllocation.CompleteDeviceAccess() != Status::Success)
			{
				controller->Failed = TRUE;
				return BlockIoStatus::IoError;
			}
			if (*controller->UsedIndexAddress != expectedUsedIndex ||
				controller->UsedElements[usedElementOffset] != 0 ||
				controller->UsedElements[usedElementOffset + 1] != transferBytes + 1)
			{
				QuarantineAfterFailure(*controller);
				return BlockIoStatus::IoError;
			}
			if (*controller->RequestStatus != 0)
			{
				return *controller->RequestStatus == 2 ? BlockIoStatus::Unsupported : BlockIoStatus::IoError;
			}

			const UINT8* source = static_cast<const UINT8*>(controller->TransferAllocation.GetVirtualAddress());
			for (UINTN index = 0; index < transferBytes; ++index)
				destination[index] = source[index];
			destination += transferBytes;
			firstBlock += transferBlocks;
			blockCount -= transferBlocks;
		}
		return BlockIoStatus::Success;
	}

	const BlockDeviceOperations DeviceOperations = { &ReadBlocks, nullptr, nullptr };
}

namespace Kernel::IO::Drivers
{
	BlockIoStatus VirtioBlockController::Initialize(
		const Kernel::System::Boot::BootInformation* bootInformation)
	{
		if (InitializationAttempted)
			return DeviceCount == 0 ? BlockIoStatus::NotFound : BlockIoStatus::Success;
		InitializationAttempted = TRUE;
		if (bootInformation == nullptr)
			return BlockIoStatus::InvalidParameters;

		PciEcamRegion regions[32]{};
		UINTN regionCount = 0;
		if (PciEcam::DiscoverRegions(bootInformation, regions, 32, &regionCount) != PciEcamStatus::Success)
			return BlockIoStatus::NotFound;
		PciDeviceIdentity devices[128]{};
		UINTN pciDeviceCount = 0;
		if (PciEcam::EnumerateDevices(regions, regionCount, devices, 128, &pciDeviceCount) !=
			PciEcamStatus::Success)
			return BlockIoStatus::NotFound;

		BOOLEAN foundCandidate = FALSE;
		for (UINTN deviceIndex = 0; deviceIndex < pciDeviceCount; ++deviceIndex)
		{
			const PciDeviceIdentity& identity = devices[deviceIndex];
			if (identity.VendorId != VirtioVendorId ||
				(identity.DeviceId != VirtioBlockDeviceId && identity.DeviceId != VirtioBlockTransitionalDeviceId))
				continue;
			foundCandidate = TRUE;
			if (ControllerSlotCount >= MaximumDevices)
				return DeviceCount == 0 ? BlockIoStatus::BufferTooSmall : BlockIoStatus::Success;
			PciEcamRegion* region = nullptr;
			for (UINTN regionIndex = 0; regionIndex < regionCount; ++regionIndex)
				if (regions[regionIndex].Segment == identity.Segment && identity.Bus >= regions[regionIndex].StartBus &&
					identity.Bus <= regions[regionIndex].EndBus)
				{
					region = &regions[regionIndex];
					break;
				}
			if (region == nullptr)
				continue;
			VirtioController& controller = Controllers[ControllerSlotCount++];
			if (InitializeDevice(controller, *region, identity))
			{
				controller.Device.Operations = &DeviceOperations;
				++DeviceCount;
			}
			else
				ReleaseUnstartedAllocations(controller);
		}
		return DeviceCount != 0 ? BlockIoStatus::Success :
			foundCandidate ? BlockIoStatus::Unsupported : BlockIoStatus::NotFound;
	}

	UINTN VirtioBlockController::GetDeviceCount()
	{
		return DeviceCount;
	}

	BlockDevice* VirtioBlockController::GetDevice(UINTN index)
	{
		for (UINTN controllerIndex = 0; controllerIndex < ControllerSlotCount; ++controllerIndex)
			if (Controllers[controllerIndex].Ready && index-- == 0)
				return &Controllers[controllerIndex].Device;
		return nullptr;
	}
}