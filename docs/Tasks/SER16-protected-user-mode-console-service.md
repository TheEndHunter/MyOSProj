# SER16 — Protected user-mode console service

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER12, O02, O05, U03, U05, U06, U07, L05  
**Wave:** 14 | **Status:** NOT_STARTED  
**Architecture scope:** `shared` (x64, ARM64)

## Objective and scope

Move ordinary interactive shell/session behavior into a protected user-mode service using the common process, thread, scheduler, memory, object, capability and syscall infrastructure. Keep mandatory authorization in common kernel services; do not create a separate scheduler/process model or grant authority from executable metadata.

## Acceptance criteria

- Protected console service runs on both architectures with equivalent APIs, ownership, failure and capability semantics.
- Kernel diagnostic/panic output remains available independently of user-mode services.
- A service crash or unavailable user execution does not weaken kernel security or leave devices/resources owned indefinitely.
- Native user-entry/syscall, object/capability and process-launch gates are verified before this task starts.
