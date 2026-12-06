# Shared memory and ownership

Read [Agent contract](AGENT-CONTRACT.md) and [Baseline](BASELINE.md). Assign one task per agent; prerequisites must be completed and validated before integration.

| ID | Task | Prerequisites | Wave |
|---|---|---|---:|
| H01 | [Opaque shared memory object descriptor](tasks/H01-opaque-shared-memory-object-descriptor.md) | M05, O02, O05 | 9 |
| H02 | [Unique process participant and reverse index](tasks/H02-unique-process-participant-and-reverse-index.md) | H01 | 10 |
| H03 | [Map, borrow and revoke shared memory](tasks/H03-map-borrow-and-revoke-shared-memory.md) | H02, M05, O05 | 11 |
| H04 | [Owner exit and explicit release recovery](tasks/H04-owner-exit-and-explicit-release-recovery.md) | H03, S06 | 12 |
| H05 | [Bounded kernel custodianship](tasks/H05-bounded-kernel-custodianship.md) | H04, O04, S03, S04 | 13 |
| H06 | [Secure reclamation and quarantine](tasks/H06-secure-reclamation-and-quarantine.md) | H05, F11 | 14 |
| H07 | [Exclusive buffer ownership transfer](tasks/H07-exclusive-buffer-ownership-transfer.md) | H03, O04 | 12 |
| H08 | [Conservative cross-runtime strong ownership cycle checks](tasks/H08-conservative-cross-runtime-strong-ownership-cycle-checks.md) | H02, O05 | 11 |

## Implementation checklist

- [ ] [H01 — Opaque shared memory object descriptor](tasks/H01-opaque-shared-memory-object-descriptor.md)
- [ ] [H02 — Unique process participant and reverse index](tasks/H02-unique-process-participant-and-reverse-index.md)
- [ ] [H03 — Map, borrow and revoke shared memory](tasks/H03-map-borrow-and-revoke-shared-memory.md)
- [ ] [H04 — Owner exit and explicit release recovery](tasks/H04-owner-exit-and-explicit-release-recovery.md)
- [ ] [H05 — Bounded kernel custodianship](tasks/H05-bounded-kernel-custodianship.md)
- [ ] [H06 — Secure reclamation and quarantine](tasks/H06-secure-reclamation-and-quarantine.md)
- [ ] [H07 — Exclusive buffer ownership transfer](tasks/H07-exclusive-buffer-ownership-transfer.md)
- [ ] [H08 — Conservative cross-runtime strong ownership cycle checks](tasks/H08-conservative-cross-runtime-strong-ownership-cycle-checks.md)
