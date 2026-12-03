# Implementation Phase 3 — Unified Process, Thread and Scheduling Infrastructure

Read the repository instructions and verify that the interrupt and virtual memory foundations are operational.

Implement one common process and thread infrastructure for all future MyOS execution personalities.

## Common process model

Introduce a Process Control Block or equivalent kernel object.

Maintain information for:

- Native process identifier.
- Parent process identity.
- Process ancestry.
- Executable identity.
- Target architecture.
- Execution subsystem.
- Syscall ABI.
- Logical privilege ring.
- Address space.
- Security token reference.
- Kernel object handle table.
- Owned threads.
- Resource limits.
- Exit status.
- Process lifetime state.
- Subsystem-specific extension context.

Use explicit object ownership and reference counting or an equivalent safe lifetime mechanism.

Do not grant access to another process solely because it is a parent or child.

Distinguish native process identities from future subsystem-specific PID representations.

## Common thread model

Introduce a Thread Control Block or equivalent kernel object.

Maintain:

- Native thread identifier.
- Owning process.
- Thread state.
- Priority.
- CPU affinity.
- Architecture-specific execution context.
- Private kernel stack.
- Optional user stack.
- Extended CPU state.
- Thread-local storage state.
- Wait context.
- Preemption state.
- Cancellation and termination state.
- Active syscall context.
- Subsystem-specific extension context.

Support thread states including Created, Ready, Running, Blocked, Suspended, Terminating and Terminated.

Ensure transitions are atomic or appropriately synchronised.

## Kernel tasks and modules

Represent the kernel as a system execution environment.

Support kernel worker threads.

Allow R1 drivers to execute through authorised callbacks, interrupt handlers and worker threads without requiring an independent process for every driver.

Track executing module identity where relevant for auditing and driver lifecycle management.

Do not treat dynamically loaded libraries as independent scheduled processes.

## Context switching

Implement architecture-specific context-switching mechanisms behind common interfaces.

For x64, preserve all required register, stack, flags, address-space, TLS and extended CPU state.

Define the difference between voluntary context-switch frames and asynchronously interrupted execution contexts.

Ensure their interaction is correct.

Use fresh, initialised stacks and CPU state for new threads.

Prevent register or memory information leaking between threads.

Do not switch execution while holding locks or in contexts where rescheduling is unsafe.

## Scheduler

Implement a single architecture-independent scheduler.

Begin with:

- One logical CPU.
- Cooperative kernel threads.
- Round-robin scheduling.
- Idle thread.
- Kernel worker threads.
- Timer-driven preemption.
- Blocking and waking.
- Thread sleep and timeout handling.

Make scheduler policy replaceable internally without allowing external modules to bypass core scheduling invariants.

Add priorities incrementally.

Prepare per-CPU scheduler state and affinity interfaces for SMP.

Do not implement advanced load balancing before basic scheduling is reliable.

## Synchronisation

Implement or improve:

- Atomic operations.
- Architecture-independent spinlocks.
- IRQ-safe spinlocks.
- Mutexes.
- Wait queues.
- Events.
- Semaphores.
- Completion objects.
- Condition variables where appropriate.

Prevent missed wakeups.

Prevent sleeping while holding spinlocks.

Define a lock-ordering policy.

Ensure local interrupt state and preemption state are restored correctly.

Support safe termination or cancellation of blocked threads.

## Deferred work

Introduce immediate interrupt handlers, deferred callbacks and scheduled kernel worker threads.

Keep interrupt handlers short and nonblocking.

Allow drivers such as AHCI to signal completion and wake waiting threads.

Do not perform complex filesystem operations directly in interrupt context.

## Acceptance criteria

- Multiple kernel threads execute reliably.
- Threads can voluntarily yield.
- Timer-driven preemption works.
- Sleeping threads wake at the appropriate time.
- Blocking on an event does not consume CPU time through polling.
- Thread termination releases resources safely.
- Distinct threads retain their own register and SIMD state.
- Existing interrupt-driven storage functionality remains operational.
- Scheduler behaviour is independent of executable format and subsystem.
- Unsupported architecture backends are reported explicitly.

Add deterministic QEMU tests for thread switching, register preservation, wait queues and timer-driven scheduling.

Keep user-mode process execution disabled until the mandatory security foundation is available.

Document the resulting implementation and stop at a stable checkpoint.