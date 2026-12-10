# VCRYPTO — Cryptography provider contract and first test provider

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** D19  
**Unverified prerequisites:** D19  
**Wave:** 17  
**Architecture scope:** `hardware_conditional` — x64, ARM64  
**Parity tracking links (not dependencies):** None  
**Canonical task:** [`docs/Tasks/VCRYPTO-cryptography-provider-contract-and-first-test-provider.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/VCRYPTO-cryptography-provider-contract-and-first-test-provider.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

Equivalent common behavior on both primary ISAs where hardware is available; report unsupported variants.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Implementation brief (local summary)

Define versioned provider contract for vetted cryptographic provider algorithms, key handles, usage restrictions and verified test vectors. Use D19 discovery and scoped rights. Keep fake/test provider separate from production; do not claim hardware support without backend.

## Acceptance focus

Test malformed size, unauthorized call, absent provider, bounded queue/timeout, cancellation, provider death and cleanup; use real hardware evidence only when implemented.

## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
