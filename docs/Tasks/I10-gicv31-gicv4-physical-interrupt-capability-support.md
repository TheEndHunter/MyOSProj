# I10 — GICv3.1 and GICv4 physical interrupt capability support

**Baseline:** `cf9b7fdf1d972720b37606ff4dd3be476ec403e8` | **Prerequisites:** I02, I05, I09 | **Wave:** 8 | **Status:** PARTIAL - GICv4 physical-path runtime verified; live extended-range operation remains open.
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
- [x] Keep GICv4 physical interrupt setup independent of GICv4 virtual-interrupt facilities. Current QEMU profiles identify ACPI GICv4 and hardware distributor revision 4, then pass the physical timer path through the shared GICv3-compatible backend. The emulator configuration enables virtualization, but no virtual interrupt delivery is implemented or claimed.
- [x] Add boundary and capability diagnostics for INTID classes, reserved IDs, optional feature consistency, and preservation of GICv2/v3 behavior.
- [x] Build all four x64/ARM64 Debug/Release configurations and run x64 max/qemu64 plus ARM64 GICv2/GICv3/GICv4 baseline/no-framebuffer profiles. Current GICv4 runs pass the ACPI-version, distributor-revision, timer, and common diagnostic checks.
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

> The captures and GICv4 failures in the table below document the initial run. They are retained as historical evidence and superseded by the post-fix current-source run at the end of this record.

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
- At the time of this initial run, GICv4 was not runtime-verified. See the post-fix current-source evidence below for the updated GICv4 status.

## Current-source follow-up (2026-12-15)

- Source revision: `9bcd6a82fa33d5599ff3b4f9e14bd5d95281be61`. Kernel/boot source diff SHA-256: `90B95DC1D00D450F68EE280C6EEDE52378ED5651A39882358A950C2B39808CB5`. Regression harness SHA-256: `AA91D39A17572BB0022A58A5F375FD1C74E800071956D482E906207399F1DD38`.
- Native Visual Studio 18.14 MSBuild passed x64 Debug/Release and ARM64 Debug/Release. The command used `VsDevCmd.bat -arch=amd64|arm64 -host_arch=amd64` followed by `msbuild.exe MyOSProj.slnx -t:Build -p:Configuration=Debug|Release -p:Platform=x64|ARM64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m:1 -nologo -v:minimal`. `run_build` also reported success. Existing CRT/LTCG and unrelated UTF-16 warnings remain.
- The first post-change x64 captures timed out after user-address-space creation because a new x64 page-table root no longer inherited supervisor kernel mappings. `CreateAddressSpace` now checks page-table allocation and restores the supervisor-only kernel-root entries. The old captures remain under `%LOCALAPPDATA%\MyOSProj\KernelRegression\I10-current-source-20261215-revision-aware`; the post-fix rerun passes the address-space switch/shared-mapping diagnostics.
- Regression harness self-tests passed. Runtime used QEMU `11.1.0 (v11.1.0-12130-ge470268ff4)` under TCG. x64 used `q35`, 4096 MiB, and CPU models `max`/`qemu64`; ARM64 used one `cortex-a710` CPU. GICv4 used `virt,gic-version=4,virtualization=on`. Exact commands, serial logs, result JSON, image hashes, and resolved runner settings are retained under `%LOCALAPPDATA%\MyOSProj\KernelRegression\I10-current-source-20261215-post-fix`.

| Runtime profile | Result | Counts (PASS/SKIP/FAIL) | Retained capture |
|---|---|---:|---|
| x64 Debug, max | PASS | 164/2/0 | `20261215-205424-258-max-01b02fb9` |
| x64 Debug, qemu64 | PASS | 160/6/0 | `20261215-205438-655-qemu64-7b8bc107` |
| ARM64 GICv2 baseline | PASS | 128/1/0 | `arm64-baseline-gicv2-20261215-205524-119-c4fe1010` |
| ARM64 GICv2 no-framebuffer | PASS | 127/1/0 | `arm64-no-framebuffer-gicv2-20261215-205527-418-f2401b30` |
| ARM64 GICv3 baseline | PASS | 128/1/0 | `arm64-baseline-gicv3-20261215-205549-630-08ee364e` |
| ARM64 GICv3 no-framebuffer | PASS | 127/1/0 | `arm64-no-framebuffer-gicv3-20261215-205552-863-4af9a893` |
| ARM64 GICv4 baseline | PASS | 129/1/0 | `arm64-baseline-gicv4-20261215-205612-345-5a31c47d` |
| ARM64 GICv4 no-framebuffer | PASS | 128/1/0 | `arm64-no-framebuffer-gicv4-20261215-205615-561-39c59548` |

| Build artifact | Kernel.bin SHA-256 | EFI boot image SHA-256 |
|---|---|---|
| x64 Debug | `7D26DCB7CF2462DFC91F38507C57405772DE2DC9E808794B5B9505E3E8CB4DC2` | `9DB6836EFE47CC0876A76716D7F1C50D948E6A853840576D4CD26EB18AC5DB67` |
| x64 Release | `3D10E0391765C7595CEBA19C655AAE83335F7E2D09B6A1D1CDE99128EA5A9D04` | `C2AAE7B448F87417C4FC9FDE632E38EF5A01E31DCE7BD75C0A48E99CA77FCF02` |
| ARM64 Debug | `5BED307115EC4BF6959A48E64E04F4F1B0A347F26DC1BD0583DF81BE68317D1E` | `08E9AF8D28207A7732291DCF137B6C678B1CDE234C1C5F6E1ED7CA3D75AA1C76` |
| ARM64 Release | `6A5A514D77FA23A7BD66778BDBBA4AD182C3E8702413475758F7615A64BFC865` | `E2DD40B1A509B606038438EB4A4870CAB88DEB0A29878CF53D1AB81BFD990B9D` |

- GICv4 captures retain both `[ARM64 GIC] ACPI MADT declares GICv4; using shared GICv3 physical path` and `[KTEST] ARM64 GICv4 firmware and physical revision evidence: PASS`. The latter requires firmware-reported revision 4, `GICD_PIDR2.ArchRev == 4`, the GICv3-compatible physical controller interface, and passing physical capability diagnostics. The timer PPI and common diagnostic suites pass. This does not establish external-SPI interrupt delivery, live EPPI/ESPI operation, or GICv4 virtual delivery; these remain outside the verified scope. I10 remains PARTIAL and SER07 remains gated on the outstanding extended-range acceptance.
