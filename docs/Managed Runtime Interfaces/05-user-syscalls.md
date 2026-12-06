# User execution and syscalls

Read [Agent contract](AGENT-CONTRACT.md) and [Baseline](BASELINE.md). Assign one task per agent; prerequisites must be completed and validated before integration.

| ID | Task | Prerequisites | Wave |
|---|---|---|---:|
| U01 | [Prepare x64 trusted user entry frames](tasks/U01-prepare-x64-trusted-user-entry-frames.md) | M03, S05 | 6 |
| U02 | [Recoverable user exceptions](tasks/U02-recoverable-user-exceptions.md) | U01, S06 | 7 |
| U03 | [First isolated x64 user program](tasks/U03-first-isolated-x64-user-program.md) | U01, U02, M04 | 8 |
| U04 | [Secure native x64 syscall entry](tasks/U04-secure-native-x64-syscall-entry.md) | U03, M04 | 9 |
| U05 | [Kernel syscall service registration and ABI table](tasks/U05-kernel-syscall-service-registration-and-abi-table.md) | U04 | 10 |
| U06 | [Process/thread/memory/event native syscalls](tasks/U06-process-thread-memory-event-native-syscalls.md) | U05, O03, O05 | 11 |
| U07 | [ARM64 user mode and syscall entry](tasks/U07-arm64-user-mode-and-syscall-entry.md) | B03, I05, S07, U03 | 9 |

## Implementation checklist

- [ ] [U01 — Prepare x64 trusted user entry frames](tasks/U01-prepare-x64-trusted-user-entry-frames.md)
- [ ] [U02 — Recoverable user exceptions](tasks/U02-recoverable-user-exceptions.md)
- [ ] [U03 — First isolated x64 user program](tasks/U03-first-isolated-x64-user-program.md)
- [ ] [U04 — Secure native x64 syscall entry](tasks/U04-secure-native-x64-syscall-entry.md)
- [ ] [U05 — Kernel syscall service registration and ABI table](tasks/U05-kernel-syscall-service-registration-and-abi-table.md)
- [ ] [U06 — Process/thread/memory/event native syscalls](tasks/U06-process-thread-memory-event-native-syscalls.md)
- [ ] [U07 — ARM64 user mode and syscall entry](tasks/U07-arm64-user-mode-and-syscall-entry.md)
