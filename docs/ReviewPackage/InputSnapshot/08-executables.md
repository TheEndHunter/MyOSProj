# Executable loading and ABI

8 tasks; 0 verified. Canonical task specifications linked within each card.

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [L01 — Common executable image contract](tasks/L01-common-executable-image-contract.md) | VERIFICATION_REQUIRED | 2 | x64, ARM64 | — |
| [L02 — PE32 and PE32+ image validation](tasks/L02-pe32-and-pe32-image-validation.md) | VERIFICATION_REQUIRED | 3 | x64, ARM64 | L01 |
| [L03 — ELF32 and ELF64 image validation](tasks/L03-elf32-and-elf64-image-validation.md) | VERIFICATION_REQUIRED | 3 | x64, ARM64 | L01 |
| [L08 — MyOS ABI metadata and toolchain probes](tasks/L08-myos-abi-metadata-and-toolchain-probes.md) | VERIFICATION_REQUIRED | 3 | x64, ARM64 | L01 |
| [L04 — Common image mapper and relocations](tasks/L04-common-image-mapper-and-relocations.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | L02, L03 |
| [L06 — PE imports/exports and ELF dynamic linking](tasks/L06-pe-imports-exports-and-elf-dynamic-linking.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | L04 |
| [L05 — Native executable process launch](tasks/L05-native-executable-process-launch.md) | VERIFICATION_REQUIRED | 12 | x64, ARM64 | L04, U03, S06, U07 |
| [L07 — TLS, CRT and unwind contract](tasks/L07-tls-crt-and-unwind-contract.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | L05, L06 |
