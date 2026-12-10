# MyOSProj — updated implementation work packages

Checkpoint: `deedcfe96bd7508e6f178dcd3c72f38d84635527` — 10 December 2026, 18:54:48 UTC.

**163 tasks · 11 VERIFIED · 152 VERIFICATION_REQUIRED · 21 dependency waves · 11 currently prerequisite-ready.** 52 task IDs added since the 111-task pack; all original IDs retained.

## Important: repository is now the source of truth

Your project has already consolidated the planning documents into `docs/Tasks/` plus `docs/task-manifest.json` schema v2. This archive is a **refreshed review and assignment companion**, not a byte-for-byte clone of that tree. The canonical task Markdown and manifest have more complete source-document provenance and per-architecture evidence. Each local task card links its exact canonical file and preserves the current dependency/wave/scope/status. Earlier detailed task notes are retained where useful and subordinated to the canonical task; new briefs summarize scope. The local `task-manifest.json` is a read-only projection, not a drop-in schema-v2 replacement. Do not copy it over your repository manifest.

For exact authoritative offline docs, run [export-canonical-docs.ps1](export-canonical-docs.ps1) from your local repository checkout. It exports `docs/` at the reviewed commit using `git archive` without changing the working tree; no network needed when that commit is present. This avoids maintaining conflicting copies.

## Start here

[Baseline](BASELINE.md) · [Agent contract](AGENT-CONTRACT.md) · [Checkpoint gates](CHECKPOINTS.md) · [All tasks](ALL-TASKS.md) · [Dispatch manifest](task-manifest.json).

## Next assignable tasks

All below have verified manifest prerequisites, but still need current-source verification. Do not assign parallel edits to overlapping code. Recommended core path: M08, I06, S01; then I07, M09 and S02 when dependencies pass. O01, L01 and B06 can proceed independently with separate edit scopes.

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [L01 — Common executable image contract](tasks/L01-common-executable-image-contract.md) | VERIFICATION_REQUIRED | 2 | x64, ARM64 | — |
| [O01 — Common kernel status and compact ABI definitions](tasks/O01-common-kernel-status-and-compact-abi-definitions.md) | VERIFICATION_REQUIRED | 2 | x64, ARM64 | — |
| [B06 — Abstract virtual machine runner backend](tasks/B06-abstract-virtual-machine-runner-backend.md) | VERIFICATION_REQUIRED | 3 | x64, ARM64 | — |
| [F01 — Deterministic disk image and AHCI read validation](tasks/F01-deterministic-disk-image-and-ahci-read-validation.md) | VERIFICATION_REQUIRED | 3 | x64, ARM64 | — |
| [S01 — Persistent kernel idle and worker execution](tasks/S01-persistent-kernel-idle-and-worker-execution.md) | VERIFICATION_REQUIRED | 3 | x64, ARM64 | — |
| [I03 — NMI and fatal exception diagnostics](tasks/I03-nmi-and-fatal-exception-diagnostics.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | — |
| [I06 — Execution-context tracking and dispatch rules](tasks/I06-execution-context-tracking-and-dispatch-rules.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | — |
| [M05 — Refcounted physical backing for shared mappings](tasks/M05-refcounted-physical-backing-for-shared-mappings.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | — |
| [M07 — Remove identity-map lifetime assumptions](tasks/M07-remove-identity-map-lifetime-assumptions.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | — |
| [M08 — Migrate BSP RSP0 and IST stacks](tasks/M08-migrate-bsp-rsp0-and-ist-stacks.md) | VERIFICATION_REQUIRED | 4 | x64 | — |
| [P07 — Legacy x86 scope and RISC-V64 bootstrap plan](tasks/P07-legacy-x86-scope-and-risc-v64-bootstrap-plan.md) | VERIFICATION_REQUIRED | 4 | x86, RISCV64 | — |

## Workstreams

| Document | Tasks | Verified |
|---|---:|---:|
| [Build, boot and tooling](01-build-boot.md) | 9 | 6 |
| [Virtual memory and guarded stacks](02-memory.md) | 9 | 3 |
| [Interrupts and exceptions](03-interrupts.md) | 8 | 2 |
| [Scheduler and kernel workers](04-scheduling.md) | 9 | 0 |
| [User execution and syscall services](05-user-syscalls.md) | 11 | 0 |
| [SMP and architecture](06-smp.md) | 8 | 0 |
| [Storage, DMA and VFS](07-storage.md) | 14 | 0 |
| [Executable loading and ABI](08-executables.md) | 8 | 0 |
| [Objects, handles and security](09-objects.md) | 9 | 0 |
| [Shared memory and lifetime](10-shared-memory.md) | 8 | 0 |
| [IPC and transition context](11-ipc.md) | 4 | 0 |
| [Driver/module management](12-drivers.md) | 19 | 0 |
| [Type registry and interop](13-types.md) | 8 | 0 |
| [Managed runtime and GC](14-managed-runtime.md) | 14 | 0 |
| [Compatibility and future work](15-future-compatibility.md) | 14 | 0 |
| [Service family providers](16-providers.md) | 10 | 0 |
| [Integration gates](17-integration.md) | 1 | 0 |

## One-task prompt

Implement only task `<ID>` from `docs/Tasks/` at the current checkout. Read the repository agent contract and manifest entry; check prerequisite and per-architecture evidence. Verify existing implementation first; make only missing scoped changes. Run applicable acceptance tests, record provenance and gaps, and update the task, manifest, index and roadmap together. Do not push without approval.

## Review limitations

The current GitHub commit, manifest, change history, relevant task records and roadmaps were inspected via the GitHub connector. The full repository could not be exported directly to this container (network unavailable), so the local archive is a derived companion rather than a verbatim copy of all source docs; use the included exporter for exact files. No builds were rerun and no repository changes made. The timer-preemption failure on qemu64 followed by a passing isolated rerun is preserved as an unresolved regression concern, not a new canonical task or a claimed fix.
