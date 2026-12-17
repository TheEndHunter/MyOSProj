# I10 — GICv3.1 and GICv4 physical interrupt capability support

**Baseline:** `cf9b7fdf1d972720b37606ff4dd3be476ec403e8` | **Prerequisites:** I02, I05, I09 | **Wave:** 9 | **Status:** VERIFICATION_REQUIRED - current GICv4 physical-path runtime passes; external SPI and live extended-range operation remain open.
**Architecture scope:** `paired_backend`; ARM64 only.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Extend the existing ARM64 GICv3-family backend to discover and use supported GICv3.1-3.3 and GICv4.0-4.2 physical-interrupt capabilities. Preserve the current GICv2 and baseline GICv3 behavior. A GICv4 controller must support ordinary physical interrupts without requiring virtual interrupt delivery. Do not implement GICv5, LPI/ITS delivery, or virtual interrupt delivery in this task.

## Acceptance criteria

- [x] Represent architectural revision separately from discovered, mapped, accessible, and enabled feature capabilities. Validate ACPI/FDT descriptions and register-region lengths before access; unsupported capabilities return an explicit unsupported status.
- [x] Preserve the full hardware INTID in `UINT32` controller/source paths and keep it distinct from software dispatch vectors. Validate each source class and reject reserved/special IDs 1020-1023, gaps, and IDs outside the implemented capability range.
- [x] Preserve SGIs, core-owned timer PPIs and ordinary SPIs. Current-source GICv2/v3/v4 captures verify self-SGI, timer PPI and PL011 SPI delivery, acknowledgment/completion, successful cleanup and polling restoration.
- [ ] **I10-AC-EXTENDED-RANGE:** EPPI 1056-1119 and ESPI 4096-5119 register-bank paths remain implemented and capability-gated, but require synthetic register-bank/rollback coverage and live delivery evidence on a platform that advertises and exposes the ranges. An unsupported-hardware skip is not a pass.
- [x] Discover distributor and redistributor feature fields needed for extended ranges. Validate firmware-described regions, frame size and stride, use BSP affinity, gate optional register access, and preserve the timer and source-aware acknowledgment paths.
- [x] Establish a kernel-owned physical-source priority policy using discovered priority capabilities. The GICv3 runtime preserves timer behavior; arbitrary driver priorities are not exposed.
- [x] Keep capability-specific security-state and CPU-interface constraints explicit. GICD_CTLR.DS selects ARE_NS when security extensions are enabled and ARE when DS=1; the latter avoids writing the RES0 ARE_NS bit. No LPI, ITS, or virtual-interface capability is inferred from the major revision.
- [x] Keep GICv4 physical interrupt setup independent of GICv4 virtual-interrupt facilities. Current QEMU profiles identify ACPI GICv4 and hardware distributor revision 4, then pass the physical timer path through the shared GICv3-compatible backend. The emulator configuration enables virtualization, but no virtual interrupt delivery is implemented or claimed.
- [x] Add boundary and capability diagnostics for INTID classes, reserved IDs, optional feature consistency, and preservation of GICv2/v3 behavior.
- [x] Build all four x64/ARM64 Debug/Release configurations and run x64 max/qemu64 plus ARM64 GICv2/GICv3/GICv4 baseline/no-framebuffer profiles. Current GICv4 runs pass the ACPI-version, distributor-revision, timer, and common diagnostic checks.
- [x] Keep I12 LPI/ITS, I13 virtual delivery, and I11 GICv5 separate. I10 remains unverified while extended-range acceptance is outstanding; SER07 may use only the explicit standard-SPI implementation gate, and remains subject to its own activation and final-verification gates.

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

