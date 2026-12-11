# I07 — Split exception dispatch from interrupt dispatch on x64

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** I01, I06, I05

**Wave:** 5 | **Status:** VERIFIED (shared x64/ARM64 scope; 2026-12-11)

**Architecture scope:** `shared`; retain the existing x64 task identity and implement equivalent exception/interrupt dispatch separation on ARM64 after I05. Use portable source identity with native trap frames; do not duplicate I05 entry code.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Implementation

- Added a shared trap classification contract with architecture-native trap-frame implementations. The classifiers distinguish synchronous exceptions, maskable interrupts, emergency traps, system calls and spurious delivery; x64 records error-code validity, page-fault access bits, captured CR2 validity, privilege origin and stack-field validity. ARM64 classifies native vector slots, ESR, FAR, origin and IRQ/FIQ/SError delivery.
- x64 exception classification runs before IRQ lookup. CR2 is read immediately on #PF entry. Exceptions, NMI, syscall and spurious paths do not acknowledge an interrupt; only maskable IRQs enter the general dispatch path. The local scheduler timer is core-owned and dispatched directly. x64 vectors 0–31, timer 0x30, syscall 0x80 and spurious 0xFF reject general registry registration and removal.
- ARM64 keeps synchronous exceptions separate from IRQ/FIQ/SError vectors, reads the GIC interrupt ID and acknowledge token before dispatch, sends the local timer PPI directly to the core timer path, rejects generic handler registration and removal for that PPI, acknowledges only real GIC interrupts, and leaves spurious IDs unacknowledged. GIC SPI 48 remains registerable and distinct from the timer source.
- Debug builds permit recovery only for the armed x64 `INT 3` at its exact expected RIP or ARM64 `BRK #0x51` at the exact expected ELR; ARM64 advances only that known instruction by four bytes. Other faults remain fail-closed. Fatal x64 exception/unhandled-interrupt paths write polled serial diagnostics and halt; the serial write path uses no lock.
- Existing trap-frame and scheduler-context layouts remain separate. No user-fault delivery, syscall service, or concurrent SMP scheduling was enabled.

## Source anchors
`LibKernel/System/Interrupts/ExceptionDispatcher.*`, `InterruptDispatcher.*`, `InterruptArchitecture.*`, `KernelPanic.*`, `InterruptStubsX64.asm`, `InterruptStubsARM64.asm`, `Kernel/Kernel.cpp`, `Tests/run-kernel-regression.ps1`, and `LibKernel/LibKernel.vcxproj`.

## Implementation steps
1. Add x64 classifier mapping vectors, error bits and origin (CS privilege) to portable exception class. Capture CR2 immediately for #PF before nested faults can overwrite it; record validity of stack fields per actual entry shape.
2. Route CPU exceptions to ExceptionDispatcher before IRQ lookup. Distinguish NMI as emergency interrupt, not normal exception. Preserve #DF/#MC/NMI and unknown kernel faults as allocation-free fatal paths.
3. Implement explicitly allowlisted test recovery for a controlled breakpoint with known instruction semantics; never simply increment RIP for arbitrary faults. Provide user-fault delivery seam that fails closed until U02.
4. Reject registration of CPU exceptions, spurious, scheduler and syscall vectors in general IRQ registry except core-owned internal paths. Migrate any existing debug-vector tests to explicit test-only hooks.
5. Keep trap frame and async scheduling frame distinct; if assembly offsets change update assertions and all call sites together. Preserve x64 shadow space, alignment, DF and bounded extended state.

## Validation and evidence

- [x] Native Visual Studio MSBuild 18.14.0: Kernel Debug/Release builds pass for x64 and ARM64. Existing D9025/LNK4210 warnings remain; there are no build errors.
- [x] `Tests/run-kernel-regression.ps1 -SelfTest` passes, including required-diagnostic enforcement for both architectures.
- [x] x64 QEMU TCG, single CPU: `max` 112 PASS / 1 unsupported SKIP / 0 FAIL (`20261211-100909-361-max-23f973fd`); `qemu64` 109 PASS / 4 unsupported SKIPs / 0 FAIL (`20261211-100923-997-qemu64-ecb0c776`). Both captures include native classifier, reserved-vector, controlled-breakpoint and overall dispatch-separation PASS markers.
- [x] ARM64 QemuRunner TCG, single CPU: GICv2 baseline 49 PASS / 0 SKIP / 0 FAIL (`arm64-baseline-gicv2-20261211-100947-551-56758fff`) and no-framebuffer 48/0/0 (`arm64-no-framebuffer-gicv2-20261211-100954-782-5e3e211c`); GICv3 baseline 49/0/0 (`arm64-baseline-gicv3-20261211-100958-530-14b83513`) and no-framebuffer 48/0/0 (`arm64-no-framebuffer-gicv3-20261211-101002-104-1437a21f`). All captures include native classifier, timer-PPI registry rejection/SPI 48 registration, controlled-breakpoint and overall dispatch-separation PASS markers; virtual timer delivery and timer-preemption diagnostics also pass.
- [x] Current-source ARM64 capture metadata records source revision `b092b47a1370c64d3b011487464aba43ce800e7d`, source-diff SHA-256 `C50028CD56D5C0E7FECE557CB2859A26A09F92ECD5BF1FC9576C82AD8DE2A0A9`, and harness SHA-256 `FE1F996A40767C2F9FF643FBED9A3AAFEECDEA8F2C887606CF52834D25D80AF5`. Debug Kernel.bin SHA-256: x64 `DAA9C41219CD23129FC7C3562293146029B888B45D92A2BD2F7B3645B1798DE8`; ARM64 `EFC6289DE6F8352A14564D059104C076571D9955326E0813A3C9887C3CB85B6A`.

## Scope limits

- Runtime evidence is QEMU TCG only, with one CPU. Physical hardware, SMP, other GIC/platform combinations for this task, and x86/RISC-V implementations are not claimed.
- User-origin faults and non-diagnostic syscall entry remain fail-closed pending their existing follow-up tasks. No user syscall ABI or arbitrary exception-resume path was added.
- The `interrupts` checkpoint remains open until I02 passes; no concurrent SMP scheduling was started.

## Out of scope / safety boundary
No pageable handlers, demand paging, external module dispatch or arbitrary resume.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/T04-split-exception-dispatch-from-interrupt-dispatch-on-x64.md
