# MyOSProj — Bootloader Optimisation and Kernel Architecture Refactoring

## 1. Project context

MyOSProj is a custom operating system developed from scratch as a learning project, written primarily in modern C++ and architecture-specific Assembly, using the latest Microsoft Visual C++ compiler and Visual Studio.

Repositories:

- OS: [MyOSProj repository](https://github.com/TheEndHunter/MyOSProj)
- UEFI firmware: [OVMF_BIN repository](https://github.com/TheEndHunter/OVMF_BIN)

Primary target architectures:

- x64
- ARM64
- RISC-V64 in the future
- Retain existing x86 support where reasonably practical.

Long-term objectives include:

- A minimal, efficient UEFI bootloader.
- A modular monolithic kernel.
- Dynamically loadable kernel modules and hardware drivers.
- A common virtual filesystem interface.
- FAT12, FAT16, FAT32, ext2, ext3 and ext4 filesystem support.
- Retention of existing exFAT functionality.
- A common executable-loading interface supporting PE32, PE32+, ELF32 and ELF64.
- Native process execution and user-space isolation.
- Architecture-independent kernel subsystems with architecture-specific implementations where necessary.
- Continued use of MSVC wherever the target architecture and executable format permit it.

## 2. General implementation instructions

Before making changes:

1. Inspect the current repository, solution, project files, build configurations and relevant source files.
2. Treat the current working tree as the authoritative implementation, rather than relying on potentially outdated README documentation.
3. Identify existing dependencies between Bootloader, UEFI, LibBoot, LibKernel, LibCPP, Kernel and LibCommon.
4. Identify duplicated implementations and functionality that is unnecessarily included in the bootloader.
5. Identify functionality that is genuinely required before ExitBootServices.
6. Establish the current build and boot baseline where possible.
7. Produce a concise implementation plan before beginning modifications.

Do not rewrite functioning subsystems unnecessarily.

Preserve existing naming conventions, namespaces, coding styles, custom types and project structure wherever practical.

Do not introduce unnecessary third-party dependencies, Windows API dependencies, hosted C++ runtime dependencies or assumptions about an underlying operating system.

Do not introduce breaking changes without updating all affected callers, headers, project references and build configurations.

Do not silently remove existing functionality. Where functionality is being moved, ensure the replacement is implemented before removing its original implementation.

Work incrementally, maintaining a buildable repository at the end of each implementation phase.

## 3. Architectural requirements

The intended architecture is a modular monolithic kernel with a minimal UEFI bootloader.

The fundamental division of responsibilities is:

- The bootloader loads the kernel and essential boot files.
- The kernel interprets and manages those files.
- Hardware drivers manage hardware.
- Filesystem drivers interpret storage formats.
- The VFS provides a common filesystem interface.
- Executable loaders interpret executable formats.
- The process manager manages application execution.
- Userland provides applications, libraries, services and user-facing functionality.

The bootloader must not depend on LibKernel.

The kernel must not depend on LibBoot.

Shared code must not depend on either environment-specific library.

Avoid circular dependencies.

## 4. Disk and partition layout

Preserve the existing separation between boot, system and userland volumes.

Do not consolidate these volumes into a single EFI system partition.

### EFI volume

Responsible for:

- UEFI bootloader executables.
- Boot configuration.
- Boot-specific resources.
- Architecture-specific EFI entry points.

### SYS volume

Responsible for:

- Kernel.bin.
- Kernel modules.
- Hardware drivers.
- Filesystem drivers.
- Privileged system configuration.
- Kernel-specific assets and resources, including early console fonts where required.

### LIBS volume

Responsible for userland components, including:

- Applications.
- User-space shared libraries.
- Runtime environments.
- User-space services.
- Compatibility libraries.
- Userland assets.

The bootloader must not require access to LIBS.

The kernel should be capable of booting into a diagnostic or recovery state even if LIBS is unavailable.

Initially retain firmware-readable FAT filesystems for volumes containing files required by the UEFI bootloader.

Other volumes may use any filesystem supported by the kernel.

Preserve compatibility with ImageBuilder and QemuManager. Update those projects where necessary to reflect legitimate changes to file placement.

## 5. Boot methodology

Do not introduce an initrd, initramfs or Linux-style boot archive.

Do not introduce a second-stage bootloader unless a concrete technical requirement is identified that cannot reasonably be addressed by the existing UEFI bootloader.

Use direct kernel boot with individually preloaded boot-critical files.

The intended boot sequence is:

1. Initialise the EFI environment and minimal runtime support.
2. Initialise basic diagnostics.
3. Locate the required system volume.
4. Load and validate the native kernel executable.
5. Load explicitly required boot files into reserved memory.
6. Collect optional framebuffer information.
7. Collect ACPI and device tree information.
8. Prepare the shared boot information structure.
9. Obtain the final UEFI memory map.
10. Successfully exit UEFI Boot Services.
11. Transfer execution to the kernel.
12. Establish kernel-owned CPU, stack and memory environments.
13. Initialise boot-critical drivers.
14. Mount the system volume using native kernel drivers.
15. Load remaining kernel modules and drivers.
16. Mount userland volumes.
17. Initialise user-space services and applications when implemented.

No UEFI Boot Services may be called after successful ExitBootServices.

Do not assume that firmware graphics, filesystem or console protocols remain usable after ExitBootServices.

The bootloader must not execute or initialise ordinary kernel drivers.

## 6. Phase 1 — Minimise the bootloader

This is the immediate implementation priority.

Inspect Bootloader/Entry.cpp and the current LibBoot project.

### Graphics

Replace the bootloader's full RenderContext dependency with a minimal GOP initialisation implementation.

The bootloader graphics implementation should only:

- Locate the Graphics Output Protocol.
- Query available display modes.
- Select a suitable supported mode.
- Obtain the framebuffer address and size.
- Obtain the resolution and scan-line information.
- Obtain pixel format and channel masks.
- Populate the framebuffer information passed to the kernel.

Free temporary GOP query allocations when required.

Do not require a complete graphics renderer in LibBoot.

Remove bootloader dependencies on:

- Shape rendering.
- Software drawing primitives.
- Font rendering.
- PSF font parsing.
- General-purpose graphics abstractions.
- Unnecessary colour and pixel manipulation.
- Graphics functionality already implemented in LibKernel.

Do not remove functionality from LibKernel that remains useful.

Make framebuffer availability optional. Where no suitable framebuffer is available, continue booting with diagnostic output when possible.

Update the kernel startup path to tolerate the absence of a framebuffer.

### Filesystem access

Use the existing UEFI SimpleFileSystemProtocol and FileProtocol implementations for boot-time filesystem access.

Simplify the bootloader filesystem interface to support only operations required for booting, primarily:

- Locate/open a volume.
- Open a file.
- Obtain file size and essential metadata.
- Read file contents.
- Read at an offset.
- Close files and volumes.

Avoid native FAT, GPT, MBR or Ext implementations in LibBoot.

Remove unnecessary bootloader filesystem functionality such as file creation, deletion, general directory management and complex enumeration, provided no required boot functionality depends on it.

Preserve the ability to locate SYS separately from EFI.

Where practical, improve volume identification using device identity or partition identity rather than relying exclusively on volume labels.

Remove the requirement for the bootloader to locate or open LIBS.

### Fonts and assets

Remove font parsing and rendering from the bootloader.

If the kernel requires a font before its native filesystem drivers are available, load the font as an opaque boot file from SYS.

Preserve early kernel console functionality.

The kernel must remain responsible for interpreting the font format.

Update asset deployment and ImageBuilder configuration as required.

### Memory management

Retain the EFI allocator implementation required for boot-time allocations.

Remove the kernel allocator implementation and SetKernelAllocator functionality from LibBoot where it is no longer required.

Remove GDT and other kernel-specific CPU management code from LibBoot unless a particular operation is strictly required for architecture-specific kernel handoff.

Preserve the allocator functionality necessary for C++ runtime support.

### Executable formats

Retain only the executable loading functionality needed to load the native kernel.

The current MSVC-generated kernel uses PE, so the bootloader should initially support only the required native PE32 or PE32+ kernel image types.

Remove ELF parsing and loading implementations from LibBoot unless an existing required boot path uses them.

Retain and improve ELF support in the kernel.

Validate the PE machine type against the actual target architecture of the bootloader.

Do not simply accept I386 and AMD64 on every architecture.

Add appropriate ARM64 validation and reject incompatible executable architectures before transferring execution.

Review kernel image allocation, relocation, executable memory requirements and instruction-cache synchronisation for each supported architecture.

Do not remove existing PE validation and relocation protections merely to reduce code size.

### Diagnostics and utilities

Retain lightweight diagnostic functionality using UEFI console and serial interfaces.

Reduce dependencies on large Unicode implementations, complex formatting, string manipulation, mathematical utilities and unnecessary global objects.

Retain only the functionality genuinely required for boot diagnostics and boot configuration.

Move reusable, environment-independent utilities into LibCommon where appropriate.

Do not introduce a general-purpose formatting library into the bootloader.

### Runtime support

Review the existing CRT stubs and compiler-generated runtime dependencies.

Retain required support for:

- Memory operations.
- Global/static initialisation where used.
- Stack probing.
- Compiler-generated arithmetic helpers.
- Security cookies where enabled.
- Allocation and deallocation.
- Other demonstrably required compiler runtime functions.

Do not remove required runtime support blindly.

### Project cleanup

After removing dependencies from the boot path:

- Remove unnecessary source files from LibBoot.vcxproj.
- Remove obsolete include paths.
- Remove unnecessary project references.
- Update project filters if present.
- Remove dead implementations only after verifying that they are unused.
- Ensure that Debug and Release configurations remain consistent across supported architectures.

Remember that inclusion in a static library does not necessarily mean that the code is present in the final linked EFI executable.

Measure actual binary size rather than assuming that deleting source files reduces the executable by an equivalent amount.

## 7. Phase 2 — Consolidate the boot protocol

There are currently separate BootInformation definitions in LibBoot and LibKernel.

Replace these with one authoritative shared definition in LibCommon or a small dedicated BootProtocol component.

The boot protocol must be independent of UEFI-specific services and kernel-specific classes.

Use fixed-width integer types for the shared binary contract wherever practical.

Explicitly define:

- Structure version.
- Structure size.
- Alignment.
- Address semantics.
- Memory ownership.
- Required and optional fields.
- Compatibility rules.

Use compile-time assertions for important structure sizes, offsets and layout requirements.

The shared boot information should eventually contain:

- Boot protocol magic value.
- Boot protocol version.
- Structure size.
- CPU architecture.
- Kernel image base.
- Kernel image size.
- Kernel entry point.
- Physical memory map.
- Memory region count.
- Memory region information.
- Reserved physical memory ranges.
- Optional framebuffer information.
- ACPI root pointer.
- Device tree address.
- Boot module descriptors.
- Boot device and system partition identification.
- Optional kernel configuration.

Retain existing functionality while migrating the contract.

Do not maintain separate copies of structures that must have identical binary layouts.

### Generic boot modules

Replace specialised preloaded file fields with a generic boot module mechanism where appropriate.

A boot module descriptor should contain information equivalent to:

- Physical address.
- File size.
- Allocated memory range or allocation size.
- Module type.
- Module flags.
- Module name or identifier.
- Boot-required or optional status.

Support module types such as:

- Hardware driver.
- Filesystem driver.
- Kernel module.
- Font.
- Configuration.
- Generic binary data.

The bootloader should treat these files as opaque data.

The kernel is responsible for validating and interpreting their contents.

Do not introduce an archive format or a RAM filesystem as a requirement for this mechanism.

Preserve module memory until the kernel has finished using or relocating its contents.

### Memory map and ownership

Review Bootloader/BootServicesHandoff.h.

The existing implementation may reduce the memory map to usable and reserved regions despite having more detailed memory region types.

Preserve sufficient information to distinguish:

- Conventional memory.
- Bootloader allocations.
- Reclaimable firmware boot-services memory.
- Firmware runtime memory.
- ACPI reclaimable memory.
- ACPI non-volatile memory.
- Memory-mapped I/O.
- Reserved and unusable memory.
- Persistent memory where relevant.

Preserve relevant memory attributes.

Explicitly reserve:

- The loaded kernel image.
- The current stack until a kernel-owned stack is established.
- Kernel page tables.
- BootInformation and the memory map.
- Boot module buffers.
- Firmware data that must remain available.
- Other allocations required during handoff.

Handle memory map buffer growth and invalid map keys correctly.

Do not perform unnecessary allocations or firmware calls between obtaining the final memory map and calling ExitBootServices.

Ensure memory is reclaimed only when it is no longer referenced.

## 8. Phase 3 — Shared code and project dependencies

Review LibCommon and LibCPP.

LibCommon should contain environment-independent functionality such as:

- Shared boot protocol definitions.
- Fixed-width types and common constants.
- Checked arithmetic.
- Alignment helpers.
- Endianness helpers.
- Binary format definitions.
- Binary reader abstractions.
- Reusable memory and string utilities.
- Status/result types where genuinely shared.

LibCPP should contain freestanding C++ support that can be safely used by the bootloader and kernel without introducing hosted runtime dependencies.

Keep environment-specific allocation, logging, synchronisation and I/O implementations separate.

Shared code should accept dependencies explicitly rather than accessing global bootloader or kernel environments.

Avoid duplicating PE and ELF format definitions unnecessarily.

Where executable parsing code is shared, ensure only the required bootloader functionality is linked into the EFI executable.

Review the solution dependency that makes Kernel depend on Bootloader.

The kernel and bootloader should be independently buildable where practical. Packaging and QEMU execution tools should depend on their required build outputs.

## 9. Phase 4 — Kernel memory and architecture infrastructure

After the bootloader refactoring is stable, improve the kernel infrastructure.

Separate:

- Physical page allocation.
- Virtual memory management.
- Kernel heap allocation.
- DMA-capable memory allocation.
- Process address-space management.

Review the existing PageAllocator implementation.

Avoid consuming an entire physical page for every small kernel object once a suitable heap allocator is available.

Introduce an architecture-independent interface with architecture-specific implementations for:

- CPU initialisation.
- Interrupt and exception handling.
- Interrupt controllers.
- Page table management.
- TLB management.
- Cache maintenance.
- Memory barriers.
- Context switching.
- System calls.
- Privilege transitions.
- CPU halt and idle operations.
- Multiprocessor support.

Organise architecture-specific code logically under x86, x64, ARM64 and future RISC-V64 directories.

Do not introduce x86-specific assumptions into generic kernel code.

Prioritise getting x64 and ARM64 working reliably before implementing RISC-V64.

Continue using MSVC for supported architectures. Do not attempt to implement a complete RISC-V64 toolchain migration during the initial bootloader refactoring.

## 10. Phase 5 — Storage and virtual filesystem architecture

Build upon the existing BlockDevice, BlockDeviceOperations, FileHandle and FileOperations abstractions.

The intended storage hierarchy is:

Hardware drivers → Block devices → Partition devices → Block cache → Filesystem drivers → VFS → Consumers.

RAM-backed files and devices may bypass physical block-device layers where appropriate.

### Partition management

Review the existing GPT and MBR partition parser.

In particular, check for the GPT header being referenced through a sector buffer that is subsequently overwritten by partition-entry reads.

Correct this by retaining validated header information separately.

Implement or improve:

- GPT header validation.
- GPT CRC validation.
- Partition entry array validation.
- Variable GPT partition entry sizes.
- Partition boundary checks.
- Integer overflow checks.
- MBR partition validation.
- Extended MBR partition support when needed.
- Explicit handling of insufficient output buffers.

Introduce partition-backed block devices that prevent filesystem drivers from accessing sectors outside the mounted partition.

### VFS

Implement a common filesystem registration and mount mechanism.

The VFS should provide interfaces for:

- Filesystem detection.
- Mounting and unmounting.
- Opening and closing files.
- Offset-based reading.
- Writing when supported.
- File metadata.
- Directory enumeration.
- Path resolution.
- Mount points.
- File and directory creation when supported.
- Permissions when supported.

Retain existing FileOperations and FileHandle abstractions where useful.

Do not require filesystem drivers to know which physical hardware driver provides the underlying storage.

Replace or generalise the kernel-side ESP_FS_Context implementation so it is no longer exclusively tied to FAT.

### File-reading performance

Review LibKernel/FileSystem/ESP/ESP_FS_Context.cpp.

The existing ReadAt implementation may allocate a buffer for the entire file, read the entire file, copy the requested range and then free the buffer for every request.

Replace this with genuine offset-based filesystem reads.

Retain file-specific information such as the first cluster, inode, file size and filesystem context in the open file handle.

Avoid repeatedly resolving the filename and rereading the complete file.

Support partial reads, end-of-file handling and accurate byte counts.

Introduce block and metadata caching incrementally where appropriate.

### FAT filesystem driver

Implement FAT12, FAT16 and FAT32 as a shared filesystem family rather than three completely duplicated drivers.

Reuse common functionality for:

- BIOS parameter block parsing.
- Filesystem validation.
- Short filenames.
- Long filenames.
- Directory traversal.
- Cluster traversal.
- File metadata.
- Offset-based file reading.

Implement format-specific functionality for:

- FAT12 packed 12-bit cluster entries, including sector-boundary cases.
- FAT16 16-bit cluster entries.
- FAT32 28-bit usable cluster entries.
- Fixed root directories versus cluster-based root directories.

The current FAT12 detection must be extended into actual mounting and reading functionality.

Validate cluster bounds, invalid chains, loops, bad clusters and truncated files.

Preserve existing FAT16, FAT32 and exFAT functionality.

Treat exFAT as a separate filesystem implementation where its structures and behaviour differ significantly.

### Ext filesystem driver

Implement ext2, ext3 and ext4 as a shared filesystem family.

Start with read-only ext2 support.

Implement:

- Superblock parsing.
- Block group descriptors.
- Inode reading.
- Directory traversal.
- Direct and indirect block mapping.
- Sparse file handling.
- File metadata.
- Offset-based file reading.

Then extend the implementation to support clean ext3 filesystems and supported ext4 features.

Add appropriate support for:

- Journal handling and recovery.
- Extent trees.
- Extended inode structures.
- 64-bit filesystem structures where required.
- Metadata checksums.
- Feature flag validation.

Do not mount filesystems with unsupported incompatible features.

Reject filesystems requiring journal recovery until safe recovery is implemented.

Do not claim full filesystem support until the relevant functionality has been implemented and tested.

Prioritise reliable read-only support before implementing writes.

## 11. Phase 6 — Common executable loading infrastructure

Introduce one common executable-loading interface supporting:

- PE32.
- PE32+.
- ELF32.
- ELF64.

Use two primary format implementations: PE and ELF, sharing common infrastructure where appropriate.

Keep executable format, CPU architecture, executable purpose and operating-system ABI as separate concepts.

### Binary reader abstraction

Create a common binary reader interface supporting:

- Total source size.
- Bounded offset-based reads.
- Exact-read validation.
- Meaningful error reporting.
- File-backed sources.
- Memory-backed sources.

The executable loader must be able to load a boot module directly from a preloaded memory buffer or load an executable from a VFS file handle.

The loader must not depend directly on FAT, Ext or any particular filesystem implementation.

### Common executable representation

Provide common representations for:

- Executable format.
- CPU architecture.
- Executable type.
- Preferred image base.
- Entry point.
- Image size.
- Loadable segments.
- Segment permissions.
- Relocation information.
- Dependencies.
- TLS information.
- Required alignment.

Separate the loading process into explicit stages:

1. Detect.
2. Parse.
3. Validate.
4. Reserve virtual address space.
5. Map loadable segments.
6. Zero uninitialised memory.
7. Apply relocations.
8. Resolve dependencies where supported.
9. Apply final memory protections.
10. Prepare runtime initialisation.
11. Return the loaded image to the appropriate process or module manager.

Do not execute untrusted binary data in kernel mode.

Use distinct loading policies for trusted kernel modules and user-space applications.

### PE implementation

Build upon the existing PE implementation.

Refactor constructor-driven loading into explicit operations where appropriate.

Preserve existing header, section and relocation validation.

Validate:

- DOS and PE signatures.
- Optional header sizes.
- Machine type.
- Section bounds.
- Image size and alignment.
- Data directories.
- Entry point location.
- Relocation entries.
- Integer arithmetic.
- Executable memory permissions.

Extend functionality incrementally to support:

- Imports and exports.
- Shared libraries.
- TLS.
- Architecture-specific relocations.
- Appropriate runtime initialisation.
- Exception and unwind information where required.

### ELF implementation

Review the existing ELF32 and ELF64 parsers.

In particular:

- Correct file-position handling when reading the common header before constructing a format-specific parser.
- Propagate actual parser validity to the outer ELF object.
- Check every read result and byte count.
- Validate header and table bounds.
- Validate machine type and endianness.
- Validate program-header entry sizes.
- Avoid requiring section headers for ordinary executable loading.

Use PT_LOAD program headers for mapping executable segments.

Correctly handle file size versus memory size and zero-filled memory.

Implement supported ELF relocation types, dynamic linking and TLS incrementally.

### Execution compatibility

Do not assume loading a PE or ELF binary automatically makes it executable under MyOS.

Define a native MyOS application ABI and system-call interface.

Initially prioritise executables specifically compiled for MyOS.

Windows API compatibility, Linux syscall compatibility, 32-bit compatibility and foreign CPU architecture emulation are separate future subsystems.

Do not implement these compatibility layers as part of the initial executable loader refactoring.

## 12. Phase 7 — Kernel module and driver management

Initially retain static linking of boot-critical drivers while the module infrastructure is being developed.

Design interfaces so these implementations can later become dynamically loadable modules without unnecessary rewriting.

Introduce:

- Kernel module descriptors.
- Module registration.
- Module validation.
- Module dependency resolution.
- Module initialisation.
- Module lifetime management.
- Hardware driver registration.
- Filesystem driver registration.
- Versioned kernel service interfaces.

The kernel must include enough built-in functionality to load and initialise its first external modules.

Avoid circular dependencies between the executable loader, filesystem manager and module manager.

Support individually preloaded boot modules before native disk access is available.

Once native storage and filesystem access is available, load additional modules from SYS.

Use stable, versioned, C-compatible interfaces at module boundaries where practical, while retaining C++ internally.

Do not expose unnecessary compiler-specific C++ class layouts or name-mangled interfaces across module boundaries.

Keep kernel module execution privileged and separate from user-space executable loading.

Only load trusted kernel modules.

## 13. Build optimisation

Review all Visual Studio project configurations.

Consolidate duplicated compiler and linker options into shared MSBuild property sheets where beneficial.

Use separate settings for:

- Common freestanding code.
- Bootloader.
- Kernel.
- Kernel modules.
- Architecture-specific compilation.
- Debug and Release configurations.

Prioritise executable size for the bootloader.

Prioritise correctness and execution performance for the kernel.

Review the applicability of:

- /O1
- /O2
- /Gy
- /Gw
- /GF
- /OPT:REF
- /OPT:ICF
- /GL
- /LTCG
- /MAP

Do not blindly enable optimisation settings that conflict with custom runtime behaviour, architecture-specific code, debug configurations or function-address requirements.

Use linker maps, DUMPBIN and linker diagnostics to identify what is actually present in the final bootloader executable.

Record binary size before and after the refactoring when builds are available.

Do not confuse source-code size, static-library size and final executable size.

## 14. Testing requirements

For each implementation phase:

- Build all affected projects.
- Validate Debug and Release configurations.
- Test x64 under QEMU using the existing OVMF repository.
- Test ARM64 where supported by the current implementation.
- Retain existing x86 build compatibility where practical.
- Check that the bootloader successfully loads the kernel.
- Check that ExitBootServices succeeds.
- Check that the kernel receives valid boot information.
- Check that the kernel does not access reclaimed or invalid memory.
- Check that missing optional resources do not prevent booting.
- Check that missing LIBS does not prevent initial kernel boot.
- Check for regressions in framebuffer and serial output.
- Check executable and filesystem parsing against invalid or truncated inputs.
- Record any configuration that cannot be built or tested.

Use the existing QemoManager and ImageBuilder infrastructure rather than unnecessarily replacing them.

Add host-side tests for environment-independent parsers and utilities where practical.

Do not claim that functionality has been tested unless the relevant test was actually performed.

## 15. Documentation requirements

Maintain a development document at:

docs/ARCHITECTURE_ROADMAP.md

Record:

- Current architecture.
- Target architecture.
- Completed implementation phases.
- Pending implementation phases.
- Known limitations.
- Architectural decisions.
- Remaining dependencies.
- Build and test results.
- Deferred functionality.

Update the document as implementation progresses.

Keep documentation consistent with the actual code.

## 16. Immediate implementation scope

Begin with Phase 1 only.

The immediate objective is to produce a smaller, cleaner UEFI bootloader without breaking the existing kernel boot path.

Specifically:

1. Inspect the current implementation and establish a baseline.
2. Identify all bootloader dependencies.
3. Replace full bootloader graphics rendering with minimal GOP initialisation.
4. Preserve optional framebuffer handoff.
5. Remove the bootloader's dependency on LIBS.
6. Move kernel-specific fonts and assets to SYS where required.
7. Simplify UEFI filesystem access.
8. Remove unused native filesystem implementations from LibBoot.
9. Remove unused ELF implementations from LibBoot.
10. Remove unnecessary kernel allocator and CPU management implementations from LibBoot.
11. Correct native executable architecture validation.
12. Clean up source files, project references and build configurations.
13. Preserve existing kernel functionality.
14. Build and boot-test the resulting implementation wherever possible.
15. Document the results and remaining work.

Only make minimal supporting changes outside Phase 1 where necessary to keep the solution functional.

Do not immediately implement the entire roadmap.

After Phase 1, stop at a stable checkpoint and report:

- Files added.
- Files modified.
- Files removed.
- Functionality moved.
- Dependencies eliminated.
- Architectural decisions.
- Build results.
- QEMU boot results.
- Bootloader size before and after, if measured.
- Any remaining issues or blockers.
- Recommendations for beginning Phase 2.

Do not automatically commit or push changes unless explicitly instructed to do so.

The overall objective is to reduce unnecessary bootloader complexity while establishing a maintainable, modular, multi-architecture operating system capable of supporting multiple filesystems and executable formats.

## 17. Implementation checkpoint — Phase 1

Phase 1 remains in progress. This checkpoint replaces the bootloader's full graphics renderer with direct GOP mode selection and optional framebuffer handoff. The bootloader selects the largest available 16:9 mode when possible, otherwise the largest supported RGB, BGR or bit-mask mode, releases GOP mode-query buffers, and validates framebuffer dimensions and size before publishing the details.

Kernel font deployment now targets `SYS\Assets\Fonts`, and boot reads the font from SYS without locating or opening LIBS or EFI. The bootloader validates the kernel PE machine and optional-header format against its compiled architecture before loading the image. LibBoot no longer builds the unused renderer, font parsers, ELF loader, native FAT/partition implementations, kernel allocator, or GDT sources; the kernel's own graphics implementation remains unchanged and kernel startup proceeds when the optional framebuffer is absent.

Validation for this checkpoint: Bootloader Debug and Release builds succeeded for x64 and Win32. Kernel Debug and Release builds succeeded for x64 and ARM64; LibBoot also built for ARM64 Release. The font asset was confirmed under `bin\x64\Debug\SYS\Assets\Fonts` and no longer appears under LIBS. A headless QEMU attempt with only EFI and SYS mounted remained running for 35 seconds, but produced no serial output; boot success is therefore unconfirmed. The ARM64 EFI Bootloader still fails at link time with the installed MSVC linker: disabling dynamic base is unsupported for ARM64, while enabling it is incompatible with `EFI_APPLICATION` (LNK1246/LNK1295). No QEMU run was performed after the current changes.

Remaining Phase 1 work includes reviewing runtime dependencies, completing project cleanup, validating supported build configurations, and confirming boot behavior across QEMU configurations.

The UEFI file handle now provides bounded offset-based reads, validates read arguments and typed-read size arithmetic, and permits zero-length files to be opened. The boot file API is explicitly read-only; handles are move-only, unused and unimplemented write, metadata-mutation, flush and asynchronous operations have been removed, and the volume context rejects non-read open modes. Successful protocol close invalidates the local handle, and the bootloader no longer incorrectly calls `FreePool` on the firmware-owned protocol object; remaining operations reject a closed handle. Volume opens and file lookups validate returned handles and metadata lengths, and volume close avoids closing the root twice. The boot volume context no longer exposes unused create/delete operations, volume discovery by index, directory navigation, file/directory existence checks, directory metadata helpers, or the unsupported `EnumerateFiles` stub.

Release and Win32 build validation exposed missing freestanding runtime symbols and calling-convention mismatches. LibCPP now supplies `memset` and `memcpy`, plus the x86 MSVC 64-bit arithmetic and shift helpers required by the bootloader; its Release build avoids LTCG for this runtime translation unit. Win32 Bootloader settings now match LibBoot's calling convention, and the CRT sentinel uses the correct x86-decorated symbol. The kernel projects no longer define the configuration name as a macro, which had expanded methods named `Release` into invalid numeric tokens. ARM64 kernel compilation also exposed an invalid stack-probe immediate and missing architecture-specific memory/atomic operations; the 4 KiB probe encodings, full-system DMB, and acquire/release atomic-exchange helpers are now implemented. These are build validations only; no arithmetic stress test or QEMU runtime validation was performed.

## 18. Implementation checkpoint — Phase 2 / Phase 3 gate

Phase 2's boot-protocol implementation completed in `BootProtocol/BootInformation.h`, which was moved to `LibCommon/BootProtocol/BootInformation.h` during Phase 3. It remains the authoritative, UEFI-service-independent, fixed-width contract; the LibBoot and LibKernel headers are namespace aliases, and the UEFI compatibility header forwards to the same definition. The ABI uses magic `MYOSBOOT`, version 1, 8-byte alignment, fixed structure sizes and offsets, physical addresses for address fields except the explicitly virtual firmware descriptor address, and compile-time layout assertions. Readers require the exact version and accept append-only structures whose size is at least the known version-1 size.

Boot information now describes architecture, kernel image and entry point, current stack marker, optional page-table root, normalized memory-map address/count/size, reserved ranges, generic boot modules, optional framebuffer, ACPI/device-tree pointers, boot-device/partition identity, and optional kernel configuration. The currently available SYS font is carried as a required generic Font module. Device/partition identity and kernel configuration remain zero/unknown because the existing boot path does not expose those values.

The handoff keeps the raw EFI descriptor buffer separate from normalized output, preserves each descriptor's physical/virtual address, page count, raw firmware type and full attributes, and classifies usable, loader, boot-services, runtime, ACPI, MMIO, persistent, unusable and unaccepted memory. It reserves the kernel image, modules and their descriptors, boot-information buffers, both memory-map buffers, the active stack descriptor, and the descriptor containing the page-table root when available. The kernel page allocator now honors reserved ranges even when they overlap otherwise-usable memory. Memory-map growth reallocates buffers before retrying; an invalid map key triggers a fresh map read and immediate `ExitBootServices` retry without intervening allocation or firmware calls.

Validation for this checkpoint: Bootloader and Kernel x64 Debug builds succeeded after the protocol migration. The memory-region and reserved-range arrays are never written over the raw descriptor buffer. No Phase 3 work was started, and no commit or push was made. Runtime boot was not revalidated after this change; Release, Win32 and ARM64 configurations remain unvalidated.

Known limitations at the Phase 3 gate: the boot device and configuration fields are currently unknown/absent; CR3 is captured only for x86/x64, and only its containing descriptor is explicitly tagged as page tables. The current allocator still excludes all non-conventional firmware regions, so other firmware page-table backing remains unavailable to it; no page-table tree traversal or kernel-owned stack/page-table switch was introduced. The Phase 1 follow-up items above remain open and are not represented as completed by this Phase 2 checkpoint.

## 19. Implementation checkpoint — Phase 3 / Phase 4 gate

Phase 3 is complete. The authoritative boot ABI now lives in `LibCommon/BootProtocol/BootInformation.h`; LibBoot, LibKernel and UEFI compatibility headers include that definition. `LibCommon` now provides fixed-width aliases, checked arithmetic, alignment and little-endian helpers, a bounds-checked callback-based `BinaryReader`, and canonical PE and ELF32/ELF64 wire-format definitions. PE parser wrappers retain their environment-specific `FileHandle` constructors, and ELF parser classes remain in their owning libraries, so allocation and I/O stay outside the shared format layer.

The solution no longer orders Kernel after Bootloader. LibCPP no longer references UEFI, LibBoot no longer depends on LibCPP, and both Bootloader and Kernel link LibCPP directly. QemuRunner's solution dependencies are limited to Bootloader, ImageBuilder and Kernel; those projects bring in their own required library dependencies. LibCPP now provides the freestanding `memset` implementation shared by both executables, while CRT initialization and exit handling remain environment-specific. No hosted-runtime dependencies were introduced. Both bootloader and kernel PE32 parsers route bounded file reads through the shared `BinaryReader` with environment-specific I/O callbacks. ELF wrapper headers and ELF32/ELF64 program- and section-header tables now use the same bounded reader, and wrapper validity depends on successful parsing rather than only the ELF class byte.

Validation for this checkpoint: LibBoot, Bootloader, LibKernel and Kernel x64 Debug builds succeeded after adding the ELF BinaryReader adapters; the PE/ELF layout assertions compile as part of those builds. Runtime boot, Release, Win32 and ARM64 were not revalidated. No commit or push was made. Phase 4 work has not started; this is the Phase 4 gate.

## 20. Phase 4 progress — physical pages and kernel heap

Phase 4 implementation has started. `PageAllocator` now has a physical-page-only API, serializes free-list allocation and release, and can constrain contiguous allocations to an exclusive maximum address. AHCI uses the constrained zeroed allocation path for command structures and transfer buffers when a controller lacks 64-bit DMA support. A separate `KernelHeapAllocator` obtains multi-page arenas, supports aligned small-object allocation with block splitting/coalescing, and returns fully free secondary arenas to the page allocator. The kernel allocator facade now routes general allocations through the heap and retains explicit page allocation for page-aligned clients. The allocator singleton itself uses the heap rather than consuming a full page. Spin-lock contention uses x86/x64 pause hints and an ARM64 yield hint.

Validation: LibKernel and Kernel x64 Debug and Release builds succeeded after adding address-constrained page allocation and wiring AHCI's 32-bit-DMA allocations to remain below 4 GiB. Kernel Debug and Release ARM64 builds also succeeded after implementing the ARM64 stack probe, AHCI memory barrier, and spin-lock atomic operations. Earlier `clang-cl` syntax checks passed for the allocator translation units and spin lock targeting ARM64. No runtime boot or DMA/allocator stress test was performed. The ARM64 EFI Bootloader remains blocked by the MSVC linker subsystem/dynamic-base incompatibility noted in the Phase 1 validation.

At this checkpoint, Phase 4 was not complete and the Phase 5 gate had not been reached. Virtual memory/page-table and TLB management, a dedicated DMA mapping/ownership allocator, process address spaces, ARM64 interrupt-controller support, and the remaining CPU, context-switch, syscall, privilege-transition, idle, and multiprocessor interfaces remained unimplemented; these limits are recorded in `docs/KERNEL_EXECUTION_ROADMAP.md`. No Phase 5 work, commit, or push had been performed at that checkpoint.

## 21. Phase 5 progress — partition devices, range reads and VFS

Phase 5 storage work has started. The partition parser now validates GPT header and entry-array CRCs, handles variable-sized GPT entries, checks partition bounds, and reports insufficient output capacity without partially writing results. Extended MBR chains are bounded. `PartitionBlockDevice` adapts a parent block device while restricting I/O to one partition, and kernel storage discovery now passes partition volumes through that adapter. Built-in FAT-family and Ext mount contexts add an eight-block read-through cache above the partition device; writes go directly to the parent and invalidate overlapping cached blocks, while larger reads bypass per-block fills.

FAT12 now has BPB and FAT-capacity validation, mount support, fixed-root short- and long-name lookup, packed 12-bit cluster decoding (including entries crossing a FAT-sector boundary), and file reads through the shared offset-based data path. FAT12, FAT16, FAT32 and exFAT file data reads support bounded ranges across partial sectors and cluster boundaries, with cycle detection for traversed non-contiguous file chains. Range reads report bytes already copied if a later sector or block fails. FAT12/16/32 lookup validates LFN sequence order and checksums; nested FAT12/16/32 paths now traverse directory clusters with bounded loop detection, and the FAT driver exposes directory enumeration. The FAT VFS adapter now resolves metadata directly, including directory attributes, rather than trying to open directories as regular files. exFAT validates required-zero boot fields, the 24-sector boot-region layout, the device/logical-sector-size match, boot-region checksum, and FAT/cluster-heap bounds; it reads the active FAT selected by its volume flags, follows contiguous streams correctly, and enumerates root and nested directories using checksummed entry sets with reserved-field, stream-order, filename-count and critical-secondary validation, plus bounded directory-chain traversal. Nested enumeration respects each directory's declared stream length and contiguous-chain flag. exFAT path resolution now carries validated entry-set records across path components and returns the resolved record for lookup/read callers; missing entries and empty intermediate directories fail explicitly. Built-in exFAT mounts locate the 0x82 upcase-table system entry, validate its checksum and encoded-data checksum, expand compressed identity runs into a complete 65,536-entry map, and use that map for Unicode case-insensitive path matching. Root-file lookup can return a cached `FATFileReference`; ESP file handles resolve the root entry when opened and then use that cached entry for direct range reads instead of allocating and rereading the whole file for every request. Existing full-file read APIs remain available. Mount and read scratch buffers support device block sizes from 512 through 4096 bytes.

A fixed-capacity VFS registry and mount table now dispatch file operations, metadata, enumeration and mount/unmount through filesystem drivers. Read-only FAT-family and Ext adapters are registered, and kernel storage discovery mounts recognized raw or partitioned volumes through the VFS under `\\volN` paths. Built-in adapters reject enumeration counts exceeding the supplied capacity before copying entries; the VFS validates read/write byte counts and enumeration counts returned by every driver before exposing them to callers. Ext2 and clean Ext3 support inode/directory traversal, direct and indirect block mapping, sparse files and offset-based reads. Ext path lookup encodes UTF-16 components to UTF-8, and enumeration decodes valid UTF-8 names to UTF-16; invalid byte sequences remain unsupported. The Ext4 subset additionally supports 64-bit block counts/group descriptors and extent-tree mapping. Unsupported feature flags, indexed directories, metadata checksums and filesystems requiring journal recovery are rejected; journal replay is not implemented. FAT12/16/32, exFAT and Ext expose directory enumeration, including nested exFAT directory chains. `ESP_FS_Context` now owns a generic mounted-filesystem context and dispatches opens, reads, metadata and directory checks through registered drivers rather than embedding `FATVolume`. No write operation is exposed by these read-only drivers.

The legacy `ESP_FS_Context::EnumerateFiles` facade now enumerates the mounted filesystem root using the driver's VFS enumeration callback. It grows a bounded temporary entry buffer when necessary and returns a single allocator-owned result containing both `FileInfo` records and their names; the output length is the entry count. File handles opened through this facade own independent mounted filesystem contexts, so their driver context remains available if the originating ESP filesystem context is destroyed first.

Ext4 extent decoding treats `ee_len == 0x8000` as a 32,768-block initialized extent and rejects `ee_len == 0` as malformed. Directory block-count rounding uses division and remainder to avoid overflow on near-maximum sizes.

Ext and FAT range reads now update `bytesRead` as each block or sector is copied, preserving accurate partial counts if a subsequent I/O or mapping step fails. exFAT forwards this partial count when its valid-data read fails.

Validation: The Kernel x64 Debug project build succeeded after adding bounded UTF-8/UTF-16 conversion for ext path lookup and enumeration, restoring the exFAT entry-set assembler, validating file-entry sets, and implementing upcase-table loading, FAT/cluster-heap bounds, and contiguous-chain traversal, plus the partial-read byte-count, enumeration-capacity, bounded-cache, and ext extent-validation changes. The current x64 Debug and ARM64 Debug Kernel builds also succeeded after restoring exFAT path-result propagation; the previous `ResolveExFATFilePath` missing-return warning is no longer emitted. Earlier LibKernel and Kernel x64 Debug and Release builds, plus Kernel ARM64 Debug and Release builds, succeeded while compiling the preceding storage implementation. QEMU screenshots confirm boot completion and three FAT volume mounts. New x64 Debug kernel diagnostics also passed under QEMU `-cpu max` and `qemu64`, exercising root and nested VFS enumeration, metadata lookup, read-only open, offset reads, seeking, EOF handling, and close on the three FAT32 vvfat volumes. These tests do not exercise exFAT or Ext behavior. The embedded KTest suite now also includes mock-device checks for partition parsing and bounds, a synthetic FAT12 image covering mount, root lookup, packed cluster end-of-chain handling, offset/partial reads, and invalid BPB rejection, a synthetic clean Ext2 image covering mount, UTF-16 path lookup, direct-block offset reads, EOF, and out-of-range file offsets, and a synthetic exFAT boot region covering mount and checksum-corruption rejection. The latest Kernel project build passed with these diagnostics compiled; they have not been executed. No host-side tests were added or run; no tests were run for the latest exFAT path correction.

Phase 5 remains in progress; the Phase 6 gate has not been reached and Phase 6 has not started. The built-in exFAT mount path now provides Unicode upcase-table comparison; direct `FATVolume` users that do not initialize the table retain ASCII-only fallback. Ext4 support is a deliberately limited subset: indexed directories, metadata checksums and journal recovery are unsupported. Runtime validation currently covers the VFS path over FAT32 QEMU volumes only; exFAT, Ext, partition-boundary, and filesystem-specific error cases remain unvalidated, so no complete filesystem-support claim is made. No commit or push was made.

## 22. Phase 4 progress — x64 and ARM64 bootstrap paging and address spaces

The x64 kernel now validates the bootloader-provided active four-level page-table root, long-mode/paging state, physical-address width and NX support, and rejects unsupported PCID/five-level paging configurations. It recursively clones the inherited page-table tree into allocator-owned tables, clears user access from inherited mappings, preserves large-page leaves, and redirects a recursive PML4 self-reference to the cloned root when present. It selects one previously unused lower-half PML4 slot for user mappings. New `AddressSpace` objects copy the supervisor kernel root; their reserved user subtree is independently allocated and can map/unmap 4 KiB pages with writable and executable permissions. Writable+executable user mappings are rejected and failed intermediate-table allocation rolls back newly allocated branches. Address translation handles 4 KiB, 2 MiB and 1 GiB mappings. Root switches and active-address-space page invalidations use x64 CR3/INVLPG operations; the initial root transition flushes global translations.

The kernel startup path initializes this manager on x64 after the console is available and reports initialization failure rather than continuing with a partially initialized manager. The implementation retains the identity/direct physical mapping and does not yet establish a higher-half kernel. Page-table structures are privately owned. User-mapped frames are allocated as zeroed, move-only `UserPage` tokens; mapping consumes a token only after a successful PTE install and records ownership in the PTE, while unmapping and address-space destruction return marked frames to the page allocator. Unmapping reclaims empty page-table levels. x64 address-space teardown clears user-frame and page-table entries only after the corresponding release succeeds, so partial cleanup can be retried without double-freeing released resources. Other inherited physical mappings remain borrowed. These privileged kernel primitives do not yet provide process integration or authorization to expose a frame to a process; user-mode entry, context switching, and privilege transitions are also absent.

An initial ARM64 backend now validates the active EL1/TTBR0 state and restricts operation to 48-bit virtual addressing, 4 KiB granules, supported physical widths up to 48 bits, and a normal write-back MAIR entry. It clones the active TTBR0 page-table hierarchy, removes EL0 access from inherited leaves, preserves 1 GiB and 2 MiB blocks, and selects an unused lower-half root entry. It supports the same kernel-owned 4 KiB user-page mapping contract, translates 4 KiB/2 MiB/1 GiB entries, switches TTBR0 with local TLB invalidation, cleans data-cache lines before executable PTE installation, then invalidates instruction-cache lines through the user virtual mapping (temporarily switching inactive address spaces in as needed). TTBR1_EL1 remains firmware-managed. If the running firmware uses an unsupported regime, kernel startup reports the rejection and retains the firmware page tables. The Kernel ARM64 Debug build now succeeds; ARM64 boot and runtime validation remain outstanding.

The x64 and ARM64 implementations still assume physical pages are directly mapped at the same virtual addresses. ARM64 user-frame ownership is implemented through the shared `UserPage` token contract, but neither backend authorizes a process to expose a page. SMP TLB shootdown, IOMMU/scatter-gather DMA, x86 virtual memory, process integration, user-mode entry, context switching, and privilege transitions remain open.

DMA/cache follow-up: `PageAllocator` now exposes an owned `DmaBuffer` with explicit prepare/complete device-access transitions, optional physical-address ceilings, and release rejection while a device may still own the memory. Cache maintenance is architecture-specific behind `CacheMaintenance`: x86/x64 uses CPUID-validated `CLFLUSH` with fences, and ARM64 uses `DC CIVAC` to the point of coherency with system barriers. AHCI command lists, received FIS buffers, command tables, and its transfer buffer now use this API. This remains a contiguous, identity-mapped DMA model without IOMMU or scatter/gather support, and a timed-out AHCI operation intentionally leaves its buffers unavailable for reuse until a later recovery mechanism can prove the device has stopped.

Process/security follow-up: x64 and ARM64 VMM address spaces are now owned by a common fixed-capacity process registry, initialized only after the architecture's VMM succeeds. Process metadata binds a parent identifier, trusted execution-environment selection, and syscall ABI selection without making a process runnable or trusting executable headers. Requested capabilities remain distinct from grants; the default is deny, a kernel-installed policy must authorize a requested capability, and grants have resource/access scope, expiry, and revocation. Child creation requires a parent `ProcessCreate` grant for the target image identity and selected environment/ABI; the security lock remains held through child address-space creation. User-page mappings require the process's `MemoryMap` grant while the security lock remains held through the VMM map. Children do not inherit capability grants. This kernel-only foundation is not yet a user/kernel security boundary because syscall entry and privilege transitions do not exist; policy installation and grant time values are trusted kernel inputs.

CPU wait/halt follow-up: the architecture interface now exposes x86/x64 `HLT` and ARM64 `WFI` primitives plus a non-returning halt that masks interrupts first. The current kernel boot path uses the terminal halt after its startup work. The wait primitive deliberately does not implement a scheduler's atomic wait protocol; callers must prevent missed wakeups. RISC-V CPU operations remain unsupported.

The CPU architecture interface also exposes raw monotonic counter ticks with a frequency on x86/x64 when an invariant TSC and CPUID frequency ratio are available, and on ARM64 from `CNTVCT_EL0`/`CNTFRQ_EL0`. Unsupported counter configurations return an explicit error. This is a hardware counter interface only; it is not yet a wall clock, duration service, timer scheduler, or capability-expiry integration.

Validation for these slices: Kernel and LibKernel x64 Debug builds succeeded. Changed PageAllocator, AHCI, process, security, and CPU architecture C++ sources passed `clang-cl` syntax checks for x86, x64, and ARM64; the added AArch64 cache instruction sequence assembled with Clang. Native ARM64/MARMASM, process-policy runtime, and DMA runtime validation remain outstanding.

Validation: Kernel x64 Debug build succeeded after adding retry-safe x64 address-space teardown. The ARM64 VMM C++ source and kernel startup integration passed `clang-cl` syntax checks; representative AArch64 system-register, TLBI, and cache-maintenance instructions assembled with Clang. A native ARM64 MSBuild/MARMASM build was not available in this environment. Earlier LibBoot and Bootloader x64 Debug builds succeeded after restoring the omitted allocator, EFI allocator, and FileInfo implementations to LibBoot. ARM64/Release builds and QEMU runtime validation of page-table cloning, root switching, and user mappings remain outstanding. Phase 4 remains open; Phase 6 has not started, and no commit or push was made.

## 23. Phase 4B — runtime validation and interrupt-entry checkpoint

Phase 4B is **in progress**, not complete. The physical allocator, heap, virtual-memory managers, process and capability managers, DMA ownership API and CPU primitives remain in place. The x64 interrupt entry reserves Microsoft x64 shadow space, aligns the call stack, and clears DF before invoking C++; IRET restores the interrupted flags. On XSAVE-capable CPUs it preserves x87/SSE and supported AVX state using a CPUID-gated XCR0 mask and a bounded 832-byte save area whose header is initialized before each save. FXSAVE64/FXRSTOR64 remains the fallback for unsupported or oversized configurations. The common dispatch entry no longer sends an APIC EOI for exception vectors or the spurious vector. This is not yet a source-aware acknowledgement scheme.

The x64 IDT now uses distinct fixed-size stubs for vectors 0-254; vector 255 remains the APIC spurious stub. The stubs normalize the vector/error-code slots for CPU exceptions with and without hardware error codes. `TrapFrameX64` asserts the assembly offsets for saved GPRs, vector, error code, RIP, CS and RFLAGS. Kernel startup now loads the existing kernel-owned GDT/TSS before the IDT, sets RSP0 to a dedicated 16 KiB ring-transition stack, and configures 16 KiB IST stacks for double fault (IST1), NMI (IST2), machine check (IST3) and page fault (IST4). Those exceptions use their corresponding IDT IST values. User descriptors are prepared but user-mode transitions remain disabled. C++ dispatch handles exceptions as fatal and reports vector, error, CR2 for page faults, RIP, CS, flags, selected GPRs and stack address over polled COM1 without dynamic allocation. CPU setup checks APIC/FXSAVE/SSE2 support, clears CR0.EM/TS, and enables CR4.OSFXSR/OSXMMEXCPT. The interrupt backend uses CPUID-gated XSAVE/XRSTOR for x87/SSE and supported AVX only, with the appropriate XCR0 mask, a bounded 832-byte area and initialized XSAVE header; it falls back to FXSAVE64/FXRSTOR64 when the bounded policy is unavailable. Subsequent Phase 4D work gives each x64 cooperative context its own bounded XSAVE/FXSAVE area and validates isolation across two scheduled threads. Other state components and asynchronous trap-frame context switching remain unsupported.

An earlier Phase 4B prototype temporarily connected vector `0x80` to a DPL3 syscall dispatch path; that path has been removed. The current x64 dispatcher is deliberately fail-closed: no DPL3 gate or `SYSCALL` entry is installed, `Initialize` establishes only a disabled scaffold, and `InstallAbiHandler` returns `EntryDisabled`. User-mode process entry, complete architecture-state capture, ABI decoding, syscall services and end-to-end privilege transitions remain disabled. Vector `0x80` remains reserved from ordinary interrupt registration so it cannot be exposed accidentally.

The interrupt-handler registry uses `ScopedIrqSpinLock` and the common CPU interrupt-state interface. x86/x64 preserve the prior IF state; ARM64 saves/restores DAIF while masking IRQ. Unsupported architectures report an explicit failure rather than falling back to an ordinary spin lock. The guard masks local maskable IRQs only, not NMI/FIQ, and does not add SMP interrupt delivery. Callbacks run outside the lock and maintain in-flight counts; unregistration waits for callbacks to finish and handlers must not unregister themselves.

The x64 Kernel Debug and Release builds succeeded. QEMU x64 TCG/q35 with OVMF reached the kernel with both `-cpu max` and `-cpu qemu64`; Debug diagnostics are mirrored to the framebuffer console and COM1. Both runs passed the address-space lifecycle and W^X checks, firmware-to-kernel CR3 replacement, default-deny and scoped capability checks (including cross-process denial, revocation and expiry), AHCI DMA completion and interrupt-handler invocation, and the overall suite. The `max` run also passed x87/SSE and AVX YMM restoration across a deliberate handler clobber using XSAVE; `qemu64` passed x87/SSE using the FXSAVE fallback and correctly reported XSAVE/AVX as skipped. QEMU remained in the expected kernel idle halt after the suite and was stopped after serial capture; headless framebuffer output was not visually inspected. A subsequent QEMU monitor `nmi` command still produced no panic diagnostic. The baseline-versus-updated sector-zero signature discrepancy remains unexplained; successful DMA is not evidence that the earlier disk-image discrepancy has been resolved.

The baseline reported a successful AHCI read but a non-MBR/VBR sector-zero signature; two subsequent runs of the updated kernel reported 0xAA55. All runs used QEMU-generated writable FAT drives backed by session-local copies of the output directories. The cause of the difference has not been established, so it must not be interpreted as a verified fix or dismissed as a harmless variation; repeatable image-level and DMA tests remain necessary.

Remaining Phase 4B work: x86 still uses its legacy shared-stub arrangement; x64 TSS/stacks are single-CPU boot-time infrastructure with no stack guards or SMP setup; the panic path is x64-only; QMP NMI injection still has no observed vector-2 entry despite the software vector-path test; and source-aware interrupt-controller acknowledgement remains incomplete. The bounded XSAVE policy does not cover other state components. Self-unregistering handlers are explicitly unsupported. No user-mode process entry is enabled and no ABI syscall handlers are installed, so address-space tests exercise kernel APIs and a kernel-accessible mapped page, not runnable ring transitions or syscall services. ARM64 interrupt handling and native build/runtime validation remain outstanding; the previously documented ARM64 EFI linker subsystem/dynamic-base issues are unresolved. Later Phase 4C/4D work provides a cooperative scheduler, controlled x64 idle/wakeup, preemption accounting, per-thread x64 extended-state ownership, duration-based waits, and initial asynchronous preemption for single-CPU x64 kernel threads; ARM64 preemption and SMP remain unsupported.

## 24. Phase 4C — calibrated timer foundation

The x64 interrupt architecture now starts/stops a periodic local-APIC timer on vector 0x30 for requested frequencies from 1-1000 Hz when the calibrated count is representable. It calibrates the divided APIC countdown against a one-shot channel-0 PIT interval and reports unsupported hardware, invalid frequency, or calibration failure explicitly. A Debug diagnostic verifies two timer interrupts at 100 Hz; the tick counter is valid only while this single-CPU timer is active. The implementation takes ownership of PIT channel 0 after firmware handoff. It is not a global time service, an SMP-safe clock, or a scheduler, and does not implement context switching. ARM64 and RISC-V timer backends remain unsupported.

Validation: x64 Debug and Release builds succeeded. QEMU x64 TCG/q35 with `-cpu max` passed the timer diagnostic and full suite alongside XSAVE/AVX preservation; `-cpu qemu64` passed the same timer and full suite using FXSAVE fallback. Both runs emitted the overall diagnostic PASS line and remained in the expected idle state until stopped after serial capture. Headless runs captured serial only; framebuffer output was not visually inspected.

## 25. Phase 4C — cooperative x64 context-switch foundation

The x64 architecture interface defines an offset-asserted CPU context and validated initialization/switch routines. Initialization rejects overlapping context/stack ranges before writing the initial return slot. The assembly backend saves/restores the stack pointer, instruction pointer, RFLAGS, Microsoft x64 nonvolatile GPRs, and the active bounded XSAVE/FXSAVE state. A new context starts through a Microsoft x64 ABI-aligned trampoline on a caller-provided stack, inherits the creator's interrupt-enable state, and switches back to its designated return context when its entry function completes. This is a single-CPU kernel mechanism; it does not itself provide a thread manager, scheduler, preemption, user-mode transition, or SMP safety.

Validation: the x64 Debug kernel build succeeded, as did the x64 Release kernel build and Debug LibKernel builds for Win32 and ARM64. These non-x64 builds verify compilation only. QEMU x64 TCG/q35 serial diagnostics passed on both `-cpu max` (XSAVE/AVX enabled) and `-cpu qemu64` (FXSAVE fallback), including stack-overlap rejection, initialization, entry on the dedicated stack, yield to the caller, resume, return, and the complete kernel diagnostic suite. The diagnostics are mirrored to the framebuffer console and COM1; only serial output was captured during these headless runs. Scheduling, preemption, user mode, and SMP were not part of this standalone context test.

## 26. Phase 4C — IRQ-safe synchronization foundation

`CpuArchitecture` now exposes common save/disable and restore operations for interrupt state on x86, x64, and ARM64. The x86/x64 backends preserve the previous IF state; ARM64 saves DAIF, masks IRQ, and restores the saved register. `ScopedIrqSpinLock` combines this with the existing atomic spin lock, and the interrupt registry now uses it, returning an explicit unsupported status when no backend exists. The lock protects only against local maskable IRQ reentrancy; NMI/FIQ policy, SMP lock scheduling, and a RISC-V backend remain open.

Validation: x64 Debug and Release builds and Debug LibKernel Win32 and ARM64 builds succeeded; the non-x64 builds validate compilation only. QEMU TCG/q35 serial diagnostics passed on both `-cpu max` and `-cpu qemu64`, including enabled-state preservation through handler registration/dispatch and remaining disabled after unregister is entered with IRQs already disabled. The full diagnostic suite reported PASS for each run. Headless output captured serial only; the framebuffer was not visually inspected.

## 27. Phase 4C — atomic interrupt enable-and-wait primitive

The x86/x64 CPU interface now exposes `EnableInterruptsAndWait`, implemented as the architecture's atomic interrupt-enable-and-halt sequence. Callers must check their wake condition with local interrupts disabled before calling; the routine returns after a maskable interrupt with interrupts enabled. ARM64 and RISC-V report the operation unsupported. This is a low-level primitive only: it does not provide a scheduler, a condition variable, or scheduler-wide wakeup coordination, and the existing raw wait instruction remains distinct.

Validation: the x64 Debug kernel and Debug LibKernel Win32/ARM64 builds succeeded; the latter are compilation checks, not runtime validation. QEMU x64 TCG/q35 with `-cpu max` and `-cpu qemu64` passed the timer-driven wake check, verified the local-APIC tick advanced and IF was enabled on return, and emitted the full kernel diagnostic suite PASS line. Headless serial output was captured; the framebuffer was not visually inspected. This does not validate scheduler integration or ARM64 runtime behavior.

## 28. Phase 4C — ARM64 cooperative context-switch foundation

The ARM64 CPU interface now defines a 64-byte-aligned, offset-asserted context and cooperative initialization/switch routines. The MARMASM backend saves/restores SP, PC, X19-X30, FPCR/FPSR, DAIF, and all Q0-Q31 registers. Initialization checks for EL1, FP/Advanced SIMD support, enables FP/Advanced SIMD at EL1 only, rejects SVE/SME access configurations that would require preserving additional state, and prepares an ABI-aligned entry trampoline on a caller-provided stack. This is a compile-validated single-CPU primitive used by the initial kernel-thread scheduler in section 29; it does not provide preemption, user-mode transitions, SMP safety, or per-thread ownership policy for extended state.

Validation: LibKernel ARM64 Debug, Kernel ARM64 Debug, and Kernel x64 Debug builds succeeded after adding the ARM64 backend. ARM64 runtime switching has not been validated; no tests or runtime diagnostics were run for this change.

## 29. Phase 4C — cooperative kernel-thread scheduler foundation

`ThreadManager` provides a fixed-capacity single-CPU kernel-thread table for x64 and ARM64. It creates threads with zeroed 16 KiB stacks, uses the architecture context initialization and switch APIs, performs cooperative round-robin dispatch, supports explicit yield, thread-ID-based block/wake, a single joiner per target, and manual-reset events. Event wait registration and signaling are serialized by the scheduler lock, and signaling wakes all matching waiters without allocation; the signal operation is safe from maskable IRQ handlers but not NMI/FIQ, and event objects must outlive their blocked waiters. Self-joins, invalid/stale IDs and cyclic join dependencies are rejected, and thread records cannot be released while a joiner remains attached. Returned entries are marked terminated only after switching off their stacks, freed from scheduler context, and retained until explicitly released. Privileged kernel callbacks may opt into process-ID association; process references remain held while associated callbacks can execute, the scheduler activates the associated address space for a callback and restores the kernel root for scheduler work. This does not enter user mode or grant capabilities. On x64, `Run` checks for ready threads with interrupts disabled and uses the atomic enable-and-wait primitive while all remaining threads are blocked. A local-APIC timer diagnostic signals a pre-created event; at this Phase 4C checkpoint, the handler only marked waiters ready and did not switch contexts. Architectures without the atomic wait backend return an explicit unsupported status when idle waiting is required. Guarded kernel stacks, timed waits, timer-driven preemption, runnable user-process support, and SMP support were absent at this checkpoint; Phase 4D later adds duration-based waits and initial single-CPU x64 asynchronous preemption, described in Section 32.

Historical validation at this checkpoint: x64 Debug Kernel, ARM64 Debug Kernel and Win32 Debug LibKernel builds succeeded after adding join support and process-reference tracking; the then-current KTest diagnostic had not yet been executed. Phase 4D later ran the expanded suite under both requested QEMU CPU models and passed; ARM64 runtime scheduling remains unvalidated.

## 30. Phase 4C — shared monotonic clock facade

`KernelClock` exposes monotonic ticks and frequency through a common kernel interface. On x64 it prefers an invariant TSC only when both the feature and a plausible frequency are validated; otherwise it validates the ACPI HPET table, MMIO mapping, counter capabilities and progress and uses the HPET main counter. The local-APIC timer remains a periodic clock-event source, not an elapsed-time counter. ARM64 uses the architectural virtual counter and frequency registers, but that path has not had runtime validation. The security manager uses the selected monotonic source for capability-expiry checks (section 31), and fails closed if no reliable source is available. Wall-clock time remains unimplemented; Phase 4D later adds duration conversion and scheduler timed waits using monotonic ticks, independently of APIC timer delivery.

Validation: the x64 Debug QEMU runs passed monotonic clock initialization and capability expiry using HPET because neither requested QEMU CPU model provided a validated invariant-TSC frequency. APIC timer ticks are not used to age capability deadlines.

## 31. Phase 4C — kernel-owned capability expiry time

Capability creation, process-creation authorization, and user-page mapping do not accept a caller-supplied current tick value. `SecurityManager` obtains the current monotonic tick from `KernelClock` while holding its security lock, and reports an explicit clock-unavailable status rather than authorizing when the counter cannot be read. Expiry enforcement requires only monotonic ticks, not a reported counter frequency; duration conversion remains a separate service. Capability grants specify an absolute monotonic expiry tick, which the kernel validates before policy evaluation and again before installing the grant. KTest checks clock initialization and expiry using the selected counter's actual frequency; APIC timer ticks are not used to age capability deadlines.

## 32. Phase 4D — cooperative scheduler and initial x64 asynchronous preemption

The tested cooperative scheduler remains an independently usable path on x64 and ARM64; only x64 has runtime scheduler validation. It idles while all threads are blocked, using the atomic interrupt-enable-and-wait primitive to close the ready-queue/idle lost-wakeup window. Duration-based thread sleep and timed event waits use the monotonic clock, not APIC tick counts. The local-APIC timer now requests rescheduling for single-CPU x64 kernel threads. Asynchronous interrupt-frame save/restore is separate from voluntary function-call context switching and preserves interrupted GPRs, RFLAGS, stack state, and the enabled per-thread x87/SSE/AVX state. Rescheduling is deferred while preemption is disabled, an interrupt is nested, or a spinlock is held, and the pending request is honored at a safe boundary. KTests cover two non-yielding CPU-bound threads, register/stack/flags preservation, asynchronous x87/SSE and AVX isolation, lock deferral, nested accounting, timed waits, idle wakeup, process-associated address-space switching, and safe thread lifetime. Scheduler state is still shared and single-CPU; SMP is not enabled. Kernel stacks remain fixed 16 KiB allocations without guard pages because the x64 guarded-range VMM foundation has not yet been integrated into an owning stack abstraction.

The initial syscall dispatcher is deliberately fail-closed. On x64, initialization only establishes the disabled scaffold; ABI-handler installation returns `EntryDisabled`, no user-accessible `INT 0x80` or `SYSCALL` entry is installed, and vector `0x80` is reserved from ordinary interrupt-handler registration. The declared ABI context is not a completed entry frame or validated dispatcher: architecture-specific state capture, trusted thread/process/subsystem/ABI resolution, immutable original and kernel-owned return contexts, syscall services, and user-mode execution remain unimplemented. This checkpoint does not make user processes runnable or enable compatibility dispatch.

The x64 monotonic source is independent of the APIC clock event. QEMU `-cpu max` and `-cpu qemu64` did not provide a validated invariant-TSC frequency, so both exercised the validated ACPI HPET counter; the APIC timer continued to drive periodic interrupts and scheduling. Capability expiry passed after prolonged interrupt masking using the monotonic counter, and would fail closed if neither validated TSC nor HPET were available. TSC synchronization across CPUs is not assumed; the current timing implementation remains single-CPU and has no SMP clock validation.

Validation: the complete x64 Debug KTest suite ran under QEMU TCG/q35/OVMF with `-cpu max` and `-cpu qemu64`; each final serial capture contains 70 KTest lines and the overall suite `PASS`, with no failed KTests. `max` passed asynchronous AVX as well as x87/SSE and register/stack/flags preservation; `qemu64` correctly skipped unavailable XSAVE/AVX checks and passed x87/SSE, scheduling, and the remaining diagnostics. Both runs passed timed waits, two non-yielding thread progress, deferred preemption, thread/process/address-space lifetime, capability expiry during interrupt masking, virtual memory, filesystem, and DMA/storage checks. The TSC-frequency check skipped on both models because validated HPET was selected. Captures: `phase4d-async-final-max.serial.log` and `phase4d-async-final-qemu64.serial.log` in the session files directory. A clean x64 Debug Kernel rebuild succeeded after clearing the generated x64 Debug intermediates and outputs for Kernel, LibKernel, and LibCPP. Release x64 Kernel, Debug ARM64 Kernel, and Debug Win32 LibKernel rebuild attempts could not run because `dotnet msbuild` could not import `Microsoft.Cpp.Default.props`; the active Visual Studio build interface exposed only the current Debug configuration. No ARM64 runtime validation is claimed. These results validate cooperative scheduling and initial asynchronous preemption for single-CPU x64 kernel threads only, not SMP, runnable user processes, or full Phase 4 completion.

## 33. Phase 4E.1 preliminary checkpoint - CPU inventory and BSP-local state

A bounded x64 CPU inventory now validates the boot-provided ACPI RSDP, RSDT/XSDT and MADT ranges, lengths and checksums, then records Local APIC and x2APIC processor identifiers and firmware flags. It rejects malformed record boundaries, duplicate APIC IDs or firmware processor UIDs, a missing/disabled bootstrap processor, and inventory capacity exhaustion. CPU ID 0 is assigned to the actual bootstrap processor; it is the only processor marked online. Other enabled entries remain discovered and disabled entries remain offline. The shared processor limit is 256. After per-CPU control blocks are initialized, current-CPU identity is resolved by matching the GS-local anchor to a known block rather than assuming sequential hardware IDs.

This is discovery and diagnostic groundwork only, not SMP support or completion of Phase 4E. A bounded static per-CPU control-block inventory now exists, and the BSP's preemption state is transferred to its block and selected through an x64 GS anchor. x64 GDT/TSS storage and CPU-indexed APIs provide separate descriptor state per slot; state is prepared for enabled firmware CPUs, but only the BSP GDT is loaded. Existing GDT calls still operate on the BSP, and loading another CPU's GDT is rejected unless executing on that CPU. Secondary TSS stacks remain unconfigured, and no secondary processor is started. Guarded interrupt stacks, per-CPU scheduler migration, IPIs, concurrent scheduling, synchronization audits, affinity/migration, and remote TLB shootdown are not implemented. SMP remains disabled and execution remains single-CPU. ARM64 and RISC-V inventory/startup remain unsupported. A guarded x64 kernel virtual-range mapping foundation is now in place, but the owning stack abstraction and consumer migrations remain prerequisites. User-memory fault recovery, executable loading, user execution, syscall entry, and the broader security integration also remain prerequisites; executable headers and logical rings do not grant authority.

Validation after the inventory, BSP-local state, per-CPU GDT/TSS preparation, and guarded-range VMM changes: the full x64 Debug workspace build succeeded. The complete 84-line KTest suite passed under QEMU TCG/q35/OVMF with one vCPU for both `-cpu max` and `-cpu qemu64`, with no failed diagnostics. Both runs passed CPU inventory and BSP/GDT checks, all eight guarded-range checks, scheduling/preemption, memory, security, filesystem, and storage diagnostics. `max` passed asynchronous AVX preservation; `qemu64` correctly skipped unavailable XSAVE/AVX checks. Four-vCPU inventory runs reported total=4, enabled=4, online=1, with an intermittent scheduler timing failure on the first `max` run and a passing repeat; these results validate inventory only, not SMP. Captures are `phase4e-guarded-range-final-max.serial.log` and `phase4e-guarded-range-final-qemu64.serial.log` in the session files directory. No AP was started and no concurrent kernel execution was tested. Malformed synthetic ACPI-table cases remain untested. No ARM64 runtime result is claimed here.

## 34. Phase 4E.2 preliminary checkpoint - guarded kernel virtual ranges

The x64 VMM reserves supervisor-only virtual ranges in a dedicated high-half PML4 subtree, with one unmapped guard page on each side and a bounded per-range page count. Initialization chooses an unused canonical high-half PML4 entry and creates its supervisor-only page-table root before address spaces are created, so later mappings remain shared by address spaces that copy that root entry. This avoids collisions with firmware-owned low-half mappings. The VMM maps caller-owned physical pages as non-executable, supports explicit unmapping without transferring physical-page ownership, and refuses to release a range while any page in it remains mapped. Reclamation verifies the guard and usable pages are all absent; generation-tagged handles prevent stale reservations from operating on a reused slot. KTests cover mapping/translation, unmapped guards, executable-map rejection, shared visibility through an address space created before the mapping, mapped-range release rejection, unmapping, and reservation reuse. The allocator is only a VMM foundation: scheduler/thread/interrupt stacks still use their existing allocations, no stack lifetime migration has occurred, and no active-context reclamation claim is made. ARM64 and x86 range mapping return explicit unsupported statuses.

Validation for this slice: the full x64 Debug workspace build succeeded. The complete 84-line KTest suite passed under QEMU TCG/q35/OVMF with one vCPU for both `-cpu max` and `-cpu qemu64`; all eight guarded-range diagnostics passed. `max` passed asynchronous AVX preservation, while `qemu64` correctly skipped unavailable XSAVE/AVX checks. Captures are `phase4e-guarded-range-final-max.serial.log` and `phase4e-guarded-range-final-qemu64.serial.log` in the session files directory. A first QEMU run exposed that the original low-half arena collided with firmware mappings; the arena was moved to the pre-created high-half subtree before the passing runs. Guarded stack ownership and consumer migration remain incomplete; no ARM64 runtime result is claimed.

## 35. Phase 4E.3 preliminary checkpoint - guarded stack ownership and thread stacks

The x64 `KernelStack` owner combines a guarded `KernelVirtualRange` with independently allocated, explicitly owned physical pages, allowing virtually contiguous stacks without requiring physically contiguous pages. Requested size is rounded to pages after overflow/limit checks; alignment is validated and exposed with the usable base/top and lower/upper guard bounds. The pages are mapped supervisor-only, writable and NX. Allocation unwinds partial mappings/pages/ranges, and release refuses while execution-context references are held. Stack pages are zero-initialized, unmapped before reclamation, and do not transfer ownership to the VMM.

`ThreadManager` now uses one such owner for each x64 16 KiB kernel-thread stack and a separate one-page owner for its asynchronous resume stack. Context references are held over ready, running, blocked and asynchronously suspended states, then dropped only during scheduler-context reaping after asynchronous frame/state validation. Failed stack allocation and context initialization retain the existing rollback behavior. ARM64 continues using its previous four-page contiguous stack allocation because the ARM64 guarded-range backend is unsupported. Scheduler bootstrap, x64 TSS/IST exception stacks, and other interrupt stacks remain outside this migration; no claim is made that every kernel stack is guarded.

Validation: the full x64 Debug workspace build succeeded. The complete 88-line KTest suite passed under QEMU TCG/q35/OVMF with one vCPU for both `-cpu max` and `-cpu qemu64`, with no failed diagnostics. Added checks cover invalid parameters, a non-page-sized multi-page stack, requested/mapped size, 64-byte top alignment, lower/upper guard faults via translation, usable-page access, active-reference release rejection, post-release unmapping and resource cleanup, and the actual thread and asynchronous-resume stack bounds/reference counts. `max` passed asynchronous AVX preservation; `qemu64` correctly skipped unsupported XSAVE/AVX checks. Captures are `phase4e-kstack-final-max.serial.log` and `phase4e-kstack-final-qemu64.serial.log` in the session files directory. AP startup and user-mode execution remain disabled; no ARM64 runtime result is claimed.

## 36. Phase 4E.4 preliminary checkpoint - guarded BSP transition and IST stacks

Once the VMM is active, the BSP RSP0 transition stack and configured IST1-IST4 stacks (double fault, NMI, machine check, and page fault) are switched from the existing static bootstrap arrays to individually owned `KernelStack` mappings. All five are allocated and pinned before changing the loaded BSP TSS; the update runs with maskable interrupts disabled. Static bootstrap stacks remain available for early startup and descriptor rollback. Any allocation/configuration failure is reported and halts kernel startup rather than allowing execution to proceed with a partial protected-stack configuration. The TSS-owned stack references remain pinned for kernel lifetime. Other interrupt vectors continue on their current stack unless assigned an IST; the scheduler bootstrap stack is not migrated. User-mode entry remains disabled, so RSP0 is configured but not exercised by a user-to-kernel transition.

Validation: the full x64 Debug workspace build succeeded. The complete 89-line KTest suite passed under QEMU TCG/q35/OVMF with one vCPU on both `-cpu max` and `-cpu qemu64`, with no failed KTests. The new check validates allocation of all five stack owners, four-page mapped bounds, retained execution-context references, and both unmapped guards for each stack; it does not inject double faults, NMIs, machine checks, or page faults. `max` passed AVX preservation; `qemu64` correctly skipped unsupported XSAVE/AVX checks. Captures are `phase4e-ist-validated-max.serial.log` and `phase4e-ist-validated-qemu64.serial.log` in the session files directory. The scheduler bootstrap stack and ARM64 stacks remain unguarded. No AP was started or user-mode execution enabled.

## 37. Phase 4E.5 preliminary checkpoint - guarded scheduler bootstrap stack

The x64 scheduler dispatcher now runs on its own guarded `KernelStack`, separate from the caller's active stack. The caller context is saved before entering the scheduler context; thread and asynchronous-preemption switches continue to target the scheduler context. On scheduler exit, control returns to the saved caller context before the scheduler stack's execution reference is dropped and its mappings/pages are reclaimed. ARM64 retains its existing cooperative path and is not claimed to have guarded scheduler stacks.

Validation: the full x64 Debug workspace build succeeded. The new KTest records a stack-local address from inside the scheduler dispatcher and verifies it lies within the scheduler's usable mapping, with both adjacent guard pages unmapped. The complete 90-line KTest suite passed under QEMU TCG/q35/OVMF with one vCPU on both `-cpu max` and `-cpu qemu64`, with no failed diagnostics. The max-model run took longer than the initial four-minute harness limit; an extended run completed successfully. `max` passed AVX preservation; `qemu64` correctly skipped unsupported XSAVE/AVX checks. Captures are `phase4e-scheduler-stack-max-extended.serial.log` and `phase4e-scheduler-stack-qemu64.serial.log` in the session files directory. The scheduler stack is reclaimed after each completed `Run`; ARM64 stack support, AP startup and user-mode execution remain unimplemented/disabled.
