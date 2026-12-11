# SER12 — Capability-controlled console access

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER10  
**Wave:** 9 | **Status:** NOT_STARTED  
**Architecture scope:** `shared` (x64, ARM64)

## Objective and scope

Gate console sessions and commands with kernel-owned identity and explicit capabilities. Default deny; a request, administrator label or compatibility personality does not grant access. Preserve caller identity and do not let child processes or providers elevate authority. If O02/O05 are not ready, use only a minimal internal policy that cannot bypass their eventual enforcement.

## Acceptance criteria

- Unauthorized session and command access is denied on both architectures.
- Capability scope, ownership, expiry/revocation behavior and audit outcome are explicit.
- Common security diagnostics run in the same order; no privileged command is exposed by an unchecked text parser.
