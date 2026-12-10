# User execution and syscall services

11 tasks; 0 verified. Canonical task specifications linked within each card.

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [U01 — Prepare x64 trusted user entry frames](tasks/U01-prepare-x64-trusted-user-entry-frames.md) | VERIFICATION_REQUIRED | 7 | x64 | S05, M08, I07, M04 |
| [U02 — Recoverable user exceptions](tasks/U02-recoverable-user-exceptions.md) | VERIFICATION_REQUIRED | 8 | x64 | U01, S06 |
| [U03 — First isolated x64 user program](tasks/U03-first-isolated-x64-user-program.md) | VERIFICATION_REQUIRED | 9 | x64 | U01, U02, M04 |
| [U08 — Trusted syscall context and ABI decoder](tasks/U08-trusted-syscall-context-and-abi-decoder.md) | VERIFICATION_REQUIRED | 10 | x64, ARM64 | U03, M04, I06 |
| [U04 — Secure native x64 syscall entry](tasks/U04-secure-native-x64-syscall-entry.md) | VERIFICATION_REQUIRED | 11 | x64 | U03, M04, U08 |
| [U07 — ARM64 user mode and syscall entry](tasks/U07-arm64-user-mode-and-syscall-entry.md) | VERIFICATION_REQUIRED | 11 | ARM64 | S07, U03, I06, U08 |
| [U05 — Kernel syscall service registration and ABI table](tasks/U05-kernel-syscall-service-registration-and-abi-table.md) | VERIFICATION_REQUIRED | 12 | x64, ARM64 | U04, D10, U07 |
| [U06 — Process/thread/memory/event native syscalls](tasks/U06-process-thread-memory-event-native-syscalls.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | U05, O03, O05, O06 |
| [U09 — Native memory, handles and shared-memory services](tasks/U09-native-memory-handles-and-shared-memory-services.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | U05, O05, H03, U06 |
| [U10 — Synchronization, timers and IPC syscall services](tasks/U10-synchronization-timers-and-ipc-syscall-services.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | U05, C02, U09, O04 |
| [U11 — Native security, device and module administration services](tasks/U11-native-security-device-and-module-administration-services.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | U05, D09, D04, D14, O05 |
