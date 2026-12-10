# Agent contract — current dispatch pack

This is a review/assignment companion to the repository's [AGENT_CONTRACT.md](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/AGENT_CONTRACT.md), [ARCHITECTURE_CONTRACTS.md](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/ARCHITECTURE_CONTRACTS.md) and [schema-v2 manifest](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/task-manifest.json). The checked-out repository is authoritative. Do not replace it with this snapshot.

- Read only the assigned canonical task, manifest entry, agent contract and relevant architecture contract. Confirm HEAD, working-tree state and dependencies; do not overwrite other agents' changes.
- VERIFIED is scoped, not a promise of current global parity. VERIFICATION_REQUIRED means verify source first, implement missing work only, and avoid duplicate code.
- x64 and ARM64 have equivalent API/security/error/lifetime/ownership behavior by default. Use common policy once and native backend mechanisms. Do not emulate x64 TSS/IST on ARM64 or claim hardware impossible from an unavailable tool.
- Shared and hardware-conditional tasks require both applicable ISA checks; paired backends require their listed target and related checkpoint gates. Parity links are not DAG prerequisites. Record specific limitations with affected architecture, reason, existing follow-up and acceptance criteria. Missing security support disables dependent operation.
- Build focused native MSBuild x64/ARM64 Debug/Release as applicable; run x64 max/qemu64, ARM64 existing QemuRunner GICv3/v2 as applicable. Keep mandatory marker/SKIP rules. SMP gate: 1 CPU regressions, 2 and 4 minimum, 8 where practical. Keep destructive tests isolated.
- Distinguish build/runtime evidence, historical vs current-source, and unavailable/unsupported hardware. Record exact commit or working-tree diff and artifact hashes, profiles, commands, results, logs and limitations. Do not promote a task solely from source presence.
- Preserve protected kernel metadata and compact fixed-width ABI; keep 64-bit existing process/thread/grant identifiers; no per-runtime internal references in kernel counts; no managed object generation field. Handle stale protection belongs to handle registry.
- Do not introduce public privileged entry or grant paths before their gates. Preserve IRQ/emergency nonblocking rules, safe rollback/quarantine and W^X. No push without permission.

## Completion report template

Task ID; base and final revision/diff; changed files; prerequisite evidence; implementation summary; x64 build and runtime results; ARM64 build and runtime results; other targets only if scoped; commands and logs; gaps and follow-up IDs; status recommendation. Update canonical manifest, task evidence, index and roadmaps together.
