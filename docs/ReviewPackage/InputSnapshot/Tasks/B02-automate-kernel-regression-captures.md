# B02 — Automate kernel regression captures

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFIED  
**Prerequisites:** B01  
**Unverified prerequisites:** None  
**Wave:** 2  
**Architecture scope:** `paired_backend` — x64  
**Parity tracking links (not dependencies):** B09  
**Canonical task:** [`docs/Tasks/B02-automate-kernel-regression-captures.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/B02-automate-kernel-regression-captures.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

x64 automation only; ARM64 automated equivalent is B09 (verified).

## Recorded evidence

x64 automated max/qemu64 capture verified historically; B09 resolved ARM64 automation gap.

## Action

Do not reimplement this task or mark it pending. Preserve the scoped acceptance record and run applicable regressions when dependent work changes it. Exact commands, source diffs and artifact hashes are in the canonical task. A historical PASS is not a fresh run.
