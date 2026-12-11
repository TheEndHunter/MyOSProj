# S02 — Timed wait hardening and common time conversions

**Reviewed baseline:** `2ee4f76dd24e72590121621321b3dd5c295ff1ff`

**Final source revision:** `2ee4f76dd24e72590121621321b3dd5c295ff1ff` (working-tree changes; no commit created)

**Prerequisites:** S01 (VERIFIED)

**Wave:** 4 | **Status:** VERIFIED shared x64/ARM64 scope (2026-12-11)

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ThreadManager.cpp, KernelClock. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Extract checked duration-to-absolute-tick conversion
2. explicitly define zero, overflow, clock unavailable, timeout vs signal ordering and wake cancellation
3. test race at block/switch boundary and use monotonic source not APIC ticks


## Acceptance tests and evidence

- [x] Boundary and simultaneous signal/timeout tests, no double wake, no lost wake.
- [x] Masked IRQ expiry test passes.
- [x] Unsupported architectures return an explicit error status.

- [x] Existing applicable regression tests pass; exact commands and unavailable configurations are recorded below.
- [x] Relevant roadmaps, manifest and task index updated with architecture-specific evidence and limitations.

## Implementation and evidence (verified 2026-12-11)

### Shared implementation

- `KernelClock::ComputeDeadlineTicks` now owns checked milliseconds-to-absolute-monotonic-ticks conversion. Fractional ticks round upward; multiplication, duration-sum and absolute-deadline overflow are rejected with `InvalidParameters` rather than saturating. A zero duration returns the current tick without requiring a frequency.
- `ThreadManager` uses that common conversion and preserves the monotonic clock as the only deadline source; local APIC/virtual-timer ticks are availability checks only. Zero-duration sleep remains immediate; zero-duration event wait polls once. A pre-signaled event succeeds without reading the clock or timer. Unsupported architecture branches return `UnsupportedArchitecture` even for zero-duration calls.
- Event signaling and timer expiry remain serialized under the thread lock. The signal-first test verifies that signaling cancels the deadline; the timer callback signals after timeout processing on the same interrupt boundary and verifies timeout wins. Wake cancellation clears the deadline and a second wake is rejected. A deterministic block-to-switch hook covers the lost-wakeup boundary. Injected deadline-clock, timer and timer-notification clock failures verify explicit statuses and that clock loss wakes timed waiters rather than stranding them.
- The masked-interrupt test blocks a timed sleeper, then masks interrupts beyond its deadline using the monotonic counter; the pending timer interrupt wakes it after interrupt state is restored. Timer acknowledgment and deferred scheduling order are unchanged; existing source-aware IRQ/timer diagnostics pass in all captures.
- Identical ordered KTests on x64 and ARM64: checked conversion/overflow; zero and unavailable clock/timer; block-to-switch wake; signal before expiry; timeout before timer-boundary signal; cancellation/double wake; expiry while masked; and clock loss while blocked.

### Architecture-specific implementation and validation

- **x64:** shared behavior uses the existing APIC timer and scheduler path. Native Visual Studio MSBuild Debug/Release pass. Two current-source q35/TCG captures per CPU model pass: `max` 121 PASS/1 expected SKIP/0 FAIL and `qemu64` 118 PASS/4 expected SKIPs/0 FAIL. The max profile uses the reliable HPET fallback when invariant TSC validation skips; qemu64 uses FXSAVE fallback and skips unavailable AVX/YMM coverage. x87/SSE interrupt and asynchronous-switch diagnostics pass in both models. Debug `Kernel.bin` SHA-256: `C4E7872E98CEE91B0CE49384FC42C922883E93F13D121850076D1137B9B3AFA1`.
- **ARM64:** the same common timed-wait behavior uses the existing architectural counter and virtual-timer/GIC dispatch. Native Visual Studio MSBuild Debug/Release pass. Two current-source QemuRunner `virt`/`cortex-a710`/TCG, single-CPU baseline captures per controller pass for GICv2 and GICv3: each run 58 PASS/0 SKIP/0 FAIL and positively selects the requested GIC. Debug `Kernel.bin` SHA-256: `7B92B978DB10A64CA96E48BA3B9DFE7943A9A7299A8F044780821F0F712EC6E6`.

### Commands, retained captures and limitations

- Build matrix command (run for each `x64|ARM64` × `Debug|Release`):
  `& $msbuild '.\Kernel\Kernel.vcxproj' /t:Build "/p:Configuration=$configuration" "/p:Platform=$platform" '/p:SolutionDir=A:\Dev\Projects\MyOSProj\' /m /nologo /v:minimal`, with `$msbuild` resolved by Visual Studio 18.14.12504.191 `vswhere` to `MSBuild\Current\Bin\MSBuild.exe`. All four builds pass; existing D9025 and LNK4210 warnings remain.
- Harness self-test: `.\Tests\run-kernel-regression.ps1 -SelfTest` (PASS).
- x64 runtime: `.\Tests\run-kernel-regression.ps1 -Architecture x64 -CpuModels @('max','qemu64')`, run twice. Retained passing run IDs: `20261211-175623-225-max-5ed40c1b`, `20261211-175731-008-max-4f20b9cd`, `20261211-175637-953-qemu64-a7828d4b`, `20261211-175745-741-qemu64-cc522c5c`.
- ARM64 runtime: run `.\Tests\run-kernel-regression.ps1 -Architecture ARM64 -GicVersion 2 -Arm64Profiles @('baseline') -BuildCommand 'MSBuild.exe .\Kernel\Kernel.vcxproj /t:Build /p:Configuration=Debug /p:Platform=ARM64 /p:SolutionDir=A:\Dev\Projects\MyOSProj\'` and repeat with `-GicVersion 3`. Retained passing IDs: `arm64-baseline-gicv2-20261211-175657-928-53311c7c`, `arm64-baseline-gicv2-20261211-175805-940-3ce5f2c0`, `arm64-baseline-gicv3-20261211-175710-573-75412b57`, `arm64-baseline-gicv3-20261211-175813-128-6ed36d7f`.
- Captures and serial logs are retained under `%LOCALAPPDATA%\MyOSProj\KernelRegression\<run-id>\`. The harness SHA-256 is `6173DD3F0C9341D340D8F67178248DA47E1A5E953CBFCD1DCD2747AC28933787`.
- Initial failed diagnostic captures remain retained: max `20261211-175524-578-max-f96219cc` failed only the block/switch test because its fixture accidentally requested a zero-duration poll; qemu64 `20261211-175529-570-qemu64-79b9381e` also failed the timeout-boundary assertion because one counter represented both callback and waiter completion. The fixtures were corrected and both x64 models then passed twice. These were diagnostic-fixture defects, not x87/SSE or production timer failures. No recurrence of the previously recorded x87/SSE failures occurred; those diagnostics pass on all successful x64 captures.
- Runtime evidence is QEMU TCG, one CPU per run. No physical hardware or SMP claim is made. The repository has no Win32/x86 build configuration, so the explicit unsupported-architecture branch was not compiled or runtime-tested on x86; x64 and ARM64 are the required shared targets. No S05, P01, P09, work-queue, SMP, user-mode or syscall implementation began.

## Consolidated requirements / baseline-specific correction
Existing timed waits and sleep are implemented in 91232f6; harden and test overflow, zero duration, timeout/signal ordering and no-clock/no-timer statuses. Do not rebuild the existing single-CPU scheduler.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#S02
