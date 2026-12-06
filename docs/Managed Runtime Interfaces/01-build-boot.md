# Build, boot and regression validation

Read [Agent contract](AGENT-CONTRACT.md) and [Baseline](BASELINE.md). Assign one task per agent; prerequisites must be completed and validated before integration.

| ID | Task | Prerequisites | Wave |
|---|---|---|---:|
| B01 | [Restore reproducible build matrix](tasks/B01-restore-reproducible-build-matrix.md) | — | 1 |
| B02 | [Automate kernel regression captures](tasks/B02-automate-kernel-regression-captures.md) | B01 | 2 |
| B03 | [Fix ARM64 EFI build and boot baseline](tasks/B03-fix-arm64-efi-build-and-boot-baseline.md) | B01 | 2 |
| B04 | [Audit boot handoff and optional resources](tasks/B04-audit-boot-handoff-and-optional-resources.md) | B01 | 2 |
| B05 | [Freestanding CRT and dependency audit](tasks/B05-freestanding-crt-and-dependency-audit.md) | B01 | 2 |

## Implementation checklist

- [ ] [B01 — Restore reproducible build matrix](tasks/B01-restore-reproducible-build-matrix.md)
- [ ] [B02 — Automate kernel regression captures](tasks/B02-automate-kernel-regression-captures.md)
- [ ] [B03 — Fix ARM64 EFI build and boot baseline](tasks/B03-fix-arm64-efi-build-and-boot-baseline.md)
- [ ] [B04 — Audit boot handoff and optional resources](tasks/B04-audit-boot-handoff-and-optional-resources.md)
- [ ] [B05 — Freestanding CRT and dependency audit](tasks/B05-freestanding-crt-and-dependency-audit.md)