- The initial GICv4 captures historically reported `Virtual memory initialization failed (status 3)` after `[EARLY] ARM64 virtual-memory initialization starting.` They lacked VMM PASS and GIC selection; these runs failed before GIC initialization and did not identify which VMM guard fired.
- At the time, source tracing narrowed status 3 to the ARM64 VMM guards for (1) execution outside EL1 or `SCTLR_EL1.M` disabled, (2) unsupported `TCR_EL1.IPS` encoding, or (3) no `MAIR_EL1` attribute byte equal to `0xFF`. The retained initial captures do not record `CurrentEL`, `SCTLR_EL1`, `TCR_EL1`, or `MAIR_EL1`; the exact branch remains unknown. This historical blocker was subsequently resolved as documented below; it is not the current GICv4 status.
- No GICv4 controller-selection, timer, storage, serial, or physical-interrupt runtime success was claimed by those initial captures.
- Initial GICv2 and GICv3 baseline/no-framebuffer runs passed the discovered GIC revision/physical-source capability diagnostic. They did not establish live EPPI/ESPI operation. No GICv3.1 extended-range hardware was demonstrated in those captures.
- Retained intermediate failures include GICv3 source-probe/affinity failures before the DS-aware affinity correction (`arm64-baseline-gicv3-20261215-173237-867-d5f44e52`, `arm64-baseline-gicv3-20261215-173342-897-d28461c5`, `arm64-baseline-gicv3-20261215-173616-084-df6b2ea8`) and the earlier GICv4 attempt (`arm64-baseline-gicv4-20261215-173206-531-51a531d1`). The final GICv3 profiles passed after correction; the initial GICv4 failure is superseded by the passing post-fix captures below.
- At the time of this initial run, GICv4 was not runtime-verified. See the later current-source evidence for the updated GICv4 status.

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

- GICv4 captures retain both `[ARM64 GIC] ACPI MADT declares GICv4; using shared GICv3 physical path` and `[KTEST] ARM64 GICv4 firmware and physical revision evidence: PASS`. The latter requires firmware-reported revision 4, `GICD_PIDR2.ArchRev == 4`, the GICv3-compatible physical controller interface, and passing physical capability diagnostics. The timer PPI and common diagnostic suites pass. This does not establish external-SPI interrupt delivery, live EPPI/ESPI operation, or GICv4 virtual delivery; these remain outside the verified scope. At that Dec 15 checkpoint, I10 remained PARTIAL and SER07 remained gated on the outstanding extended-range acceptance.

## Reviewed-baseline verification (08339d6b, 2026-12-17)

- Source revision: `08339d6b743d3ac976f4f24a84c47f6200e2cb14`; source-diff SHA-256: `51B0CD746AEA77174B8CD2A63D27DDB46F477BE9A53187B5BB747FA9EDF0689B`; regression harness SHA-256: `3C1B322CC60AE432768DCD5D09718FAAC8F65346818A2EB89B6F3E6A98026C87`.
- Native Visual Studio MSBuild x64 and ARM64 Debug/Release builds passed. `.\Tests\run-kernel-regression.ps1 -SelfTest` passed.

| Build | Kernel.bin SHA-256 | EFI boot image SHA-256 |
|---|---|---|
| x64 Debug | `BCC50964A217E823DC7B9B07E7BE363E899499E99BBCEBA4CED874F5C69A629D` | `95F57D31F64A13BE2038DC5343B4A7B09675909E27D01025F6EB459D4D261AB4` |
| x64 Release | `B60B1F23B47BF0D9FCEC269BAE9701237CF05FD435CB1C05ACD714B7351A92AA` | `68F7457AAF80C1AD17C414C5334951C73E5F6A96005D55DE682C04328A8A8F8B` |
| ARM64 Debug | `639AC8BF7C6EF6F8AEEF9DD195A3A2A87BA31ABBDC0C0A8A6DF636DFB0C1ACBC` | `960905ED839410542DABC8E49BB095FC0756723D79AC7F88535990B15E2B9199` |
| ARM64 Release | `98F2181B43D0B83211E01CBC88D3C7C271C103B4E66C2BBB18AFB0BC8D194D1E` | `64DCC53391A4A99094F73A0AABC0F8B51F01858029AC2BF382B489244B07624A` |

