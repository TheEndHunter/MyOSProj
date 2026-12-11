# SER14 — Headless kernel console integration

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER08, SER09, SER10, SER11, SER12, SER13  
**Wave:** 11 | **Status:** NOT_STARTED  
**Architecture scope:** `shared` (x64, ARM64)

## Objective and scope

Integrate the common providers, terminal, session security and dispatcher into an explicitly enabled headless kernel diagnostic console. Preserve ordinary regression completion markers and do not start an interactive shell by default. Keep serial transport independent of shell behavior.

## Acceptance criteria

- QemuRunner can enter an explicitly configured session, exchange commands and responses, and capture logs on x64 and ARM64.
- Ordinary regression profiles remain non-interactive and bounded.
- Shared diagnostics execute in a consistent order; architecture-specific capability SKIPs are identified.
