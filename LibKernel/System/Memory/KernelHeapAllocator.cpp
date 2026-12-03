#include <System/Memory/KernelHeapAllocator.h>
#include <System/Synchronization/SpinLock.h>

namespace
{
	constexpr UINTN PageSize = 4096;
	constexpr UINTN AllocationAlignment = 16;
	constexpr UINTN MinimumArenaPageCount = 4;
	constexpr UINT64 BlockMagic = 0x4B48454150424C4Bull;

	struct HeapArena;

	struct alignas(AllocationAlignment) HeapBlock
	{
		UINT64 Magic;
		UINTN Size;
		BOOLEAN IsFree;
		HeapBlock* Previous;
		HeapBlock* Next;
	};

	struct alignas(AllocationAlignment) HeapArena
	{
		HeapArena* Next;
		UINTN PageCount;
		HeapBlock* FirstBlock;
	};

	static_assert(sizeof(HeapBlock) % AllocationAlignment == 0);
	static_assert(sizeof(HeapArena) % AllocationAlignment == 0);

	HeapArena* Arenas = nullptr;
	Kernel::System::Synchronization::SpinLock HeapLock;
	BOOLEAN IsInitialized = FALSE;
	Kernel::Memory::Status LastStatus = Kernel::Memory::Status::NotInitialized;

	void ZeroMemory(VOID_PTR buffer, UINTN size)
	{
		auto* bytes = static_cast<UINT8*>(buffer);
		for (UINTN index = 0; index < size; ++index)
			bytes[index] = 0;
	}

	BOOLEAN TryAlignSize(UINTN size, UINTN& alignedSize)
	{
		if (size == 0)
			size = 1;
		if (size > static_cast<UINTN>(-1) - (AllocationAlignment - 1))
			return FALSE;
		alignedSize = (size + AllocationAlignment - 1) & ~(AllocationAlignment - 1);
		return TRUE;
	}

	HeapBlock* FindFreeBlock(UINTN size)
	{
		for (HeapArena* arena = Arenas; arena != nullptr; arena = arena->Next)
			for (HeapBlock* block = arena->FirstBlock; block != nullptr; block = block->Next)
				if (block->IsFree && block->Size >= size)
					return block;
		return nullptr;
	}

	BOOLEAN AddArena(UINTN requestedSize)
	{
		const UINTN maximumValue = static_cast<UINTN>(-1);
		if (requestedSize > maximumValue - sizeof(HeapArena) - sizeof(HeapBlock) - (PageSize - 1))
		{
			LastStatus = Kernel::Memory::Status::OutOfMemory;
			return FALSE;
		}

		const UINTN requiredSize = sizeof(HeapArena) + sizeof(HeapBlock) + requestedSize;
		UINTN pageCount = (requiredSize + PageSize - 1) / PageSize;
		if (pageCount < MinimumArenaPageCount)
			pageCount = MinimumArenaPageCount;

		HeapArena* arena = static_cast<HeapArena*>(Kernel::Memory::PageAllocator::AllocatePages(pageCount));
		if (arena == nullptr)
		{
			LastStatus = Kernel::Memory::PageAllocator::GetLastStatus();
			return FALSE;
		}

		arena->Next = Arenas;
		arena->PageCount = pageCount;
		auto* block = reinterpret_cast<HeapBlock*>(reinterpret_cast<UINT8*>(arena) + sizeof(HeapArena));
		block->Magic = BlockMagic;
		block->Size = pageCount * PageSize - sizeof(HeapArena) - sizeof(HeapBlock);
		block->IsFree = TRUE;
		block->Previous = nullptr;
		block->Next = nullptr;
		arena->FirstBlock = block;
		Arenas = arena;
		return TRUE;
	}

	void SplitBlock(HeapBlock* block, UINTN size)
	{
		if (block->Size - size < sizeof(HeapBlock) + AllocationAlignment)
			return;

		auto* next = reinterpret_cast<HeapBlock*>(reinterpret_cast<UINT8*>(block + 1) + size);
		next->Magic = BlockMagic;
		next->Size = block->Size - size - sizeof(HeapBlock);
		next->IsFree = TRUE;
		next->Previous = block;
		next->Next = block->Next;
		if (next->Next != nullptr)
			next->Next->Previous = next;
		block->Size = size;
		block->Next = next;
	}

