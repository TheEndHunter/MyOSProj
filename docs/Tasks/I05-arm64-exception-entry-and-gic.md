# I05 — ARM64 exception entry and GIC

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B03, I01, M03

**Wave:** 4 | **Status:** VERIFIED (ARM64 paired-backend acceptance; GICv2/v3 and exception/stack regressions pass)

**Architecture scope:** `paired_backend`; ARM64 backend only. Provide guarded BSP exception/entry stacks using M03; do not emulate x64 TSS/RSP0/IST. The interrupts and guarded-stacks checkpoint gates remain incomplete until their related shared criteria pass.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Architecture ARM64, InterruptArchitecture/Dispatcher, platform discovery and the guarded-stack contract from M03. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or x64 architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Add vector table, aligned EL1 stacks, ESR/FAR/ELR/SPSR and register capture
2. validate controller discovery and implement minimal acknowledge/EOI with spurious handling; prefer a usable GICv3 and fall back to a validated GICv2 backend when GICv3 is absent or unsupported
3. begin with synchronous diagnostic and timer IRQ
4. leave unsupported controller variants explicit
5. use guarded ARM64 BSP exception/entry stacks; keep their ownership and protection equivalent to the shared stack contract without recreating x64 RSP0/IST machinery

GICv1 is not part of this scope unless a supported target requires it. Do not silently fall back after a discovered controller fails operational initialization; report that failure explicitly.

## Implementation record

- Added a 2-KiB-aligned ARM64 EL1 vector table and a complete GPR, ELR/SPSR/ESR/FAR, FPCR/FPSR, and Q-register trap frame. Synchronous exceptions and other non-preempting vectors use a 16-KiB BSP exception stack owned by `KernelStack`; its lower and upper guards are unmapped, usable pages are supervisor RW/NX, and its execution-context reference is retained. Timer IRQ dispatch remains on the interrupted thread stack so its continuation can be safely suspended.
- Preserved bounded FDT and ACPI discovery. The FDT path recognizes validated GICv2/v3 nodes and their MMIO regions; the ACPI MADT path locates the GICD, GICR, and GICC CPU interface. Initialization validates identity-mapped ranges, controller revision/capability and BSP affinity. The common ARM64 controller interface selects usable GICv3 first, then validated GICv2 if GICv3 is absent or unsupported; failures after operational initialization starts remain explicit. GICv2 uses its MMIO CPU interface and full acknowledge token for EOI; spurious IDs are not EO'id.
- GICv2 reads `GICD_TYPER.SecurityExtn` to select the correct Group 1 enable view. On the single-security-state path it also enables and verifies `GICC_CTLR.AckCtl`, allowing secure accesses to acknowledge Group 1 interrupts. This prevents a pending Group 1 interrupt from being hidden as spurious ID `0x3FE`; the virtual timer PPI now delivers and preempts as expected.
- Added an ARM64 controlled SVC frame/resume diagnostic covering x0-x30, exact SP, PSTATE mode/NZCV/DAIF, FPCR/FPSR, and Q0-Q31. Both GICv2 and GICv3 QEMU diagnostics pass register preservation, frame resume, timer IRQ and timer-preemption checks. The BSP exception-stack ownership/protection diagnostic also passes.
- Extended `Tests/run-kernel-regression.ps1` with isolated ARM64 expected-fatal captures, exact vector/FAR validation, explicit GIC backend assertions, source-diff and harness hashes, and boot-artifact SHA-256 provenance. Harness self-tests pass. The destructive lower-guard fixture was run in isolation: vector 4 was captured, with FAR exactly matching the printed lower-guard trigger address.
- x64 behavior remains unchanged: current-source QEMU `max` and `qemu64` both reach suite completion with 0 KTEST failures. No x64 asynchronous resume stack or x64 TSS/IST mechanism was added to ARM64.
- Limitations: Both FDT and ACPI discovery paths are preserved, but the runtime captures below selected ACPI MADT; no FDT-selected runtime result is claimed. Runtime evidence is QEMU-only, one CPU, and does not claim SMP, physical hardware, EL0, or native syscalls. Unsupported controller variants and unexpected non-spurious interrupt sources remain explicit/fail-stop.

## Validation and provenance (2026-12-10)

- Base and runtime source revision: `5ec838ec8c2411a9c1128aacae8ab8d9670be9d9`; final working-tree kernel/boot source diff SHA-256: `4E86A07B4B7C46FCC49F35F4B2A806EC20F8D1F0450543D5E2A1C8CC0F4E0EC3`. Regression harness SHA-256: `C316381E5F6F06E4AA18312A6A9679EF8D51A14ADC276DE259E6B9EA3CB41A1C`. Changes are uncommitted; final Git HEAD remains the base revision.
- Native Visual Studio 2026 MSBuild 18.14.0 / MSVC 19.53.37019: x64 Debug, x64 Release, ARM64 Debug and ARM64 Release Kernel builds passed after the final source change. ARM64 Debug was rebuilt normally after the isolated fault fixture; ARM64 Release and both x64 configurations built with `VsDevCmd.bat`. Existing D9025 and LNK4210 warnings remain; there were no build errors.

  Build invocation used after `VsDevCmd.bat -arch=amd64 -host_arch=amd64` (ARM64 Debug used `-t:Rebuild` after the fault fixture; the other configurations used `-t:Build`):

  ```powershell
  msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal
  msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Release -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal
  msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Release -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal
  msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal
  ```
