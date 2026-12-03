# MyOSProj — Bootloader Optimisation and Kernel Architecture Refactoring

## 1. Project context

MyOSProj is a custom operating system developed from scratch as a learning project, written primarily in modern C++ and architecture-specific Assembly, using the latest Microsoft Visual C++ compiler and Visual Studio.

Repositories:

- OS: https://github.com/TheEndHunter/MyOSProj
- UEFI firmware: https://github.com/TheEndHunter/OVMF_BIN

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

Use the existing QemuManager and ImageBuilder infrastructure rather than unnecessarily replacing them.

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

Validation for this checkpoint: Bootloader and Kernel x64 Debug builds both succeeded. The font asset was confirmed under `bin\x64\Debug\SYS\Assets\Fonts` and no longer appears under LIBS. A headless QEMU attempt with only EFI and SYS mounted remained running for 35 seconds, but produced no serial output; boot success is therefore unconfirmed. Release, ARM64 and Win32 builds were not validated.

Remaining Phase 1 work includes simplifying the UEFI file interface, reviewing runtime dependencies, completing project cleanup, and confirming boot behavior across supported configurations and QEMU.

## 18. Implementation checkpoint — Phase 2 / Phase 3 gate

Phase 2's boot-protocol implementation completed in `BootProtocol/BootInformation.h`, which was moved to `LibCommon/BootProtocol/BootInformation.h` during Phase 3. It remains the authoritative, UEFI-service-independent, fixed-width contract; the LibBoot and LibKernel headers are namespace aliases, and the UEFI compatibility header forwards to the same definition. The ABI uses magic `MYOSBOOT`, version 1, 8-byte alignment, fixed structure sizes and offsets, physical addresses for address fields except the explicitly virtual firmware descriptor address, and compile-time layout assertions. Readers require the exact version and accept append-only structures whose size is at least the known version-1 size.

Boot information now describes architecture, kernel image and entry point, current stack marker, optional page-table root, normalized memory-map address/count/size, reserved ranges, generic boot modules, optional framebuffer, ACPI/device-tree pointers, boot-device/partition identity, and optional kernel configuration. The currently available SYS font is carried as a required generic Font module. Device/partition identity and kernel configuration remain zero/unknown because the existing boot path does not expose those values.

The handoff keeps the raw EFI descriptor buffer separate from normalized output, preserves each descriptor's physical/virtual address, page count, raw firmware type and full attributes, and classifies usable, loader, boot-services, runtime, ACPI, MMIO, persistent, unusable and unaccepted memory. It reserves the kernel image, modules and their descriptors, boot-information buffers, both memory-map buffers, the active stack descriptor, and the descriptor containing the page-table root when available. The kernel page allocator now honors reserved ranges even when they overlap otherwise-usable memory. Memory-map growth reallocates buffers before retrying; an invalid map key triggers a fresh map read and immediate `ExitBootServices` retry without intervening allocation or firmware calls.

Validation for this checkpoint: Bootloader and Kernel x64 Debug builds succeeded after the protocol migration. The memory-region and reserved-range arrays are never written over the raw descriptor buffer. No Phase 3 work was started, and no commit or push was made. Runtime boot was not revalidated after this change; Release, Win32 and ARM64 configurations remain unvalidated.

Known limitations at the Phase 3 gate: the boot device and configuration fields are currently unknown/absent; CR3 is captured only for x86/x64, and only its containing descriptor is explicitly tagged as page tables. The current allocator still excludes all non-conventional firmware regions, so other firmware page-table backing remains unavailable to it; no page-table tree traversal or kernel-owned stack/page-table switch was introduced. The Phase 1 follow-up items above remain open and are not represented as completed by this Phase 2 checkpoint.

## 19. Implementation checkpoint — Phase 3 / Phase 4 gate

Phase 3 is complete. The authoritative boot ABI now lives in `LibCommon/BootProtocol/BootInformation.h`; LibBoot, LibKernel and UEFI compatibility headers include that definition. `LibCommon` now provides fixed-width aliases, checked arithmetic, alignment and little-endian helpers, a bounds-checked callback-based `BinaryReader`, and canonical PE and ELF32/ELF64 wire-format definitions. PE parser wrappers retain their environment-specific `FileHandle` constructors, and ELF parser classes remain in their owning libraries, so allocation and I/O stay outside the shared format layer.

The solution no longer orders Kernel after Bootloader. LibCPP no longer references UEFI, LibBoot no longer depends on LibCPP, and both Bootloader and Kernel link LibCPP directly. QemuRunner's solution dependencies are limited to Bootloader, ImageBuilder and Kernel; those projects bring in their own required library dependencies. LibCPP now provides the freestanding `memset` implementation shared by both executables, while CRT initialization and exit handling remain environment-specific. No hosted-runtime dependencies were introduced. The shared `BinaryReader` API is not yet wired into the existing PE/ELF parser implementations.

