# I10 — GICv3.1 and GICv4 physical interrupt capability support

**Baseline:** `cf9b7fdf1d972720b37606ff4dd3be476ec403e8` | **Prerequisites:** I02, I05, I09 | **Wave:** 8 | **Status:** PARTIAL - implementation and builds complete; extended-range and GICv4 runtime verification remain open.
**Architecture scope:** `paired_backend`; ARM64 only.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Extend the existing ARM64 GICv3-family backend to discover and use supported GICv3.1-3.3 and GICv4.0-4.2 physical-interrupt capabilities. Preserve the current GICv2 and baseline GICv3 behavior. A GICv4 controller must support ordinary physical interrupts without requiring virtual interrupt delivery. Do not implement GICv5, LPI/ITS delivery, or virtual interrupt delivery in this task.

## Acceptance criteria

- [x] Represent architectural revision separately from discovered, mapped, accessible, and enabled feature capabilities. Validate ACPI/FDT descriptions and register-region lengths before access; unsupported capabilities return an explicit unsupported status.
- [x] Preserve the full hardware INTID in `UINT32` controller/source paths and keep it distinct from software dispatch vectors. Validate each source class and reject reserved/special IDs 1020-1023, gaps, and IDs outside the implemented capability range.
- [ ] Preserve SGIs, core-owned timer PPIs, and ordinary SPIs. EPPI 1056-1119 and ESPI 4096-5119 register-bank paths are implemented and capability-gated, but have no runtime evidence on the available emulator.
- [x] Discover distributor and redistributor feature fields needed for extended ranges. Validate firmware-described regions, frame size and stride, use BSP affinity, gate optional register access, and preserve the timer and source-aware acknowledgment paths.
- [x] Establish a kernel-owned physical-source priority policy using discovered priority capabilities. The GICv3 runtime preserves timer behavior; arbitrary driver priorities are not exposed.
- [x] Keep capability-specific security-state and CPU-interface constraints explicit. GICD_CTLR.DS selects ARE_NS when security extensions are enabled and ARE when DS=1; the latter avoids writing the RES0 ARE_NS bit. No LPI, ITS, or virtual-interface capability is inferred from the major revision.
- [ ] Keep GICv4 physical interrupt setup independent of GICv4 virtual-interrupt facilities. The backend uses the physical distributor/redistributor path only, but GICv4 runtime initialization is blocked before GIC discovery in the current QEMU profile.
- [x] Add boundary and capability diagnostics for INTID classes, reserved IDs, optional feature consistency, and preservation of GICv2/v3 behavior.
- [x] Build all four x64/ARM64 Debug/Release configurations and run x64 max/qemu64 plus ARM64 GICv2/GICv3 baseline/no-framebuffer profiles. GICv4 baseline/no-framebuffer attempts failed at the earlier VMM gate and are documented as blocked before GIC selection; no timer/storage/serial GICv4 claims are made.
- [x] Keep I12 LPI/ITS, I13 virtual delivery, and I11 GICv5 separate. SER07 remains gated on I10 verification.

## Validation and status rules

Record source revision and diff hash, build configuration, boot artifact hashes, firmware/controller identity, exact commands, runtime profile, and retained captures. Distinguish implemented, build-verified, and runtime-verified capability support. If an extended range or GICv4 path cannot be exercised on available hardware, leave that capability unvalidated and do not promote the task to fully verified.

## Implementation and evidence (2026-12-15)

- Source revision: `cf9b7fdf1d972720b37606ff4dd3be476ec403e8`; source diff SHA-256: `58D88998C9AEB002FD5183C61F47FC4DD4035E49CA3CBE42015DF481941BAA36`. The working tree was dirty; the same source snapshot was used for the final captures.
- Implementation adds a GIC capability snapshot, INTID-class validation, checked register-bank offset/mapped-range handling, capability-gated EPPI/ESPI discovery and operations, priority-width discovery, and extended-ID dispatch/EOI handling. `GICD_CTLR.DS` is now handled explicitly: when DS=1, ARE_NS is RES0 and the single-state ARE bit is selected. GICv2 configuration remains unchanged.
- Native Visual Studio 18.14 MSBuild: all four configurations passed using the `VsDevCmd.bat` and `MSBuild MyOSProj.slnx` commands recorded in each capture's `result.json`. Existing warnings were observed and left unchanged as unrelated.

