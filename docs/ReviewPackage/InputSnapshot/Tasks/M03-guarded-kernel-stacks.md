# M03 — Guarded kernel stacks

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFIED  
**Prerequisites:** M01  
**Unverified prerequisites:** None  
**Wave:** 3  
**Architecture scope:** `shared` — x64, ARM64  
**Parity tracking links (not dependencies):** None  
**Canonical task:** [`docs/Tasks/M03-guarded-kernel-stacks.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/M03-guarded-kernel-stacks.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

Common thread-stack contract verified on both. Do not recreate removed x64 resume stack. M08/I05 own BSP stacks; M09 scheduler stack. I05 destructive ARM64 guard fault now verified.

## Recorded evidence

Both ISAs guarded thread-stack ownership, supervisor RW/NX, unmapped guards, non-alias, rollback and quiescent release. Latest x64 max 103/1/0; isolated qemu64 100/4/0; ARM64 GICv3 41/0/0. Isolated x64 vector 14 guard fault; ARM64 vector 4 FAR equals trigger under I05. Wider gate M08/M09 open.

## Action

Do not reimplement this task or mark it pending. Preserve the scoped acceptance record and run applicable regressions when dependent work changes it. Exact commands, source diffs and artifact hashes are in the canonical task. A historical PASS is not a fresh run.
