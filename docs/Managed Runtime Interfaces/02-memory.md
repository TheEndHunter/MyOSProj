# Virtual memory and allocation

Read [Agent contract](AGENT-CONTRACT.md) and [Baseline](BASELINE.md). Assign one task per agent; prerequisites must be completed and validated before integration.

| ID | Task | Prerequisites | Wave |
|---|---|---|---:|
| M01 | [Virtual address range reservation](tasks/M01-virtual-address-range-reservation.md) | B01 | 2 |
| M02 | [Commit, decommit and protection changes](tasks/M02-commit-decommit-and-protection-changes.md) | M01 | 3 |
| M03 | [Guarded kernel stacks](tasks/M03-guarded-kernel-stacks.md) | M01 | 3 |
| M04 | [Safe user memory copy primitives](tasks/M04-safe-user-memory-copy-primitives.md) | M02 | 4 |
| M05 | [Refcounted physical backing for shared mappings](tasks/M05-refcounted-physical-backing-for-shared-mappings.md) | M02 | 4 |
| M06 | [Executable publication and instruction cache sync](tasks/M06-executable-publication-and-instruction-cache-sync.md) | M05 | 5 |
| M07 | [Remove identity-map lifetime assumptions](tasks/M07-remove-identity-map-lifetime-assumptions.md) | M02 | 4 |

## Implementation checklist

- [ ] [M01 — Virtual address range reservation](tasks/M01-virtual-address-range-reservation.md)
- [ ] [M02 — Commit, decommit and protection changes](tasks/M02-commit-decommit-and-protection-changes.md)
- [ ] [M03 — Guarded kernel stacks](tasks/M03-guarded-kernel-stacks.md)
- [ ] [M04 — Safe user memory copy primitives](tasks/M04-safe-user-memory-copy-primitives.md)
- [ ] [M05 — Refcounted physical backing for shared mappings](tasks/M05-refcounted-physical-backing-for-shared-mappings.md)
- [ ] [M06 — Executable publication and instruction cache sync](tasks/M06-executable-publication-and-instruction-cache-sync.md)
- [ ] [M07 — Remove identity-map lifetime assumptions](tasks/M07-remove-identity-map-lifetime-assumptions.md)