	VOID_PTR AllocateInternal(UINTN size, BOOLEAN zeroed)
	{
		UINTN alignedSize;
		if (!TryAlignSize(size, alignedSize))
		{
			Kernel::System::Synchronization::ScopedLock lock(HeapLock);
			LastStatus = Kernel::Memory::Status::OutOfMemory;
			return nullptr;
		}

		HeapBlock* block = nullptr;
		{
			Kernel::System::Synchronization::ScopedLock lock(HeapLock);
			if (!IsInitialized)
			{
				LastStatus = Kernel::Memory::Status::NotInitialized;
				return nullptr;
			}

			block = FindFreeBlock(alignedSize);
			if (block == nullptr)
			{
				if (!AddArena(alignedSize))
				{
					if (LastStatus == Kernel::Memory::Status::Success)
						LastStatus = Kernel::Memory::Status::OutOfMemory;
					return nullptr;
				}
				block = FindFreeBlock(alignedSize);
			}

			if (block == nullptr)
			{
				LastStatus = Kernel::Memory::Status::OutOfMemory;
				return nullptr;
			}

			SplitBlock(block, alignedSize);
			block->IsFree = FALSE;
			LastStatus = Kernel::Memory::Status::Success;
		}

		VOID_PTR allocation = block + 1;
		if (zeroed)
			ZeroMemory(allocation, size == 0 ? 1 : size);
		return allocation;
	}
}

namespace Kernel::Memory
{
	Status KernelHeapAllocator::Initialize()
	{
		Kernel::System::Synchronization::ScopedLock lock(HeapLock);
		if (IsInitialized)
			return LastStatus = Status::AlreadyInitialized;
		Arenas = nullptr;
		IsInitialized = TRUE;
		return LastStatus = Status::Success;
	}

	VOID_PTR KernelHeapAllocator::Allocate(UINTN size)
	{
		return AllocateInternal(size, FALSE);
	}

	VOID_PTR KernelHeapAllocator::AllocateZeroed(UINTN size)
	{
		return AllocateInternal(size, TRUE);
	}

	Status KernelHeapAllocator::Free(VOID_PTR address)
	{
		Kernel::System::Synchronization::ScopedLock lock(HeapLock);
		if (address == nullptr)
			return LastStatus = Status::Success;

		if (!IsInitialized)
			return LastStatus = Status::NotInitialized;

		const UINTN allocationAddress = reinterpret_cast<UINTN>(address);
		if (allocationAddress % AllocationAlignment != 0)
			return LastStatus = Status::InvalidParameters;

		HeapArena** arenaLink = &Arenas;
		HeapArena* arena = Arenas;
		HeapBlock* block = nullptr;
		while (arena != nullptr)
		{
			const UINTN arenaStart = reinterpret_cast<UINTN>(arena);
			const UINTN arenaSize = arena->PageCount * PageSize;
			if (allocationAddress > arenaStart && allocationAddress < arenaStart + arenaSize)
			{
				for (HeapBlock* candidate = arena->FirstBlock; candidate != nullptr; candidate = candidate->Next)
					if (reinterpret_cast<UINTN>(candidate + 1) == allocationAddress)
					{
						block = candidate;
						break;
					}
				break;
			}
			arenaLink = &arena->Next;
			arena = arena->Next;
		}

		if (arena == nullptr || block == nullptr || block->Magic != BlockMagic || block->IsFree)
			return LastStatus = Status::InvalidParameters;

		block->IsFree = TRUE;
		if (block->Previous != nullptr && block->Previous->IsFree)
		{
			HeapBlock* previous = block->Previous;
			previous->Size += sizeof(HeapBlock) + block->Size;
			previous->Next = block->Next;
			if (block->Next != nullptr)
				block->Next->Previous = previous;
			block = previous;
		}
		if (block->Next != nullptr && block->Next->IsFree)
		{
			HeapBlock* next = block->Next;
			block->Size += sizeof(HeapBlock) + next->Size;
			block->Next = next->Next;
			if (block->Next != nullptr)
				block->Next->Previous = block;
		}

		if (arena != Arenas && arena->FirstBlock->IsFree && arena->FirstBlock->Next == nullptr)
		{
			const UINTN pageCount = arena->PageCount;
			HeapArena* nextArena = arena->Next;
			const Status freeStatus = PageAllocator::FreePages(arena, pageCount);
			if (freeStatus != Status::Success)
				return LastStatus = freeStatus;
			*arenaLink = nextArena;
		}

		return LastStatus = Status::Success;
	}

	Status KernelHeapAllocator::GetLastStatus()
	{
		Kernel::System::Synchronization::ScopedLock lock(HeapLock);
		return LastStatus;
	}
}