| Runtime profile | Result | PASS/SKIP/FAIL | Capture ID |
|---|---|---:|---|
| x64 max | PASS | 167/2/0 | `20261217-182844-552-max-e30ce511` |
| x64 qemu64 | PASS | 163/6/0 | `20261217-182858-757-qemu64-1339eb23` |
| ARM64 GICv2 baseline / no-framebuffer | PASS / PASS | 131/1/0; 130/1/0 | `arm64-baseline-gicv2-20261217-182924-281-04e4f02a`; `arm64-no-framebuffer-gicv2-20261217-182928-059-84fdfe02` |
| ARM64 GICv3 baseline / no-framebuffer | PASS / PASS | 131/1/0; 130/1/0 | `arm64-baseline-gicv3-20261217-182931-067-3915c1df`; `arm64-no-framebuffer-gicv3-20261217-182934-111-d62ea842` |
| ARM64 GICv4 baseline / no-framebuffer | PASS / PASS | 132/1/0; 131/1/0 | `arm64-baseline-gicv4-20261217-182937-086-bbc86bdb`; `arm64-no-framebuffer-gicv4-20261217-182940-142-66b32477` |

All captures, serial logs, resolved QEMU commands, result JSON, runner settings and artifact hashes are under `%LOCALAPPDATA%\MyOSProj\KernelRegression\I10-current-source-20260319`. ARM64 used one Cortex-A710 CPU; GICv4 used `virt,gic-version=4,virtualization=on`.

- Entry source inspection confirms the EL2 path transfers only validated compatible translation state. It preserves BootInformation and the aligned stack, masks interrupts, rejects unsupported exception levels, installs aligned temporary vectors, and halts on unexpected return. EL2 with MMU disabled does not establish VMM-required state and is rejected by VMM. A seamless transition requires equivalent mappings for entry PC, stack, boot information and temporary vectors, not necessarily identity mappings. Current QEMU confirms active EL1, `SCTLR.M=1`, `TCR.T0SZ=24`, `TG0=0`, `IPS=2`, and MAIR normal index 3; it does not prove EL2-origin runtime. `SCTLR_EL1.A` remains cleared; no safe evidence-backed rationale was found, so it was not changed.
- Source inspection verifies ECAM mappings use supervisor-only, non-executable device/uncacheable attributes and check range ownership/alignment. Synthetic nonzero-StartBus MCFG normalization and contradictory-overlap tests pass. Mapping-failure cleanup was inspected, not fault-injected. x64 address-space switching/shared supervisor mappings, monitor retry/headless behavior, and ECAM diagnostics pass.
- QEMU reports EPPI/ESPI not advertised and their register ranges inaccessible. Timer PPI and GICv4 firmware/controller revision evidence pass. No ordinary external SPI, live EPPI/ESPI, or self-directed SGI delivery was exercised; no external-SPI, extended-range, or SGI live-delivery PASS is claimed.
- S07 historical ELR/ESR findings remain unresolved and did not recur; no new conclusion is claimed. I10 stays `VERIFICATION_REQUIRED`, and SER07 remains gated. A narrow follow-up should provide a controlled firmware-described SPI source and an emulator/platform exposing EPPI/ESPI; do not split dependencies without approval.

## Earlier HEAD integration and entry/MMIO review (2026-12-17; runtime conclusions superseded below)

