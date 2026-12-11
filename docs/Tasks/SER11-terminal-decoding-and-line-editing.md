# SER11 — Terminal decoding and line editing

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER10  
**Wave:** 9 | **Status:** NOT_STARTED  
**Architecture scope:** `shared` (x64, ARM64)

## Objective and scope

Implement bounded terminal input decoding and output encoding independently of serial hardware. Support UTF-8, Enter, backspace, common arrow-key/control sequences and explicitly defined handling for malformed or truncated input. Keep all input untrusted and bounded; do not authorize commands here.

## Acceptance criteria

- Identical decoder semantics and diagnostics run on x64 and ARM64.
- Malformed, incomplete and oversized sequences fail safely without buffer overrun or unbounded work.
- Serial and future input providers use the same terminal contract.
