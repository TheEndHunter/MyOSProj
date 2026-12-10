# Preserved review-package input

`InputSnapshot/` contains the exact changed and untracked documentation files supplied for reconciliation. The original task-manifest projection is preserved there as input, not as the repository's canonical schema-v2 manifest.

The canonical task graph and task documents are restored at `../task-manifest.json` and `../Tasks/`. Use those paths for implementation. The input snapshot's B06 projection status says `VERIFIED`, but the corresponding task card and canonical manifest say `VERIFICATION_REQUIRED`; source inspection found no backend abstraction, so B06 remains unverified. Its 163-task metadata otherwise preserves the canonical IDs, titles, prerequisites, waves and architecture scopes, while omitting canonical per-architecture evidence/parity-gap metadata and differing in parity tracking summaries.

See [the reconciliation report](../RECONCILIATION_REPORT.md) for audited counts, outcomes, dependency checks and S01 evidence promotion.