- Current HEAD is `3a561c8a314e7065b51f6813b1a9390ab892d689` (`Prepare user-thread contexts safely`), descending from reviewed baseline `08339d6b743d3ac976f4f24a84c47f6200e2cb14` through `b1d14ec5fdac146864cd42d8254aeac56301cf73`. The b1d14ec integration adds the ARM64 entry DAIF mask and SP-alignment rejection, makes an unexpected return from `KernelMainArm64` halt, normalizes ACPI MCFG ECAM bases to `StartBus`, validates region overlap/address bounds, and adds matching diagnostics. Retained ARM64 result JSON records test-time source revision b1d14ec5, source-diff SHA-256 `93DB150E394994CF8E4D2C9EE06DA56DC8B95009FDEE35BFF2A799373D1CDC41`, and harness SHA-256 `C4D06439320693B6F586BC9829B971C26E249D253EC55ACF6FD460D0B333A210`. Recomputing the same ARM64 source-path diff from b1d14ec5 to current HEAD yields the identical `93DB...` hash; the test-time source status also records the two empty `GraphicsDiagnostics` files, now committed with identical contents. Thus current tracked kernel/boot sources match the tested tree.
- Native Visual Studio MSBuild x64 Debug/Release and ARM64 Debug/Release passed, as did `Tests\run-kernel-regression.ps1 -SelfTest`. Current runtime artifacts: x64 Debug `Kernel.bin` SHA-256 `B8EB8CEF464A6E1545163132E80E14A37DE594CF8E5664947A34451DC0244FCF`, `BOOTX64.efi` `F198437FB6A5969338504649F506A8689263A31D83CF01CAB69D61197E30B4C5`; ARM64 Debug `Kernel.bin` `49311204F8DC4632F14FE631A0B04D8E8870ABC0A30AE8302474CA7A5A5C3952`, `BOOTAA64.efi` `544257B0EEA411287BAA527B4EEA4475A3ADF705EF678671D3AD447B51506492`. ARM64 capture metadata ties both boot hashes to the source revision/diff above.
- Commands: native build via `call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=<x64|arm64> -host_arch=x64 >nul && "A:\Programs\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\MSBuild.exe" "D:\Dev\Projects\MyOSProj\Kernel\Kernel.vcxproj" /t:Build /p:Configuration=<Debug|Release> /p:Platform=<x64|ARM64> /p:SolutionDir=D:\Dev\Projects\MyOSProj\ /m /nologo`; harness `Tests\run-kernel-regression.ps1 -SelfTest`; x64 runtime `Tests\run-kernel-regression.ps1 -Architecture x64 -CpuModels @('max','qemu64') -TimeoutSeconds 180`; ARM64 per GIC version `Tests\run-kernel-regression.ps1 -Architecture ARM64 -GicVersion <2|3|4> -Arm64Profiles @('baseline','no-framebuffer') -TimeoutSeconds 180 -BuildCommand $buildCommand` (QemuRunner, one Cortex-A710 CPU, TCG).

| Current-source runtime profile | PASS/SKIP/FAIL | Capture |
|---|---:|---|
| x64 `max` | 178/2/0 | `20261217-195749-499-max-9ca50d2e` |
| x64 `qemu64` | 174/6/0 | `20261217-195803-507-qemu64-d77cf2db` |
| ARM64 GICv2 baseline / no-framebuffer | 142/1/0; 141/1/0 | `arm64-baseline-gicv2-20261217-195832-042-2ce6ee8a`; `arm64-no-framebuffer-gicv2-20261217-195836-720-986a79f6` |
| ARM64 GICv3 baseline / no-framebuffer | 142/1/0; 141/1/0 | `arm64-baseline-gicv3-20261217-195832-034-0b4251ad`; `arm64-no-framebuffer-gicv3-20261217-195836-720-b6cc68d9` |
| ARM64 GICv4 baseline / no-framebuffer | 143/1/0; 142/1/0 | `arm64-baseline-gicv4-20261217-195832-034-441d2eb6`; `arm64-no-framebuffer-gicv4-20261217-195836-708-7d9d3203` |

- x64 skips are CPU capability-gated plus the unattached optional F01 fixture; ARM64 has one unattached F01 fixture skip per capture. There are no failures. All eight captures pass the MCFG nonzero-StartBus normalization and contradictory-overlap diagnostics. ARM64 captures pass physical-source capability and SPI 48 registration diagnostics; GICv4 captures additionally pass firmware/controller revision-4 and physical timer checks. SPI 48 registration is not evidence that an interrupt was delivered.
- At this earlier capture, EPPI/ESPI were not advertised and their register ranges were inaccessible, and no controlled external source had yet been exercised. The PL011 interrupt-control implementation and the resulting live-delivery evidence are recorded in the current-source follow-up below.
- The boot log confirms active EL1 VMM state (`SCTLR.M=1`, `TCR.T0SZ=24`, `TG0=0`, `IPS=2`, MAIR normal index 3), but does not demonstrate an EL2-origin boot. The source-level EL2-disabled-MMU path remains rejected by VMM because it does not establish the required translation state. `SCTLR_EL1.A` remains cleared; no safe rationale was established, so it remains an unresolved review item rather than a changed setting.
- Manifest ordering is correct: I09 (wave 8) precedes I10 (wave 9); I10 depends on I02/I05/I09; SER07 (wave 10) depends on I10. No dependency/order change is made. The remaining platform limitation and proposed separate follow-up are detailed below. Historical captures remain under `%LOCALAPPDATA%\MyOSProj\KernelRegression\<run-id>`.

