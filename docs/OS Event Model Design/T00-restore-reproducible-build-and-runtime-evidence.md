# T00 — Restore reproducible build and runtime evidence

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** None  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Latest checkpoint reports x64 Debug passing on max and qemu64; current Release x64, ARM64 Debug and Win32 LibKernel rebuild attempts stopped before compilation at Microsoft.Cpp.Default.props. Earlier builds do not validate this SHA.

## Source anchors and likely edit scope
Kernel/Kernel.cpp; Kernel/Kernel.vcxproj; LibKernel/LibKernel.vcxproj; solution and QemuRunner; docs/KERNEL_EXECUTION_ROADMAP.md

## Implementation steps
1. Locate installed Visual Studio C++ workloads using vswhere and run the native MSBuild from a Developer Command Prompt. Discover solution platform names rather than assuming AnyCPU.
2. Record exact build commands and tool versions; rebuild x64 Debug/Release, ARM64 Debug and Win32 LibKernel; capture per-target failures without modifying source to conceal toolchain issues.
3. Use the existing QemuRunner or documented q35/OVMF configuration with fresh, controlled disk copies; run x64 Debug with -smp 1, -cpu max and -cpu qemu64, serial to distinct logs. Capture KTest totals and overall result; do not require exactly 70 once tests grow.
4. Create a repeatable script or documented commands with timeouts and exit status that fails on a failed test or missing overall PASS. Make destructive fault tests separate opt-in runs.
5. Record ARM64 firmware/linker/runtime blockers individually; do not claim ARM64 support from x64 tests.

## Acceptance tests / definition of done
- [ ] Both x64 CPU-model runs finish with no failed KTests and explicit overall PASS.
- [ ] Build matrix distinguishes pass, compile/link failure, environment blocker and not run.
- [ ] Serial logs include command line, commit and CPU model; failed/missing PASS is rejected by runner.

## Out of scope / safety boundary
No scheduler, dispatcher or ABI refactor. Do not make RISC-V a build requirement.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
