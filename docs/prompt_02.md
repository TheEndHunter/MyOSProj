# Implementation Phase 2 — Virtual Memory and Hardware Protection

Read the repository instructions and current architecture roadmaps.

Verify that the interrupt and exception infrastructure is sufficiently stable before implementing this phase.

## Objectives

Implement kernel-owned virtual memory infrastructure and hardware-enforced memory protection suitable for future isolated processes.

Separate physical memory allocation, virtual memory management, kernel heap allocation and DMA allocation.

## Physical memory ownership

Review the existing PageAllocator, BootInformation and boot memory handoff.

Preserve and validate physical memory region information.

Explicitly reserve:

- Kernel image.
- Kernel stacks.
- Boot information.
- Active page tables.
- Preloaded boot modules.
- Firmware runtime memory.
- Required ACPI and device tree data.
- Framebuffers and memory-mapped hardware resources.

Reclaim bootloader and firmware boot-services memory only after confirming that it is no longer referenced.

Do not accidentally reclaim the stack or page tables currently being used.

## Address-space abstraction

Introduce an architecture-independent AddressSpace abstraction.

Support operations equivalent to:

- CreateAddressSpace.
- DestroyAddressSpace.
- ReserveVirtualRange.
- MapPages.
- UnmapPages.
- ProtectPages.
- QueryMapping.
- ActivateAddressSpace.

Keep architecture-specific page-table manipulation outside common kernel code.

Define kernel and user virtual address ranges centrally.

Do not hardcode x64 virtual address assumptions into generic code.

## Memory protection

Implement support for:

- Read permissions.
- Write permissions.
- Execute permissions.
- User-accessible versus supervisor-only mappings.
- Guard pages.
- Appropriate cache and device memory attributes.
- Shared mappings with explicitly controlled access.

Adopt W^X by default.

Avoid writable executable mappings.

Support controlled executable image preparation followed by final executable protections.

Prevent accidental writable aliases of protected executable pages.

Apply architecture-appropriate TLB invalidation and cache synchronisation when mappings or executable contents change.

Prepare for future SMP TLB shootdowns.

## Architecture-specific security

For x64, detect and enable supported protections such as:

- NX.
- Supervisor write protection.
- SMEP.
- SMAP.
- UMIP where appropriate.

For ARM64, prepare support for:

- EL0 and EL1 memory permissions.
- PXN and UXN.
- PAN.
- WXN where appropriate.
- Required translation-table and cache maintenance.

For future RISC-V64, design around:

- Supported virtual memory modes.
- User/supervisor page permissions.
- Controlled SUM usage.
- Appropriate instruction-cache and translation synchronisation.

Do not enable features before their required exception and access-handling infrastructure is operational.

## Safe access to user memory

Introduce controlled routines equivalent to:

- CopyFromUser.
- CopyToUser.
- ValidateUserRange.
- CaptureUserString.

Validate address ranges, sizes, alignment and integer arithmetic.

Do not directly dereference untrusted application pointers from ordinary kernel services.

Provide recoverable handling for expected faults during explicitly authorised user-memory access.

Do not make arbitrary kernel page faults recoverable.

Account for user-memory modification and mapping races.

## Kernel heap

Build upon the physical page allocator.

Introduce efficient allocation for small kernel objects rather than consuming a complete physical page per small allocation.

Keep allocation behaviour explicit for interrupt, thread and early boot contexts.

## Device and DMA memory

Define interfaces for device-memory mappings and DMA-capable buffers.

Prepare for future IOMMU-backed device isolation.

Do not claim that restricted drivers are isolated from DMA until appropriate IOMMU enforcement is implemented.

## Acceptance criteria

- Kernel operates using its own page tables.
- Existing storage and framebuffer functionality remains operational.
- Kernel image permissions are appropriate.
- Invalid mappings are rejected.
- Guard-page faults produce controlled diagnostics.
- User-address validation rejects kernel address ranges.
- Memory allocations do not overwrite reserved boot resources.
- Temporary executable mappings transition to appropriate final permissions.
- Architecture-independent code does not directly manipulate architecture-specific page tables.

Add host-side tests for checked arithmetic, address ranges and allocation bookkeeping where practical.

Do not implement full user-mode process execution until this phase is stable.

Document changes and stop at a stable checkpoint.