## Current-source physical-delivery follow-up (2026-12-17)

- Tested source revision: `3a561c8a314e7065b51f6813b1a9390ab892d689`. ARM64 kernel/boot source diff SHA-256: `818C9A9422F425C55DC2297FE9D504C3BC2A7D9868B285D3A9E549D55D9E00C8`; the scripted serial-input source+Tests diff SHA-256: `5DD46C335F40233F0A8E9C5571E25A44A42356B3D9F4ABF3E7E03C7BA414EE61`. Regression harness SHA-256: `DE2B6885DC727413C7D07CC10E9E9C3F7021440655A65676B6101302D980BA8C`. Current Debug boot artifacts: x64 `Kernel.bin` `6C3F85D17DA07DF93FCBB86346916FF1730442459F204B7048BE67D0C440E040`, `BOOTX64.efi` `F198437FB6A5969338504649F506A8689263A31D83CF01CAB69D61197E30B4C5`; ARM64 `Kernel.bin` `C10715CE903C8C944BC135E8D02060F0CEA84522822373E896CBAB07D69A5793`, `BOOTAA64.efi` `544257B0EEA411287BAA527B4EEA4475A3ADF705EF678671D3AD447B51506492`. The QemuRunner captures record the same ARM64 hashes.
- Native Visual Studio MSBuild x64 Debug/Release and ARM64 Debug/Release all pass. `Tests\run-kernel-regression.ps1 -SelfTest` passes (harness SHA above). Final current-source QemuRunner results (PASS/SKIP/FAIL):

| Profile | Result | Capture |
|---|---:|---|
| x64 `max` | 178/2/0 | `20261217-204216-055-max-67cecddd` |
| x64 `qemu64` | 174/6/0 | `20261217-204231-353-qemu64-6e01d209` |
| ARM64 GICv2 baseline / no-framebuffer | 143/1/0; 142/1/0 | `arm64-baseline-gicv2-20261217-204216-260-08e5d4c3`; `arm64-no-framebuffer-gicv2-20261217-204220-170-36dbe3a6` |
| ARM64 GICv3 baseline / no-framebuffer | 143/1/0; 142/1/0 | `arm64-baseline-gicv3-20261217-204216-301-4318f860`; `arm64-no-framebuffer-gicv3-20261217-204220-424-f5cfa0c6` |
| ARM64 GICv4 baseline / no-framebuffer | 144/1/0; 143/1/0 | `arm64-baseline-gicv4-20261217-204216-254-b2417893`; `arm64-no-framebuffer-gicv4-20261217-204220-409-9ad6307f` |

- Self-directed SGI delivery, handler invocation, raw acknowledge-token preservation and dispatcher completion pass for GICv2, GICv3 and GICv4; the local virtual-timer PPI and timer-preemption checks also pass in each ARM64 profile. GICv2 now sends with GICD_SGIR `TargetListFilter=0b10` (requesting processor only); GICv3-family uses the BSP MPIDR affinity in ICC_SGI1R_EL1. No secondary-CPU/IPI service is implemented.
- The prior PL011 `EnableReceiveInterrupts` implementation was an unconditional `InterruptUnavailable` placeholder for every initialized device. It is now backed by bounded PL011 register controls and firmware-described source identity. The selected UART is identified by ACPI SPCR as Global System Interrupt 33 (`FirmwareNumber=33`, SPCR interrupt flags `0x8`); the GIC hardware INTID is 33. The scripted `0xA5` receive was delivered through the registered GIC SPI handler, whose observed logical vector matched its registered vector; the handler read/cleared the device condition and dispatcher completion succeeded. Cleanup restored UART/controller state and polling, and the subsequent exact `SER05-PING` echo passed.

