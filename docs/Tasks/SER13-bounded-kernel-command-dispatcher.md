# SER13 — Bounded kernel command dispatcher

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER11, SER12  
**Wave:** 10 | **Status:** NOT_STARTED  
**Architecture scope:** `shared` (x64, ARM64)

## Objective and scope

Add a bounded command dispatcher over console sessions. Separate tokenization and command routing from transport and terminal decoding. Validate lengths and arguments, preserve the original caller/security context, and authorize every command independently.

## Acceptance criteria

- Malformed, oversized and unauthorized requests fail explicitly without invoking a handler.
- Command registration/lifetime and execution context are safe; no blocking work runs in an IRQ context.
- Equivalent command-dispatch diagnostics pass on x64 and ARM64.
