# Implementation Phase 1 — Interrupts, Exceptions and CPU Infrastructure

Read .github/copilot-instructions.md and the existing architecture roadmap before making changes.

Inspect the current repository and implement a reliable architecture-independent interrupt and exception infrastructure.

Begin with x64 while designing common interfaces suitable for ARM64 and future RISC-V64.

## Existing implementation

Review the current equivalents of:

- LibKernel/System/Interrupts/InterruptArchitecture.cpp
- LibKernel/System/Interrupts/InterruptArchitecture.h
- LibKernel/System/Interrupts/InterruptDispatcher.cpp
- LibKernel/System/Interrupts/InterruptDispatcher.h
- LibKernel/System/Interrupts/InterruptStubsX64.asm
- LibKernel/System/Interrupts/InterruptStubsX86.asm
- LibKernel/System/MemoryManagement/GDT/
- LibKernel/System/Synchronization/SpinLock.h
- Kernel/Kernel.cpp

Verify previously identified problems against the current working tree rather than assuming they still exist.

## Objectives

Separate CPU trap entry, exception handling, hardware interrupt handling, interrupt controller management and future syscall entry.

### Architecture abstraction

Introduce common interfaces for:

- CPU initialisation.
- Interrupt state management.
- Saving and restoring interrupt state.
- CPU relaxation.
- Memory barriers.
- Hardware interrupt controllers.
- Exception handling.
- Architecture-specific CPU context.
- Architecture-specific trap frames.
- Kernel and exception stacks.

Organise architecture-specific implementations logically under Arch/X64, Arch/X86, Arch/ARM64 and future Arch/RISCV64 directories.

Do not duplicate architecture-independent dispatcher logic.

### x64 interrupt entry

Review and correct the existing assembly interrupt stubs.

Ensure:

- Correct MSVC x64 calling convention.
- Correct 32-byte shadow-space reservation.
- Correct stack alignment before C++ calls.
- Preservation of interrupted register state.
- Correct handling of CPU-pushed error codes.
- Normalised trap-frame layout.
- Correct vector identity.
- Safe handling of nested interrupts.
- Correct direction flag handling.
- Correct interrupt return behaviour.
- Proper distinction between kernel-mode and user-mode entry.

Use compile-time assertions and shared offset definitions to prevent disagreement between assembly and C++ trap-frame layouts.

Do not assume that all CPU exceptions push an error code.

Do not route different interrupt vectors through a shared stub that loses the original vector identity.

### GDT and TSS

Review the existing GDT and TSS implementation.

Establish kernel-owned descriptor tables.

Prepare valid supervisor and user-mode segment descriptors.

Implement per-CPU TSS infrastructure.

Provide support for:

- Ring-transition kernel stacks.
- Interrupt Stack Table entries.
- Dedicated emergency exception stacks.
- Double-fault handling.
- Appropriate NMI and machine-check handling.

Do not enable user-mode transitions until the corresponding memory protection infrastructure is available.

### Extended CPU state

Define a policy for preserving floating-point, SIMD and other extended processor state.

Detect supported CPU features before enabling them.

Use FXSAVE/FXRSTOR or XSAVE/XRSTOR where appropriate and supported.

Ensure asynchronous interrupt handlers cannot corrupt interrupted execution state.

Initially favour correctness and eager state preservation over complex lazy context switching.

### Exception handling

Implement proper handlers for supported CPU exceptions, including:

- Divide errors.
- Invalid instructions.
- General protection faults.
- Page faults.
- Breakpoints.
- Debug exceptions.
- Stack-related faults.
- Double faults.
- Other architecturally defined exceptions.

Create a common exception information representation while preserving architecture-specific details.

Provide diagnostic reporting containing the exception type, instruction address, error code and relevant register state.

Do not use ordinary interrupt acknowledgement for CPU exceptions.

Do not attempt to resume execution after an unrecoverable kernel exception.

Introduce a minimal kernel panic facility that does not depend on normal scheduling, filesystem access or complex memory allocation.

### Interrupt controller management

Refactor interrupt controller functionality behind a common interface.

For x64, support the existing local APIC and x2APIC infrastructure.

Prepare interfaces for I/O APIC, MSI and MSI-X support.

Implement interrupt vector allocation rather than requiring drivers to choose arbitrary vectors.

Reserve CPU exception vectors and kernel-owned vectors.

Ensure interrupt acknowledgement follows the requirements of the actual interrupt source.

Handle spurious interrupts correctly.

### Interrupt handler lifetime

Correct registration, dispatch and unregistration races.

Do not invoke callbacks while holding registry modification locks.

Prevent handler context destruction while a callback remains active.

Define interrupt-handler execution restrictions.

Introduce architecture-independent IRQ-safe spinlocks that preserve previous interrupt state.

### Timer infrastructure

Introduce a common monotonic timer interface.

Implement an initial supported x64 scheduling timer, using appropriate APIC timer and calibration mechanisms.

Allow timer interrupt registration without introducing the full scheduler in this phase.

### ARM64 preparation

Define appropriate backend interfaces for:

- EL1 exception vectors.
- Synchronous exception handling.
- IRQ and FIQ handling.
- Generic architectural timer.
- GIC interrupt controller support.

Implement functionality where supported by the current project and test environment.

Report unsupported functionality honestly.

## Acceptance criteria

- Existing x64 kernel boots successfully.
- Existing AHCI interrupt functionality remains operational.
- Interrupt handlers receive the correct interrupt identity.
- Assembly and C++ trap-frame layouts agree.
- Intentional breakpoint and invalid-instruction tests produce meaningful diagnostics.
- CPU exceptions do not incorrectly acknowledge hardware controllers.
- Interrupt registration and removal have defined lifetime guarantees.
- Timer interrupts can be received reliably.
- No unnecessary bootloader dependencies are introduced.

Use separate destructive exception test configurations where necessary.

Do not implement process scheduling, full syscall dispatch or compatibility subsystems during this phase.

Update docs/KERNEL_EXECUTION_ROADMAP.md.

Report actual code changes, build results, QEMU results, unresolved architecture issues and recommended next steps.

Stop at a stable checkpoint.