- GICv2 runtime: QEMU 11.1.0, `virt,gic-version=2`, `cortex-a710`, TCG, one CPU, 4096 MiB, headless with `ramfb`; 41 PASS / 0 SKIP / 0 FAIL. Serial proves `selected GICv2 backend via ACPI MADT`, exception-frame preservation/resume, timer PPI delivery and preemption. Result and serial: `%LOCALAPPDATA%\MyOSProj\I05\final-normal-restored\arm64-baseline-gicv2-20261210-183000-558-7caca664`. `Kernel.bin` SHA-256 `EE7EA33CD0230DC0B577987CBFDCB71FDF687E098BEA0ABA5B88D821DFBA6F02`; BOOTAA64.efi SHA-256 `EC813023F7BA29D2A2F8FE22FA4CBC923DF44109D0FD5056EDD80D3A376ACCED`.
- GICv3 runtime: QEMU 11.1.0, `virt,gic-version=3`, `cortex-a710`, TCG, one CPU, 4096 MiB, headless with `ramfb`; 41 PASS / 0 SKIP / 0 FAIL, including the same exception-frame and timer/preemption acceptance. Serial proves `selected GICv3 backend via ACPI MADT`. Result and serial: `%LOCALAPPDATA%\MyOSProj\I05\final-normal-restored\arm64-baseline-gicv3-20261210-183009-121-6aa2465b`. The image SHA-256 values match the GICv2 run above.
- Isolated guarded-stack fault: final-source GICv3 QEMU expected-fatal capture PASS (32 PASS / 0 SKIP / 0 FAIL). Serial reports vector `0x4` and FAR `0x0000007F80400000`, matching the printed lower-guard trigger. Result and serial: `%LOCALAPPDATA%\MyOSProj\I05\guard-fatal-current-source\arm64-baseline-gicv3-20261210-182553-490-773d0d4e`. Instrumented Kernel.bin SHA-256 `1BF15D64A6A502C73619D4C961BE58E04E4F65BA8BAF26DB0DBC8B0DC505286D`; BOOTAA64.efi SHA-256 matches above. The normal ARM64 Debug Kernel.bin was restored and rebuilt after capture.
- x64 QEMU regressions against the final x64 builds: `max` 103 PASS / 1 unsupported-feature SKIP / 0 FAIL at `%LOCALAPPDATA%\MyOSProj\I05\final-x64-current-build\20261210-182832-584-max-95fa8a5b`. The first `qemu64` attempt had one timer-preemption failure (94 PASS / 3 unsupported SKIP / 1 FAIL) at `%LOCALAPPDATA%\MyOSProj\I05\final-x64-current-build\20261210-182847-837-qemu64-d91134e7`; an isolated repeat passed 100 PASS / 4 unsupported SKIP / 0 FAIL at `%LOCALAPPDATA%\MyOSProj\I05\final-x64-recheck\20261210-182915-569-qemu64-749608ce`. x64 Debug/Release builds passed after the final source change; no x64 controller code was changed. Current x64 `Kernel.bin` SHA-256: Debug `A67A6F356DA5716A091EE44C3EB99321BB69F293012A31608701FE97C01C5AC8`, Release `E193502FA4117D4BBFADB069DC297A40A63227F33E5EEBFE9D9CFB110D625860`; `BOOTX64.efi`: Debug `6F61605BFA9CE653BA708CA0AE8186C9FD2A8E9BAF28A25B4714AD31F0392E34`, Release `9E1EC29F65CDEE2335EBD7749CDEDF919DF3211AE19B59F3D95EDE6D96F3D4F9`.
- S10 follow-up: the failed KTest sampled peer progress before the flags workload; the original failure/retry above remain retained. A bounded x64 diagnostic rendezvous and end-of-workload peer sample now pass 10 `qemu64` and 5 `max` current-source runs with no KTest failures. The separately documented QMP `CpuHaltForever` stall is not established as the same issue. See [S10 evidence](S10-repair-intermittent-x64-timer-preemption.md) for builds, artifact hash and all run IDs.
- The additional user-supplied x64 QemuRunner serial log matches the current Debug setting in `QemuManager/Settings.json` (`Cpu: max`) and reports the x64 diagnostic suite PASS. It is supplemental: no run ID, result summary, or artifact hashes were supplied, so the provenance-backed counts above remain authoritative.

## Acceptance tests and evidence

- [x] GICv3 ACPI MADT selection, exception-frame capture/resume, virtual-timer IRQ, timer preemption, and complete diagnostic suite PASS.
- [x] GICv2 fallback implementation, positive ACPI MADT backend-selection evidence, virtual timer IRQ delivery and timer-driven preemption.
- [x] Full trap-frame preservation for supported GPR, SP, PSTATE and FP/SIMD state.
- [x] BSP exception-stack `KernelStack` ownership, unmapped guards, RW/NX permissions and execution lifetime.
- [x] Isolated ARM64 lower-guard write captured through the exception path; vector 4 FAR equals the trigger address.
- [x] x64 `max` and `qemu64` regressions remain passing (0 failures).
- [x] GICv2 and GICv3 each pass the complete ARM64 QEMU diagnostic suite with positive backend evidence. The broader `interrupts` and `guarded_stacks` checkpoint gates remain governed by the manifest and are not closed by this paired-backend task alone.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#I05
- Design Driver Interface/Tasks/T29-arm64-build-boot-and-interrupt-backend.md
- OS Event Model Design/T18-arm64-vector-entry-gic-and-timer.md
