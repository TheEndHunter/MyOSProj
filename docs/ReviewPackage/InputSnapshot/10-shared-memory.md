# Shared memory and lifetime

8 tasks; 0 verified. Canonical task specifications linked within each card.

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [H01 — Opaque shared memory object descriptor](tasks/H01-opaque-shared-memory-object-descriptor.md) | VERIFICATION_REQUIRED | 9 | x64, ARM64 | M05, O02, O05 |
| [H02 — Unique process participant and reverse index](tasks/H02-unique-process-participant-and-reverse-index.md) | VERIFICATION_REQUIRED | 10 | x64, ARM64 | H01 |
| [H03 — Map, borrow and revoke shared memory](tasks/H03-map-borrow-and-revoke-shared-memory.md) | VERIFICATION_REQUIRED | 11 | x64, ARM64 | H02, M05, O05 |
| [H08 — Conservative cross-runtime strong ownership cycle checks](tasks/H08-conservative-cross-runtime-strong-ownership-cycle-checks.md) | VERIFICATION_REQUIRED | 11 | x64, ARM64 | H02, O05 |
| [H04 — Owner exit and explicit release recovery](tasks/H04-owner-exit-and-explicit-release-recovery.md) | VERIFICATION_REQUIRED | 12 | x64, ARM64 | H03, S06 |
| [H07 — Exclusive buffer ownership transfer](tasks/H07-exclusive-buffer-ownership-transfer.md) | VERIFICATION_REQUIRED | 12 | x64, ARM64 | H03, O04 |
| [H05 — Bounded kernel custodianship](tasks/H05-bounded-kernel-custodianship.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | H04, O04, S03, S04 |
| [H06 — Secure reclamation and quarantine](tasks/H06-secure-reclamation-and-quarantine.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | H05, F11 |
