# T33 — Filesystem and storage service adapter

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T12, T20, T29  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
VFS and partition/FAT12/Ext2/exFAT diagnostics passed per roadmap. Broader Phase 5 remains open; no user-visible file syscall implementation.

## Source anchors and likely edit scope
FileSystem/VirtualFileSystem.*; FileHandle.*; System/IO/BlockDevice.h; System/IO/Drivers/Ahci.*; SyscallDispatcher.*

## Implementation steps
1. Adapt existing VFS handles to opaque per-process file/volume handles. Expose FileOpen/Close/Read/Seek/Query and DirectoryEnumerate only where backend supports them; validate UTF/path bounds, access mode and checked offsets.
2. Authorize path/resource operations under existing FileRead/FileWrite/BlockDeviceAccess capabilities; resolve canonical target before access and avoid path traversal/alias bypass. Restrict raw block operations to privileged assigned resource.
3. Copy user buffers safely, chunk I/O, return explicit partial byte counts/status. Handle close while in-flight and process exit.
4. Add FileWrite/Flush/Rename/Delete/Mount only once backend semantics, write support and policy exist; return NotSupported otherwise. Do not invent ext4 or write support.
5. Use controlled read-only disk fixtures initially; no change to existing filesystem driver contracts without separate tests.

## Acceptance tests / definition of done
- [ ] User program opens/reads expected file, seeks and closes; denied path, invalid buffer, EOF/partial read and stale handle tested.
- [ ] Existing partition/FAT/Ext/exFAT/VFS and AHCI tests pass.
- [ ] Unsupported writes or filesystem features explicitly rejected.

## Out of scope / safety boundary
No new full filesystem implementation; track Phase 5 separately.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
