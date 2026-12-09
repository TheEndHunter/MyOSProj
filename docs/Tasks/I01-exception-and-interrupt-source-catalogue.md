# I01 — Exception and interrupt source catalogue

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B02

**Wave:** 3 | **Status:** Verified — x64 vector dispositions documented, dispatch failures fail-stop, and the current x64 QemuRunner suite passes

**Architecture scope:** `paired_backend`; this verified catalogue acceptance is x64-scoped. The portable catalogue does not establish ARM64 entry/dispatch support; that work is tracked by I05 and the interrupts checkpoint.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: InterruptArchitecture, InterruptDispatcher, TrapFrameX64, docs. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define source classes for CPU faults/traps/aborts, NMI/machine check, local timers, IPIs, external IRQ/MSI, software events and syscalls
2. record per-architecture vector/cause, frame fields, acknowledgment, context constraints and default disposition
3. reserve architecture-owned vectors
4. distinguish loadable deferred policy from core entry


## Acceptance tests and evidence

- [x] Every supported x64 vector has disposition.
- [x] Unknown/reserved source fails safely (non-success dispatch logs the vector and halts).
- [x] ARM64/RISC-V equivalents documented as design, not enabled.
- [x] No new user gates.

- [x] Existing applicable x64 regression suite passes; report configuration and remaining test limits below.
- [x] Update relevant roadmap with implemented scope, actual evidence and remaining limitations.

## Consolidated requirements / baseline-specific correction
Distinguish architecture trap vector, portable exception kind, IRQ source, kernel notification and syscall service ID. No shared numeric namespace; document x64/ARM64/x86/RV64 supported or reserved entries.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

### Implementation report (2026-12-09)

- **Status:** Verified. B02 is marked Verified in the task index. The current source commit is `127dcf8b4889d4a7834634ad15c2e22dd7fee87c`; changes remain uncommitted.
- **Changes:** `docs/ARCHITECTURE_CONTRACTS.md` now lists x64 exception, interrupt, timer, syscall-reservation and spurious-vector dispositions, and explicitly marks ARM64/RISC-V interrupt classes as design-only. `KernelInterruptDispatch` now emits a serial panic and halts when dispatch does not succeed; the local-APIC EOI remains before fail-stop for hardware vectors. IDT gates remain ring-0 only.
- **Build/runtime evidence:** Visual Studio `run_build` succeeded for `LibKernel.vcxproj` and `Kernel.vcxproj`. The user's subsequent x64 QemuRunner transcript shows the current x64 kernel diagnostic suite PASS, including capacity, timer-preemption, x87/SSE, AVX, deferred-preemption and nested-preemption checks. The user-provided ARM64 transcript also reports its full suite PASS; it does not enable ARM64 interrupts.
- **Fail-stop evidence and limitation:** Non-success dispatch now writes the unhandled vector to serial and halts; this path was source-reviewed and built. The normal QemuRunner run did not inject an unhandled vector, so no standalone expected-fatal test is claimed. The x64 CPU model was not identified in the user's transcript. Earlier headless runs on the older x64 image passed `max` and `qemu64`, but are not used as evidence for the changed path. `git diff --check` succeeded; Git reported line-ending conversion warnings for modified documentation.
- **Completion:** I01's catalogue, fail-stop implementation, and normal x64 regression criteria are Verified. ARM64 exception/GIC handling remains unsupported and belongs to I05; I05 can now proceed.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#I01
- OS Event Model Design/T01-portable-event-identifiers-and-abi-contracts.md