| Build | Kernel.bin SHA-256 | EFI boot image SHA-256 |
|---|---|---|
| x64 Debug | `55B28160544BFEE01DB047C0D1EC27C3AF24F3BC00BC8D14EECDD0AF429ECCB8` | `96183E1456C106112ABDA812ACA17DF91E0C55F5D489A3B485315F7618773715` |
| x64 Release | `70305C82E8B9BA070E86452B52F2AF06DF60939659D379541FA379AD9850DBCD` | `FAD928C09AE619D7C2C5AAFF36230256F0DE289C0C24454B56DC1B1771425BDD` |
| ARM64 Debug | `142EF9428C9B7AFE32689D7A320CC78459742A702F30399B16FA8D1E79289AD9` | `87809EB518FFB07F574DDCD6B947DD0CA8979DAA72B740A0C413194CA1D4A0ED` |
| ARM64 Release | `4DA47E036260048102B3473DECBC2F36B6DEEDD5DA39943F49C1CAC5F08B41CA` | `8EBD70A4F6A5D5529812494725B5F51A514CE887820CE9AAB2F5FCB635A07C78` |

- Regression harness self-tests passed. Runtime used QEMU `11.1.0 (v11.1.0-12130-ge470268ff4)` under TCG. Exact resolved commands and serial logs are retained under `%LOCALAPPDATA%\MyOSProj\KernelRegression\I10-current-source-20261215`.

| Runtime profile | Result | Counts (PASS/SKIP/FAIL) | Retained capture |
|---|---|---:|---|
| x64 Debug, max | PASS | 164/2/0 | `20261215-174102-986-max-40c4f071` |
| x64 Debug, qemu64 | PASS | 160/6/0 | `20261215-174137-249-qemu64-4ab4387b` |
| ARM64 GICv2 baseline | PASS | 128/1/0 | `arm64-baseline-gicv2-20261215-174202-151-f45d467a` |
| ARM64 GICv2 no-framebuffer | PASS | 127/1/0 | `arm64-no-framebuffer-gicv2-20261215-174218-467-a29f35a3` |
| ARM64 GICv3 baseline | PASS | 128/1/0 | `arm64-baseline-gicv3-20261215-173832-398-f59eda88` |
| ARM64 GICv3 no-framebuffer | PASS | 127/1/0 | `arm64-no-framebuffer-gicv3-20261215-174229-554-1e8bd0ed` |
| ARM64 GICv4 baseline (`virt,gic-version=4,virtualization=on`) | FAIL - blocked before GIC init | 6/0/4 | `arm64-baseline-gicv4-20261215-173842-758-58b4ad50` |
| ARM64 GICv4 no-framebuffer (`virt,gic-version=4,virtualization=on`) | FAIL - blocked before GIC init | 5/0/4 | `arm64-no-framebuffer-gicv4-20261215-173858-414-eb089ffa` |

- Both current GICv4 serial logs report `Virtual memory initialization failed (status 3)` after `[EARLY] ARM64 virtual-memory initialization starting.` The expected `ARM64 virtual-memory initialization: PASS` and GIC-backend-selected diagnostics are absent; follow-on failures include `ARM64 kernel diagnostic suite: FAIL (virtual memory unavailable)`, `kernel monotonic clock initialization: FAIL (virtual memory unavailable)`, and `kernel work queue production initialization: FAIL`. The run result is therefore FAIL, blocked before GIC selection. The serial log does not identify which unsupported-hardware guard fired, so this is not attributed to the GIC backend.
- Source tracing narrows status 3 to the ARM64 VMM guards for (1) execution outside EL1 or `SCTLR_EL1.M` disabled, (2) unsupported `TCR_EL1.IPS` encoding, or (3) no `MAIR_EL1` attribute byte equal to `0xFF`. The retained captures do not record `CurrentEL`, `SCTLR_EL1`, `TCR_EL1`, or `MAIR_EL1`; the exact branch remains unknown and needs diagnostic register evidence.
- No GICv4 controller-selection, timer, storage, serial, or physical-interrupt runtime success is claimed.
- GICv2 and GICv3 baseline/no-framebuffer runs pass, including the discovered GIC revision/physical-source capability diagnostic. The available runs do not establish live EPPI/ESPI operation; leave those capabilities and GICv4 runtime support unverified. No GICv3.1 extended-range hardware was demonstrated.
- Retained intermediate failures include GICv3 source-probe/affinity failures before the DS-aware affinity correction (`arm64-baseline-gicv3-20261215-173237-867-d5f44e52`, `arm64-baseline-gicv3-20261215-173342-897-d28461c5`, `arm64-baseline-gicv3-20261215-173616-084-df6b2ea8`) and the earlier GICv4 attempt (`arm64-baseline-gicv4-20261215-173206-531-51a531d1`). The final GICv3 profiles pass after correction; the GICv4 blocker remains open.
- I10 remains partially verified. Do not start SER07 until extended-range/GICv4 acceptance is either runtime-verified or explicitly closed with a scoped platform blocker and follow-up evidence.