| Scripted ARM64 serial-input run | Result | Capture |
|---|---:|---|
| GICv2 | 145/1/0 | `serial-input-ARM64-20261217-204119-658-5112149d` |
| GICv3 | 145/1/0 | `serial-input-ARM64-20261217-204248-858-5697dbf9` |
| GICv4 | 146/1/0 | `serial-input-ARM64-20261217-204258-999-3479eb13` |

- QEMU was `11.1.0 (v11.1.0-12130-ge470268ff4)` with QemuRunner, Cortex-A710, one CPU, TCG, and `virt,gic-version=2`, `virt,gic-version=3`, or `virt,gic-version=4,virtualization=on`. OVMF firmware identity is `885fac39b5da199ffa1af661e1917b50d1d8dc7f`. Guest logs select the GICv2 or shared GICv3 backend from ACPI MADT; GICv4 logs explicitly report MADT revision 4 while using the shared physical backend. QEMU logs report GICv2/v3/v4 timer PPI delivery PASS.
- All three current GIC profiles report EPPI and ESPI as not advertised and their register ranges inaccessible. This is `SKIP — unsupported hardware` for the installed QEMU configuration, not a feature-support result. Available synthetic coverage passes INTID class boundary/rejection tests (including EPPI 1056/1119 and ESPI 4096/5119), capability invariants/limit checks, and compile-time checked register-offset/bounds arithmetic. The capability diagnostic conditionally scans source support and priority-register accessibility only when the controller advertises the range; those live-bank probes were not run here. There is no synthetic mock proving EPPI/ESPI bank selection, priority rollback, or extended-ID acknowledge/completion, and no live extended-range delivery is claimed.
- Retained intermediate failures: initial GICv2 self-SGI captures `arm64-baseline-gicv2-20261217-203536-825-fb43ff8b`, `arm64-baseline-gicv2-20261217-203638-976-472ea031` and `arm64-baseline-gicv2-20261217-203714-731-012e56f4` exposed the invalid target-mask assumption; the final self-only SGIR filter passes. GICv2 PL011 captures `serial-input-ARM64-20261217-203907-767-8f8186b3`, `serial-input-ARM64-20261217-204002-396-d01d11f4` and `serial-input-ARM64-20261217-204039-073-2ea305c1` exposed `QueryInterruptSource` reading the IAR acknowledge token as an enable bitmap; it now reads ISENABLER/ISENABLER0 state and GICv2 SPI delivery passes. Concurrent GICv3/v4 serial attempts `serial-input-ARM64-20261217-204142-226-e4cc467b` and `serial-input-ARM64-20261217-204142-226-e552ad2d` passed guest diagnostics but failed the harness's owned-child check under concurrent runner execution; sequential captures above pass the full harness.
- Cleanup after successful delivery is runtime-verified for all three controller profiles; the retained GICv2 controller-configuration failures also executed cleanup and reported cleanup success. Registration failure, UART-control failure, timeout, unexpected-vector and repeated-delivery cleanup were not fault-injected; their acquired-resource cleanup paths were inspected but are not claimed as runtime-verified.
- I10 remains `VERIFICATION_REQUIRED` / ARM64 runtime `PARTIAL` because live EPPI and ESPI delivery cannot be validated on the available platform. Keep SER07 gated and do not alter the dependency graph without approval. SER07's own scope needs validated x64 IOAPIC and ARM64 GICv2/GICv3-family standard SPI routing/configuration, mask/query/rollback and preserved timer PPI behavior; its task explicitly excludes GICv5, EPPI/ESPI, LPI/ITS and virtual delivery. Propose a separate hardware-dependent follow-up for live EPPI/ESPI capability, bank, priority, acknowledgment and completion verification on a platform that advertises and exposes those ranges (task ID `TBD`; not added and not made a dependency).
