# Agent execution contract

Implement exactly one assigned task from `Tasks/`. Use the repository checkout, this short contract and the task file. Read only the architecture sections needed for this task; do not load the entire backlog.

1. Run `git rev-parse HEAD` and `git status --short`. Verify task prerequisites by merged code and evidence. Start from pinned baseline or a descendant; preserve local changes. If already implemented, run the acceptance checks and report VERIFIED, not a rewrite.
2. Inspect named source anchors and actual `.vcxproj`/filters; proposed names are not existing APIs. Use freestanding C++/assembly and existing status/ownership/locking conventions. Add architecture-conditioned project inputs as needed. No hosted dependencies in kernel.
3. Follow numbered steps in order. Keep kernel-owned descriptor/page/syscall tables private, identity kernel-derived, grants scoped/default-deny, W^X, user copies validated, IRQ paths bounded and allocation-free as appropriate. Never publish before validation or reclaim while CPU, DMA, callback, mapping or IPC references remain. Unsupported must be explicit, not fake success.
4. Test at least the task's listed acceptance cases and relevant existing KTests. B01/B02 define build/run procedure: native VS MSBuild, x64 Debug/Release and relevant non-x64 compile, QEMU TCG/q35/OVMF max + qemu64 with independent deterministic images, serial logs and overall PASS. Separate destructive fault tests and explicit skips. Do not call compilation runtime validation.
5. Stop when acceptance checks are complete. If a prerequisite is absent or a decision changes public ABI/security, report BLOCKED instead of inventing a second interface. Do not push/merge without permission.

Report: task ID; base/final SHA; files changed; steps completed; exact build/test commands and results (PASS/FAIL/SKIP/BLOCKED); remaining gaps; API or ownership changes; follow-up task IDs. Status: READY only when prerequisites are verified, IMPLEMENTED_UNVALIDATED if tests not run, VERIFIED only when required evidence passes.

Parallel work: distinct worktrees and build outputs; one integration owner for Kernel.cpp, project files, shared ABI, dispatcher, VMM and SecurityManager. Waves are prerequisite ordering, not conflict-free scheduling.
