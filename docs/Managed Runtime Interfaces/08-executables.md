# Executable loader and ABI

Read [Agent contract](AGENT-CONTRACT.md) and [Baseline](BASELINE.md). Assign one task per agent; prerequisites must be completed and validated before integration.

| ID | Task | Prerequisites | Wave |
|---|---|---|---:|
| L01 | [Common executable image contract](tasks/L01-common-executable-image-contract.md) | B01 | 2 |
| L02 | [PE32 and PE32+ image validation](tasks/L02-pe32-and-pe32-image-validation.md) | L01 | 3 |
| L03 | [ELF32 and ELF64 image validation](tasks/L03-elf32-and-elf64-image-validation.md) | L01 | 3 |
| L04 | [Common image mapper and relocations](tasks/L04-common-image-mapper-and-relocations.md) | L02, L03, M02 | 4 |
| L05 | [Native executable process launch](tasks/L05-native-executable-process-launch.md) | L04, U03, S06 | 9 |
| L06 | [PE imports/exports and ELF dynamic linking](tasks/L06-pe-imports-exports-and-elf-dynamic-linking.md) | L04 | 5 |
| L07 | [TLS, CRT and unwind contract](tasks/L07-tls-crt-and-unwind-contract.md) | L05, L06 | 10 |
| L08 | [MyOS ABI metadata and toolchain probes](tasks/L08-myos-abi-metadata-and-toolchain-probes.md) | L01 | 3 |

## Implementation checklist

- [ ] [L01 — Common executable image contract](tasks/L01-common-executable-image-contract.md)
- [ ] [L02 — PE32 and PE32+ image validation](tasks/L02-pe32-and-pe32-image-validation.md)
- [ ] [L03 — ELF32 and ELF64 image validation](tasks/L03-elf32-and-elf64-image-validation.md)
- [ ] [L04 — Common image mapper and relocations](tasks/L04-common-image-mapper-and-relocations.md)
- [ ] [L05 — Native executable process launch](tasks/L05-native-executable-process-launch.md)
- [ ] [L06 — PE imports/exports and ELF dynamic linking](tasks/L06-pe-imports-exports-and-elf-dynamic-linking.md)
- [ ] [L07 — TLS, CRT and unwind contract](tasks/L07-tls-crt-and-unwind-contract.md)
- [ ] [L08 — MyOS ABI metadata and toolchain probes](tasks/L08-myos-abi-metadata-and-toolchain-probes.md)