Validation for this checkpoint: LibKernel, LibBoot, Bootloader and Kernel x64 Debug builds succeeded. The PE/ELF layout assertions compile as part of those builds. Runtime boot, Release, Win32 and ARM64 were not revalidated. No commit or push was made. Phase 4 work has not started; this is the Phase 4 gate.

## 20. Phase 4 progress — physical pages and kernel heap

Phase 4 implementation has started. `PageAllocator` now has a physical-page-only API and serializes free-list allocation and release. A separate `KernelHeapAllocator` obtains multi-page arenas, supports aligned small-object allocation with block splitting/coalescing, and returns fully free secondary arenas to the page allocator. The kernel allocator facade now routes general allocations through the heap and retains explicit page allocation for page-aligned clients. The allocator singleton itself uses the heap rather than consuming a full page. Spin-lock contention uses x86/x64 pause hints and an ARM64 yield hint.

Validation: LibKernel and Kernel x64 Debug builds succeeded; `git diff --check` and LibKernel project XML parsing passed. `clang-cl` syntax checks passed for the changed allocator translation units and spin lock targeting ARM64. No runtime boot or allocator stress test was performed, and a full MSVC ARM64 project build was unavailable.

At this checkpoint, Phase 4 was not complete and the Phase 5 gate had not been reached. Virtual memory/page-table and TLB management, DMA allocation, process address spaces, ARM64 interrupt-controller support, and the remaining CPU, context-switch, syscall, privilege-transition, idle, and multiprocessor interfaces remained unimplemented; these limits are recorded in `docs/KERNEL_EXECUTION_ROADMAP.md`. No Phase 5 work, commit, or push had been performed at that checkpoint.

## 21. Phase 5 progress — partition devices, range reads and VFS

Phase 5 storage work has started. The partition parser now validates GPT header and entry-array CRCs, handles variable-sized GPT entries, checks partition bounds, and reports insufficient output capacity without partially writing results. Extended MBR chains are bounded. `PartitionBlockDevice` adapts a parent block device while restricting I/O to one partition.

FAT12 now has BPB and FAT-capacity validation, mount support, fixed-root short- and long-name lookup, packed 12-bit cluster decoding (including entries crossing a FAT-sector boundary), and file reads through the shared offset-based data path. FAT12, FAT16, FAT32 and exFAT file data reads support bounded ranges across partial sectors and cluster boundaries, with cycle detection for traversed non-contiguous file chains. FAT12/16/32 lookup validates LFN sequence order and checksums; nested FAT12/16/32 paths now traverse directory clusters with bounded loop detection, and the FAT driver exposes directory enumeration. Root-file lookup can return a cached `FATFileReference`; ESP file handles resolve the root entry when opened and then use that cached entry for direct range reads instead of allocating and rereading the whole file for every request. Existing full-file read APIs remain available. Mount and read scratch buffers support device block sizes from 512 through 4096 bytes.

A fixed-capacity VFS registry and mount table now dispatch file operations, metadata, enumeration and mount/unmount through filesystem drivers. Read-only FAT-family and Ext adapters are registered, and kernel storage discovery mounts recognized raw or partitioned volumes through the VFS under `\\volN` paths. Ext2 and clean Ext3 support inode/directory traversal, direct and indirect block mapping, sparse files and offset-based reads. The Ext4 subset additionally supports 64-bit block counts/group descriptors and extent-tree mapping. Unsupported feature flags, indexed directories, metadata checksums and filesystems requiring journal recovery are rejected; journal replay is not implemented. Both FAT12/16/32 and Ext expose directory enumeration. exFAT now also enumerates its root directory, validating assembled entry sets and bounding directory-chain traversal; nested exFAT lookup/enumeration remains unsupported. `ESP_FS_Context` now owns a generic mounted-filesystem context and dispatches opens, reads, metadata and directory checks through registered drivers rather than embedding `FATVolume`. No write operation is exposed by these read-only drivers.

Validation: LibKernel and Kernel x64 Debug builds succeeded in the current session. The user confirmed the code boots under QEMU. No host-side tests were added or run, per the user's direction; no filesystem-media scenario was separately verified in QEMU. No Release or ARM64 project build was performed.

Phase 5 remains in progress; the Phase 6 gate has not been reached and Phase 6 has not started. The legacy `ESP_FS_Context::EnumerateFiles` list-returning facade remains unsupported; the VFS directory enumeration API is available directly. exFAT nested paths remain unsupported, while root-file access and enumeration are available. Ext4 support is a deliberately limited subset: indexed directories, metadata checksums and journal recovery are unsupported. The kernel boot confirmation establishes a boot smoke check, not filesystem runtime coverage, so no complete filesystem-support claim is made. No commit or push was made.
