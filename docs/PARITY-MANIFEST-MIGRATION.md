# x64 / ARM64 parity manifest migration

This package is a proposed replacement for `docs/task-manifest.json`, based on the uploaded 162-task manifest and the previously reviewed commit `ee34755be56a2b364c2748ba5c59b6f18eef4022`. It does not modify the repository directly. The historical `baseline` remains unchanged. All original task IDs, names, file paths, kinds, provenance and existing prerequisite edges remain intact.

## Apply

1. Copy `docs/task-manifest.json` and `docs/Tasks/B09-automate-arm64-kernel-regression-captures.md` into the repository. Do not discard local changes made after the uploaded manifest.
2. Update `docs/AGENT_CONTRACT.md` and `.github/copilot-instructions.md` to require agents to read the assigned manifest entry, including `parityPolicy`, `architectureScope`, `requiredArchitectures`, `parityScopeNote`, `architectureStatus`, `parityRelatedTasks` and `parityGaps`. The explicit scope supplement overrides conflicting older architecture-only task wording; preserve the remaining task boundaries. Reconcile affected task Markdown headers/scopes and `TASK_INDEX.md` with the updated manifest, and record the policy in the architecture roadmap. Do not treat this package as having already edited those documents.
3. Check any manifest-reading tools for strict schema validation. Existing fields/status vocabulary are preserved; new fields are additive, but consumers must tolerate them and implement the new scoped parity rules. `parityRelatedTasks` is not a prerequisite graph, and may contain reciprocal links. Only `prerequisites` is used for execution DAG eligibility.
4. B05 remains the current first unverified task. B09 is an independently eligible new task. M03 must be verified before closing I05 under its expanded guarded-entry-stack acceptance scope. Reconcile I01's earlier status mismatch; its task file, index and roadmap were already marked Verified at the reviewed commit. This is a documentation reconciliation, not a newly executed test.

## New prerequisite edges

| Task | Added prerequisite | Reason |
|---|---|---|
| I05 | M03 | Reuse guarded-stack ownership before completing ARM64 guarded entry/exception stacks. |
| I07 | I05 | Verify equivalent exception/IRQ dispatch separation across both native entry backends. |
| U07 | U08 | Reuse trusted common syscall context/decoder before ARM64 SVC integration. |
| U05 | U07 | Require both native entry backends before shared service registration. |
| L05 | U07 | Native executable launch must be exercised on both architectures. |
| P05 | P06 | Require ARM64 SMP/TLB backend before dual-architecture SMP validation. |
| G01 | B09 | Integration gate requires automated capture coverage for both primary architectures. |
| Z02 | P05 | Advanced ARM64 multicore planning follows initial SMP parity validation. |

Waves were increased only where necessary to satisfy these new edges: U07 10→11, L05 10→12, L07 11→13, P05 12→13, Z05 12→13, Z02 13→14. B09 is new at wave 3. No prerequisite was removed. The paired/staged SMP tasks P01/P02/P08/P04/P03 retain the initial x64 scope and common contracts; P06 is their ARM64 counterpart before P05, avoiding circular dependencies. U01/U02/U03/U04 and U07 follow the same staged backend model, with U08 shared and U05 gating common services. M03/M09 and I07 now explicitly cover both architectures; ARM64 guarded BSP exception/entry stacks are assigned to I05 rather than duplicating x64 RSP0/IST machinery.

## Evidence and validation limits

The manifest has 163 tasks: 5 VERIFIED, 2 IMPLEMENTED_UNVALIDATED and 156 VERIFICATION_REQUIRED. Only I01's existing overall status changed. B05 and I05 remain unvalidated. New architecture statuses record known historical evidence only where available; NOT_ASSESSED is not a claim of absence. No current-source build or VM run has been performed for this package. `requiredArchitectures` denotes each task's acceptance scope, not the architecture coverage of the overall feature. A paired backend may be verified independently; its shared feature parity is assessed at the named checkpoint gate. Hardware-dependent and architecture-exclusive behavior is explicitly scoped; no artificial emulation is required.

The JSON was parsed and checked for unique IDs, resolved prerequisite and parity references, absence of prerequisite cycles, strict wave ordering, unchanged historical baseline and preservation of all original task identities/provenance and prerequisite edges. The package contains the new B09 task file; the original task documents remain in the repository and must be reconciled as described above.
