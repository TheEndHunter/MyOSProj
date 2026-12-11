# SER15 — PS/2 keyboard console provider

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER14, I08, D14  
**Wave:** 13 | **Status:** NOT_STARTED  
**Architecture scope:** `hardware_conditional` (x64, ARM64)

## Objective and scope

Integrate the existing PS/2 keyboard/device path as a console input provider through the common provider contract. Discover and authorize resources through existing device/IRQ ownership services; do not hard-code an assumed controller or bypass I08/D14. Preserve the provider API where hardware is absent.

## Acceptance criteria

- Capability discovery distinguishes missing hardware from an unimplemented backend.
- Keyboard input reaches the same terminal/session pipeline without shell changes.
- Resource ownership, IRQ lifetime and disconnect behavior are safe. Unsupported platform/device configurations are explicit SKIPs with follow-up evidence.
