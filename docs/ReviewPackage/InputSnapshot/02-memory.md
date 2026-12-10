# Virtual memory and guarded stacks

9 tasks; 3 verified. Canonical task specifications linked within each card.

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [M01 — Virtual address range reservation](tasks/M01-virtual-address-range-reservation.md) | VERIFIED | 2 | x64, ARM64 | — |
| [M02 — Commit, decommit and protection changes](tasks/M02-commit-decommit-and-protection-changes.md) | VERIFIED | 3 | x64, ARM64 | — |
| [M03 — Guarded kernel stacks](tasks/M03-guarded-kernel-stacks.md) | VERIFIED | 3 | x64, ARM64 | — |
| [M05 — Refcounted physical backing for shared mappings](tasks/M05-refcounted-physical-backing-for-shared-mappings.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | — |
| [M07 — Remove identity-map lifetime assumptions](tasks/M07-remove-identity-map-lifetime-assumptions.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | — |
| [M08 — Migrate BSP RSP0 and IST stacks](tasks/M08-migrate-bsp-rsp0-and-ist-stacks.md) | VERIFICATION_REQUIRED | 4 | x64 | — |
| [M09 — Move scheduler dispatcher onto a guarded stack](tasks/M09-move-scheduler-dispatcher-onto-a-guarded-stack.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | S01 |
| [M06 — Executable publication and instruction cache sync](tasks/M06-executable-publication-and-instruction-cache-sync.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | M05 |
| [M04 — Safe user memory copy primitives](tasks/M04-safe-user-memory-copy-primitives.md) | VERIFICATION_REQUIRED | 6 | x64, ARM64 | I07 |
