# B05 — Freestanding CRT and dependency audit

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFIED  
**Prerequisites:** B01  
**Unverified prerequisites:** None  
**Wave:** 2  
**Architecture scope:** `shared` — x64, ARM64  
**Parity tracking links (not dependencies):** None  
**Canonical task:** [`docs/Tasks/B05-freestanding-crt-and-dependency-audit.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/B05-freestanding-crt-and-dependency-audit.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

x64 max/qemu64 and ARM64 CRT/context tests; distinguish historic evidence.

## Recorded evidence

8506c1d4: x64 max 90 PASS/1 SKIP/0 FAIL; qemu64 87/4/0; ARM64 GICv3 25/0/0; CRT exactly-once and context diagnostics.

## Action

Do not reimplement this task or mark it pending. Preserve the scoped acceptance record and run applicable regressions when dependent work changes it. Exact commands, source diffs and artifact hashes are in the canonical task. A historical PASS is not a fresh run.
