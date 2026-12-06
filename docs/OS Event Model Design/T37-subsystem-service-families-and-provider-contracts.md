# T37 — Subsystem service families and provider contracts

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T21, T22, T26, T29  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Previous design enumerates network, graphics, audio, input, power, crypto, config, virtualization and other services; no complete providers audited for these families.

## Source anchors and likely edit scope
LibCommon/KernelABI/; System/Modules/ServiceRegistry.*; proposed R2 subsystem projects

## Implementation steps
1. Reserve catalogue IDs per 02-CATALOGUE.md; implement service discovery and provider version/capability query, with explicit NotSupported for missing provider. Do not create hundreds of fake syscall bodies.
2. For each family define independent wire contract and test provider: networking sockets; graphics/display/window; audio streams; input events; power/firmware; debug/diagnostics; configuration; crypto; resource quotas; virtualization. Use IPC for high-level operations and kernel-mediated hardware resources.
3. Split implementation into one agent ticket per family (T37-NET, -GFX, -AUD, -INP, -PWR, -DBG, -CFG, -CRYPTO, -RES, -VM). Each owns only its namespace/provider, includes bounded structures, authorization, lifecycle, timeout and negative tests. Do not claim hardware feature without driver/backend.
4. Use existing console/render context and storage providers only where their contracts allow; never publish kernel pointers or unrestricted firmware interfaces. Crypto uses vetted implementation; virtualization requires hardware isolation and core ownership of control state.
5. Keep provider test doubles separate from production registration. Publish availability based on actual runtime readiness.

## Acceptance tests / definition of done
- [ ] Discovery distinguishes absent, unavailable and ready provider; category collision denied.
- [ ] Each completed family has independent tests for invalid size, authorization, provider crash, cancellation and resource cleanup.
- [ ] Missing families return NotSupported, not success; core regression unchanged.

## Out of scope / safety boundary
This is a service-contract umbrella; full network stack/GPU/audio/hypervisor implementations are separate long-term projects.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
