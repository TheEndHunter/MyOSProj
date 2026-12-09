# B09 — Automate ARM64 kernel regression captures

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` (historical plan baseline).

**Reviewed source reference:** `ee34755be56a2b364c2748ba5c59b6f18eef4022` (9 December 2026); inspect actual HEAD before work.

**Prerequisites:** B02, B03, B04

**Wave:** 3 | **Status:** VERIFICATION_REQUIRED

**Architecture scope:** `paired_backend`; ARM64 regression backend only, paired with the x64 scope of B02. The overall integration parity checkpoint remains open until B02, B09 and G01 criteria pass. Read the assigned manifest entry and [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Provide repeatable, machine-readable ARM64 Debug runtime evidence equivalent to B02, using the existing Visual Studio Qemu/QemuRunner workflow and serial output. Reuse the existing capture, timeout, parser and result-format infrastructure rather than building a second independent harness. Do not alter kernel execution semantics, implement GICv2, SMP, or unrelated features in this task.

## Implementation steps (in order)

1. Check HEAD, working-tree status, prerequisite status and recorded evidence. Inspect `Tests/run-kernel-regression.ps1`, `QemuManager/Properties/launchSettings.json`, `QemuManager/Settings.json`, QemuRunner source, and ARM64 serial/KTest output. Determine the exact generated QemuRunner executable, matching target image directory and firmware path; do not guess their locations.
2. Add an explicit ARM64 capture mode or adapter to the existing regression infrastructure. Invoke the existing QemuRunner target architecture/configuration/image-directory workflow with the appropriate ARM64 firmware and platform settings; preserve the Visual Studio launch workflow. Do not replace it with an unrelated manually assembled boot path or ImageBuilder workflow.
3. Require current-source ARM64 Debug output, recording the build command, commit/worktree provenance and artifact identity. Use native Visual Studio MSBuild in the initialized Developer environment. Do not accept a stale image as current-source evidence.
4. Run in isolated staging directories with independent writable firmware variable storage where applicable. Capture the resolved machine, CPU model, accelerator, controller version, CPU count, exact runner arguments, resolved QEMU command, serial output and result. Make normal test runs start without a debugger halt. Keep existing settings intact: use isolated copies or restore temporary settings even after failure.
5. Reuse B02 result classification and completion rules; require the actual ARM64 suite completion marker and reject a timeout, missing marker or reported FAIL. Preserve supported-feature SKIPs separately from passes. A missing required diagnostic or unexpected SKIP must not silently count as success. Use actual KTest names from the source, not invented marker text.
6. Capture the supported ARM64 GICv3 baseline and a headless no-framebuffer run, with both boot handoff and VMM checks and all currently applicable CRT, context, scheduler, timer, memory and filesystem diagnostics. Use the firmware-discovered UART through the existing serial path. Physical storage/controller tests remain conditional on exposed hardware, with documented reasons for skips.
7. Provide a GICv2 profile/configuration option for future validation if the runner supports it, but do not require an unavailable GICv2 backend to pass B09. Mark it blocked by I05 until implemented, then use the same harness to capture GICv2 evidence under I05. Similarly, prepare explicit CPU-count arguments only if supported; do not claim secondary CPU/SMP functionality before P06/P05 validation.
8. Run the parser/harness self-tests for ARM64 synthetic PASS, FAIL, timeout, missing completion marker and unsupported-feature SKIP. Run the existing x64 harness self-tests and relevant x64 regression checks to ensure no regression. Retain real expected-fatal fixture support separately; a synthetic self-test is not proof that a real fatal path was exercised.
9. Store logs, commands, artifacts and result records outside tracked build outputs, as in B02. Record exact commands, source/artifact provenance and actual results in this task. Update `TASK_INDEX.md`, `task-manifest.json`, and `ARCHITECTURE_ROADMAP.md` consistently. Keep B02's historical x64 acceptance scope intact.

## Acceptance tests and evidence

- [ ] Existing Visual Studio/QemuRunner ARM64 Debug workflow remains usable; automated capture uses that same runner and target output.
- [ ] ARM64 GICv3 normal and no-framebuffer runs show post-handoff liveness, applicable diagnostics and complete suite PASS on a current-source image.
- [ ] Synthetic FAIL, missing suite marker and timeout are rejected; unsupported SKIPs are classified separately from PASS.
- [ ] Each run records exact architecture, machine, CPU model, controller profile, CPU count, build/artifact provenance, command and serial log.
- [ ] GICv2 and SMP remain explicitly conditional on I05 and P06/P05; no false support or untested claims.
- [ ] Existing x64 regression capture behavior remains correct, including its max/qemu64 profiles; report actual applicable tests and limitations.
- [ ] Update task, manifest architectureStatus and parity gaps, task index and roadmap; no generated binaries or private local logs committed.

## Execution and stop rules

If prerequisites or the environment are unavailable, record the exact blocker and stop rather than fabricate success. Inspect existing implementation before editing; reuse B02, B03 and B04 functionality. Do not perform dependent work or unrelated refactoring. Report changed paths, commands, builds, PASS/FAIL/SKIP/BLOCKED results, remaining gaps, and base/final commit. Do not commit or push without approval.
