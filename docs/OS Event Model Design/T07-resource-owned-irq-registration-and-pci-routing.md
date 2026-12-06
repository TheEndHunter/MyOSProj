# T07 — Resource-owned IRQ registration and PCI routing

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T06  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Existing registry stores one raw function/context per vector, counts active callbacks and waits in unregister; AHCI uses IRQ path. No public resource owner handle.

## Source anchors and likely edit scope
LibKernel/System/Interrupts/InterruptDispatcher.*; InterruptArchitecture.*; System/IO/Drivers/Ahci.*; PciEcam.*; proposed InterruptResources.*

## Implementation steps
1. Add opaque IRQ resource handle bound to kernel-assigned device and source descriptor; register only while masked, verify owner and required access. Reject duplicates, reserved sources and unowned vectors.
2. Migrate AHCI to allocate/register/mask/unregister through resource APIs, preserving existing MSI behavior and DMA ownership. Audit all RegisterHandler callers (including tests and PS2) and migrate or explicitly mark core-only.
3. Add xAPIC destination validation; implement IOAPIC routing from validated firmware entries where present, MSI allocation and MSI-X only when PCI table bounds and mapping are validated. Split MSI-X to T27 if necessary; unsupported features return explicit status.
4. On unregister stop new dispatch, mask device/controller, wait at passive context without lock, drain active references and release vector only after quiescence. Self-unregister returns Busy/WouldDeadlock or queues a deferred request; never spin forever.
5. For shared level IRQs use bounded subscriber list and handled/not-handled result; leave unimplemented if current backend cannot support sharing safely.

## Acceptance tests / definition of done
- [ ] Ownership/duplicate/invalid vector rejection; callback cannot unregister itself synchronously.
- [ ] Repeated bind/unbind, forced active callback, rollback and exhaustion tests.
- [ ] AHCI interrupt and read diagnostics pass on both CPU models; no IRQ after resource release.

## Out of scope / safety boundary
No R2 raw vector access; no MSI-X success claims without tests.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
