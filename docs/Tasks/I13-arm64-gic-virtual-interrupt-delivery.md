# I13 — ARM64 GIC virtual interrupt delivery

**Baseline:** `cf9b7fdf1d972720b37606ff4dd3be476ec403e8` | **Prerequisites:** I05, I09, I10 | **Wave:** 10 | **Status:** NOT_STARTED
**Architecture scope:** `paired_backend`; ARM64 only.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Plan and implement optional GIC virtualization support for an explicitly authorized ARM64 hypervisor or virtual interrupt consumer. Keep virtual delivery separate from ordinary physical interrupt handling. GICv4 physical interrupts and SER07 must work without touching virtualization interfaces or requiring a virtual CPU interface.

## Acceptance criteria

- [ ] Define the authorized consumer and execution context for virtual interrupt delivery; ordinary R3 code and drivers cannot program virtualization registers.
- [ ] Discover virtualization capabilities and security-state access from validated platform configuration, independently of the GIC revision. Do not access unavailable `ICH`/virtual CPU interface registers.
- [ ] Specify virtual interrupt ownership, injection/completion semantics, identifier mapping, synchronization, teardown, and failure behavior without conflating physical INTIDs with virtual dispatch identifiers.
- [ ] Preserve source-aware physical interrupt completion and prevent a virtual path from acknowledging or masking unrelated physical sources.
- [ ] Add capability-absent, invalid-state, and supported-delivery diagnostics; require runtime evidence on hardware/emulation that actually implements the selected virtual features.
- [ ] Keep virtual interrupt delivery optional and outside the SER07 prerequisite chain.

## Non-goals

This task does not implement basic GICv4 physical interrupts, LPI/ITS support, GICv5, or a general hypervisor. It must not repurpose higher exception levels for ordinary drivers.