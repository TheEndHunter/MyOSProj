# T24 — Validated executable module loading and signatures

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T10, T20, T21  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Boot and image parsing exist; no audited dynamic event module loader. Custom ABI tags are proposed in prior design.

## Source anchors and likely edit scope
FileTypes/PE/; FileTypes/ELF/; LibCommon/Executable/; FileSystem/VirtualFileSystem.*; proposed System/Modules/ModuleLoader.*

## Implementation steps
1. Implement module image reader over existing VFS/boot module bytes; validate image machine, format, section ranges, relocations, imports and entry before mapping. Initially one supported native PE format; ELF may be separate follow-up.
2. Define signed manifest binding exact image bytes/hash, module identity and requested capabilities. Use vetted freestanding-compatible crypto implementation or verified platform primitive; no homegrown signature algorithm. Validate trust anchor, signer policy, revocation/expiry rules and signed bytes before executable mapping. If dependency unavailable, dynamic privileged loading remains disabled.
3. Allocate private writable staging memory, apply relocations/import resolution against versioned exported kernel API allowlist, then enforce RX/RW NX mappings and instruction sync. No raw kernel symbol resolution.
4. Resolve declared dependencies with bounded graph/cycle checks; module initialization at passive context; failure rolls back registrations, resources, references and mappings.
5. For R2 load via process loader/IPC rather than native kernel callback. Implement test module with minimal lifecycle and one approved service; do not accept unsigned R0/R1 except immutable built-in test provider policy.

## Acceptance tests / definition of done
- [ ] Malformed image, bad signature, wrong architecture, missing import, dependency cycle and failed init rollback tests.
- [ ] Valid signed test module maps with W^X, registers only granted service and unloads without leaked pages.
- [ ] Unsigned/modified image cannot execute privileged code; unsupported format explicit.

## Out of scope / safety boundary
Do not modify bootloader format or treat PE subsystem/ELF OSABI as authorization.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
