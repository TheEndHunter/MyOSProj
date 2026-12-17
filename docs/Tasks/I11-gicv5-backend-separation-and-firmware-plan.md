# I11 — GICv5 backend separation and firmware plan

**Baseline:** `cf9b7fdf1d972720b37606ff4dd3be476ec403e8` | **Prerequisites:** I09 | **Wave:** 9 | **Status:** NOT_STARTED
**Architecture scope:** `architecture_planning`; ARM64 only.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Produce a bounded design for future GICv5 discovery and backend integration. Current code must not attempt GICv5 register accesses, reinterpret it as GICv3/GICv4, or silently fall back after firmware identifies an unsupported controller. This is a planning task, not authorization to begin GICv5 implementation.

## Required design outputs

- [ ] Cite the applicable official Arm GICv5 architecture and component specifications and identify the exact revision scope reviewed.
- [ ] Describe GICv5 component, CPU-interface, interrupt-routing, and ITS-model differences that require a separate native backend rather than reuse of the GICv3 MMIO path.
- [ ] Define how firmware identifies the controller and exposes register windows, redistributor/CPU-interface resources, interrupt ranges, and security constraints. Identify any ACPI/FDT binding updates needed without weakening validation of existing GICv2/GICv3 inputs.
- [ ] Specify capability discovery separately from architecture revision and from implemented/enabled features. Define explicit unsupported and malformed-firmware behavior.
- [ ] Define how a future backend reuses the common dispatcher, source-aware completion, timer ownership, and source/vector separation without exposing raw controller programming to drivers.
- [ ] List architecture-specific test hardware/emulator requirements, baseline compatibility regressions, and acceptance criteria. State that this work is not a SER07 prerequisite.
- [ ] Make no implementation or runtime-support claim until a separately assigned implementation task passes its own builds and runtime tests.

## References

- [Arm GIC Architecture Specification IHI 0069 Rev H](https://support.arm.com/documentation/ihi0069/h/?lang=en) covers GICv3/v4, not GICv5.
- [Arm GICv5 component overview](https://support.arm.com/documentation/111471/0100/GICv5-Fundamentals/GIC-components).
- [Arm GIC overview](https://developer.arm.com/dev2/Architectures/Generic%20Interrupt%20Controller).