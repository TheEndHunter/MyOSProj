# Build, boot and tooling

9 tasks; 6 verified. Canonical task specifications linked within each card.

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [B01 — Restore reproducible build matrix](tasks/B01-restore-reproducible-build-matrix.md) | VERIFIED | 1 | x64, ARM64 | — |
| [B02 — Automate kernel regression captures](tasks/B02-automate-kernel-regression-captures.md) | VERIFIED | 2 | x64 | — |
| [B03 — Fix ARM64 EFI build and boot baseline](tasks/B03-fix-arm64-efi-build-and-boot-baseline.md) | VERIFIED | 2 | ARM64 | — |
| [B04 — Audit boot handoff and optional resources](tasks/B04-audit-boot-handoff-and-optional-resources.md) | VERIFIED | 2 | x64, ARM64 | — |
| [B05 — Freestanding CRT and dependency audit](tasks/B05-freestanding-crt-and-dependency-audit.md) | VERIFIED | 2 | x64, ARM64 | — |
| [B06 — Abstract virtual machine runner backend](tasks/B06-abstract-virtual-machine-runner-backend.md) | VERIFICATION_REQUIRED | 3 | x64, ARM64 | — |
| [B09 — Automate ARM64 kernel regression captures](tasks/B09-automate-arm64-kernel-regression-captures.md) | VERIFIED | 3 | ARM64 | — |
| [B07 — Add VirtualBox x64 runner backend](tasks/B07-add-virtualbox-x64-runner-backend.md) | VERIFICATION_REQUIRED | 4 | x64 | B06 |
| [B08 — Produce reusable deterministic VM disk images](tasks/B08-produce-reusable-deterministic-vm-disk-images.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | F01 |
