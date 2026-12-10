# B09 — Automate ARM64 kernel regression captures

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFIED  
**Prerequisites:** B02, B03, B04  
**Unverified prerequisites:** None  
**Wave:** 3  
**Architecture scope:** `paired_backend` — ARM64  
**Parity tracking links (not dependencies):** B02  
**Canonical task:** [`docs/Tasks/B09-automate-arm64-kernel-regression-captures.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/B09-automate-arm64-kernel-regression-captures.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

Use existing ARM64 QemuRunner workflow; no replacement boot path.

## Recorded evidence

e3017653: ARM64 QEMU 11.1.0 virt GICv3 cortex-a710 TCG 1 CPU baseline 38/0/0, no-framebuffer 37/0/0. Isolated QemuRunner staging, strict markers/SKIP rules, provenance; no AHCI exposed. x64 max 103/1/0, qemu64 100/4/0.

## Action

Do not reimplement this task or mark it pending. Preserve the scoped acceptance record and run applicable regressions when dependent work changes it. Exact commands, source diffs and artifact hashes are in the canonical task. A historical PASS is not a fresh run.
