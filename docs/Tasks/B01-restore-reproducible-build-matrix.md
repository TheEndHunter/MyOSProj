# B01 — Restore reproducible build matrix

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** None (baseline check still required)

**Wave:** 1 | **Status:** VERIFIED

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Solution, MSBuild properties, QemuManager/QemuRunner, ImageBuilder, LibCPP. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Discover installed VS via vswhere and use native MSBuild, not dotnet msbuild for VC++ targets. Run native MSBuild from inside Visual Studio or a Visual Studio Developer Command Prompt/Developer PowerShell so the Visual C++ build environment is initialized; do not treat a bare invocation from an ordinary shell as valid build evidence.
2. Record the exact Visual Studio/toolset version, shell context, configurations, build commands and artifacts for x64 Debug/Release, Win32 and ARM64
3. Isolate output per architecture/configuration
4. capture warnings and linker maps without changing kernel semantics

## Acceptance tests and evidence

- [x] Clean x64 Debug build and both QEMU CPU models retain 70-line baseline or explain new count.
- [x] Each other configuration records actual result, including missing targets as blocked.
- [x] No generated binaries committed.

- [x] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [x] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules

- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)

- Managed Runtime Interfaces/ALL-TASKS.md#B01
- Design Driver Interface/Tasks/T01-reproduce-build-and-test-baseline.md
