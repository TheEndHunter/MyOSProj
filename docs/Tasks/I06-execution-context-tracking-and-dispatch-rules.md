# I06 — Execution-context tracking and dispatch rules

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** I01

**Wave:** 4 | **Status:** VERIFIED (shared x64/ARM64 scope; 2026-12-11)

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Implementation
- Added shared execution-context categories for passive thread, syscall, maskable interrupt, synchronous fault and emergency/NMI. Per-CPU accounting retains the previous context and original interrupt state through nested scopes; invalid transitions and nesting overflow/underflow invalidate accounting and fail closed.
- Preserved existing preemption-disable, interrupt-nesting and deferred-reschedule accounting. `CanBlock`, `CanAllocate` and `CanSchedule` now gate thread-manager and dispatcher operations. IRQ handlers cannot block, register or unregister handlers; scheduler entry and blocking require passive-thread context. `Yield` returns `PreemptionDisabled` while preemption is disabled.
- x64 and ARM64 entry paths classify native vectors before dispatch. Top-level interrupt context remains active through dispatch and EOI; timer scheduling is requested only after the context scope ends.
- Added one shared diagnostic, required by the regression harness on both architectures. It checks passive-worker eligibility; disabled-preemption scheduling; nested context and saved-state restoration; dispatch restrictions in syscall, fault and emergency contexts; IRQ dispatch/lifecycle restrictions; overflow, underflow and invalid transitions.
- Appended `InvalidExecutionContext` to existing status enums without changing previous values. No existing public function signature or assembly frame layout changed. Concurrent SMP scheduling remains out of scope.

## Architecture-specific entry behavior
- x64 classifies native exceptions, `INT 0x80`, maskable IRQs and unexpected vectors using the x64 trap frame and flags. The syscall vector remains reserved; no syscall service is enabled.
- ARM64 classifies IRQ vector entries and uses the exception syndrome and saved program status to identify EL0 SVC. SVC is classified but no syscall service is enabled. GIC acknowledgment remains in the ARM64 backend and precedes any timer-driven scheduling.
- The common policy is shared. CPU-local state remains limited to the current single-CPU execution model; per-CPU SMP state is not claimed. Physical-hardware validation is not claimed.

## Source anchors
`LibKernel/System/Synchronization/Preemption.h`; `LibKernel/System/Architecture/CpuArchitecture.cpp`; `LibKernel/System/Interrupts/InterruptDispatcher.h`; `LibKernel/System/Interrupts/InterruptDispatcher.cpp`; `LibKernel/System/Processes/ThreadManager.h`; `LibKernel/System/Processes/ThreadManager.cpp`; `Kernel/Kernel.cpp`; `Tests/run-kernel-regression.ps1`.

## Implementation steps
1. Introduce context classification for passive thread, syscall, maskable IRQ, synchronous fault and emergency/NMI. Maintain separate nesting and original interrupt state; classify before ordinary dispatch, not only around registered callbacks.
2. Preserve existing preemption accounting and ensure scheduling occurs only after top-level eligible IRQ completion/EOI. No ordinary lock or dynamic allocation in emergency paths.
3. Expose internal CanBlock, CanAllocate and CanSchedule checks; use them at dispatcher/lifecycle boundaries. Treat synchronous kernel faults as nonblocking unless a later explicitly safe recovery path allows it.
4. Ensure accounting updates use balanced scopes and fail closed on overflow/underflow. Keep BootstrapCpuState until P02 supplies per-CPU storage.
5. Document lock ordering and distinguish privilege, execution context and priority; do not pretend software priority numbers configure hardware priorities.

## Acceptance tests / definition of done
- [x] Test nested contexts, saved interrupt-state restoration, preemption-disabled `Yield`, and fail-closed invalid transitions.
- [x] Verify IRQ dispatch cannot block or change handler registration; passive worker context permits the safe operations.
- [x] Verify syscall, synchronous-fault and emergency contexts are not admitted to ordinary dispatch or scheduling.
- [x] Existing deferred-preemption, register/extended-state and timer-preemption diagnostics pass on both required architectures.

## Current-source verification (2026-12-11)
- Tested repository HEAD: `b092b47a1370c64d3b011487464aba43ce800e7d`, with uncommitted source changes. Kernel/boot source-diff SHA-256: `507B504CA761334EDD1079FB534405D00C8FECAA96C082937803F61ECB4AC666`.
- Native Visual Studio 2026 MSBuild 18.14.0 `Kernel\Kernel.vcxproj` builds passed for x64 Debug, x64 Release, ARM64 Debug and ARM64 Release. Existing D9025 and LNK4210 warnings remain; there were no build errors. An earlier ARM64 Debug compile caught an unqualified test call; the call was qualified and the final full matrix passed.

  ```powershell
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Release -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Release -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  ```

- Regression harness self-test passed: `& '.\Tests\run-kernel-regression.ps1' -SelfTest`.
- Final Debug regression captures all contain the execution-context diagnostic and the architecture-specific suite completion marker:

  | Architecture/profile | Result | Capture |
  |---|---:|---|
  | x64 QEMU TCG `max` | 108 PASS / 1 unsupported SKIP / 0 FAIL | `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261211-093315-107-max-f0777c2a` |
  | x64 QEMU TCG `qemu64` | 105 PASS / 4 unsupported SKIPs / 0 FAIL | `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261211-093329-762-qemu64-a5b9c892` |
  | ARM64 QemuRunner GICv3 baseline (`virt`, `cortex-a710`, TCG) | 45 PASS / 0 SKIP / 0 FAIL | `%LOCALAPPDATA%\MyOSProj\KernelRegression\arm64-baseline-gicv3-20261211-093349-614-de96d214` |
  | ARM64 QemuRunner GICv3 no-framebuffer (`virt`, `cortex-a710`, TCG) | 44 PASS / 0 SKIP / 0 FAIL | `%LOCALAPPDATA%\MyOSProj\KernelRegression\arm64-no-framebuffer-gicv3-20261211-093353-954-eed562ae` |

- Runtime commands:

  ```powershell
  & '.\Tests\run-kernel-regression.ps1' -QemuPath 'C:\Program Files\qemu\qemu-system-x86_64.exe' -ImageDirectory '.\bin\x64\Debug' -OvmfDirectory '.\Tools\x64\Debug\QemuRunner\OVMF_BIN\Latest\x64\Debug' -TimeoutSeconds 180
  $buildCommand = 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & '.\Tests\run-kernel-regression.ps1' -Architecture ARM64 -BuildCommand $buildCommand -TimeoutSeconds 180
  ```

- Debug kernel artifact SHA-256: x64 `91778F1663360E5509E466E35702820BD29C056D56CA38A0145417470261CC6C`; ARM64 `6A3453E1F4BD9EAABB950C8EEE201AFD503DA1A212D2FAFFB916FDFCEB526938`.
- Runtime is single-CPU QEMU TCG. Unsupported x64 optional CPU features are SKIPs, not failures. No physical-hardware or SMP behavior is claimed. I07 exception/interrupt separation is now verified; I02 remains required for the `interrupts` checkpoint. Native syscall services remain unimplemented and are tracked by U08, U04 and U07.

## Out of scope / safety boundary
Do not implement SMP or change assembly frame layout.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/T02-execution-context-tracking-and-dispatch-rules.md
