# SER10 — Common console provider and session contract

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER06  
**Wave:** 8 | **Status:** NOT_STARTED  
**Architecture scope:** `shared` (x64, ARM64)

## Objective and scope

Separate serial transport from console input/output providers and sessions. Define architecture-independent, fixed-width contracts that allow serial, PS/2, USB HID, VirtIO and graphical providers without exposing UART registers or binding shell logic to a device. Preserve existing console output behavior.

## Acceptance criteria

- Provider capability, lifecycle, status, ownership and session contracts are common across x64 and ARM64.
- A provider can be absent without removing the API; unsupported features return explicit statuses.
- No session, parser or command policy is embedded in `KernelSerial`.
