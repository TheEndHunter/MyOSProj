# T20 — Core module manifest, trust and registration policy

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T01, T02  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Current capability enum has FileRead, FileWrite, BlockDeviceAccess, DeviceControl, ProcessCreate, MemoryMap, NetworkAccess; policy/grants scoped and expiring, no default grant. R0/R1/R2 design not yet embodied by existing RestrictedMode/UserMode.

## Source anchors and likely edit scope
proposed LibKernel/System/Modules/ModuleManifest.h, ModuleRegistry.*; System/Processes/ProcessManager.h, SecurityManager.*; LibCommon/KernelABI/

## Implementation steps
1. Define explicit module trust category R0/R1/R2 separate from hardware mode, caller ABI and scheduler priority. R0/R1 native bitness on x64/ARM64/RISC-V64, x86 native 32-bit; R2 can be 32-bit only through supported compatibility/IPC.
2. Define versioned manifest: size, module UUID/identity, architecture, bitness, ABI version, trust request, residency, dependencies, requested capabilities, declared service/IRQ/event claims and signature metadata. Bound all counts and ranges; reject duplicate/unknown critical fields.
3. Extend existing SecurityManager model with scoped module identities/grants or a shared internal authorization primitive; do not treat declaration, signature or image category as grant. Policy controls allowed provider, resource, operation and expiry.
4. Add internal authorization check for registration and invocation; revalidate at side effect or pin scoped authority under documented revocation semantics. Use KernelClock internally and fail closed if unavailable. Never accept caller clock or identity.
5. Require trusted signature policy for sensitive R0/R1 capabilities; implement verifier interface with trusted key/chain policy and fail-closed stub until real verifier T24. Allow built-in test modules via explicit kernel trust, not unsigned dynamic images.
6. Document core-only descriptor/page/syscall/vector ownership and limits of same-ring trust: API rules cannot enforce against malicious native R0 code; R1 must be isolated if hard enforcement is required.

## Acceptance tests / definition of done
- [ ] Bad version, truncated/overflowing manifest, wrong bitness, unauthorized category, invalid signature policy and expired/revoked grant denied.
- [ ] No R2 registration of raw callback; no self-grant; no trust escalation from PE/ELF headers.
- [ ] Existing process capability tests pass.

## Out of scope / safety boundary
No executable loading, cryptographic algorithm implementation or new hardware privilege level.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
