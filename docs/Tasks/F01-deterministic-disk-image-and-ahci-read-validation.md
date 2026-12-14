# F01 — Deterministic disk image and AHCI read validation

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B02

**Wave:** 3 | **Status:** VERIFIED — x64 and ARM64 runtime evidence (2026-12-14)

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ImageBuilder, QEMU runner, AHCI, BlockDevice, partition parser. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Generate known raw image with sentinel bytes and MBR/GPT
2. attach read-only or disposable copy
3. compare sector zero and boundary sectors against host bytes
4. test DMA address ceiling, partial read, timeout, and logs
5. distinguish vvfat from actual disk image


## Acceptance tests and evidence

- [x] Exact payload comparison passes on both x64 CPU models.
- [x] 0xAA55 discrepancy explained or remains explicitly open.
- [x] no live host disk writes.

- [x] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [x] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Current implementation and validation (2026-12-14)

F01 is VERIFIED for its required x64 and ARM64 runtime scope. The current worktree is based on HEAD `88960d38b7c7071af40221f2ed17c4ad5a49b833` and includes pre-existing KR26–KR33 work; no commit was created. x64 uses AHCI and ARM64 uses the supported read-only VirtIO-PCI block path. Both run the deterministic fixture through a real block-device interface; generic partition/filesystem diagnostics are not used as a substitute.

### x64 implementation and runtime

- `Kernel/Diagnostics/StorageDiagnostics.cpp` recognizes the opt-in 128-sector, 512-byte/sector raw fixture. It reads the fixture through the AHCI block path in 65- and 63-sector requests, compares all 128 sectors against the deterministic MBR/GPT/payload schema, and validates GPT metadata. Debug/x64-only AHCI hooks also exercise the existing DMA allocation helper with a 32-bit address ceiling and verify command failure when the task-file busy condition does not clear. Production command polling retains its existing default limit.
- `Tests/run-kernel-regression.ps1 -IncludeAhciTestImage` creates an isolated per-capture image, checks the primary GPT CRC and fixture marker, and verifies its SHA-256 before and after QEMU. The image was writable only as a disposable QEMU fixture; no live host disk was attached or modified.
- Harness self-test: PASS, including F01 fixture/GPT, missing-required-marker, and unexpected-SKIP checks.
- Harness commands:

  ```powershell
  .\Tests\run-kernel-regression.ps1 -SelfTest
  .\Tests\run-kernel-regression.ps1 -Architecture x64 -IncludeAhciTestImage -CpuModels @('max','qemu64') -ResultsDirectory "$env:LOCALAPPDATA\MyOSProj\KernelRegression\F01-x64-HPET"
  .\Tests\run-kernel-regression.ps1 -Architecture ARM64 -GicVersion 3 -Arm64Profiles @('baseline','no-framebuffer') -BuildCommand 'A:\Programs\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\MSBuild.exe D:\Dev\Projects\MyOSProj\Kernel\Kernel.vcxproj /p:Configuration=Debug /p:Platform=ARM64 /p:SolutionDir=D:\Dev\Projects\MyOSProj\' -ResultsDirectory "$env:LOCALAPPDATA\MyOSProj\KernelRegression\F01-ARM64-VirtIO"
  ```

- Native build matrix command (run for each listed pair):

  ```powershell
  & 'A:\Programs\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\MSBuild.exe' 'D:\Dev\Projects\MyOSProj\Kernel\Kernel.vcxproj' /p:Configuration=Debug /p:Platform=x64 /p:SolutionDir=D:\Dev\Projects\MyOSProj\
  & 'A:\Programs\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\MSBuild.exe' 'D:\Dev\Projects\MyOSProj\Kernel\Kernel.vcxproj' /p:Configuration=Release /p:Platform=x64 /p:SolutionDir=D:\Dev\Projects\MyOSProj\
  & 'A:\Programs\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\MSBuild.exe' 'D:\Dev\Projects\MyOSProj\Kernel\Kernel.vcxproj' /p:Configuration=Debug /p:Platform=ARM64 /p:SolutionDir=D:\Dev\Projects\MyOSProj\
  & 'A:\Programs\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\MSBuild.exe' 'D:\Dev\Projects\MyOSProj\Kernel\Kernel.vcxproj' /p:Configuration=Release /p:Platform=ARM64 /p:SolutionDir=D:\Dev\Projects\MyOSProj\
  ```

- Native Visual Studio MSBuild: x64 Debug and Release, ARM64 Debug and Release all PASS on the final implementation. Release builds emitted `.CRT` linker warnings and an LTCG advisory; there were no build errors. No compiler security settings were changed.
- QEMU TCG, x64 `max`, run `20261214-185122-513-max-b689fbc8`: 135 PASS / 1 expected unsupported SKIP / 0 FAIL; zero unexpected skips; suite, persistent-worker, controlled-stop and required F01 markers present.
- QEMU TCG, x64 `qemu64`, run `20261214-185138-005-qemu64-a28823f2`: 131 PASS / 5 expected unsupported SKIPs / 0 FAIL; zero unexpected skips; suite, persistent-worker, controlled-stop and required F01 markers present.
- Both x64 captures also pass `[KTEST] x64 HPET fallback counter advances with validated frequency`. The invariant-TSC SKIP is expected when that CPU profile does not expose a validated invariant TSC; the separate HPET fallback is now explicitly exercised and passes.
- Both x64 captures emit these F01 markers in this order:

  ```text
  [KTEST] deterministic AHCI raw-image payload and partial reads: PASS
  [KTEST] deterministic AHCI raw-image GPT metadata: PASS
  [KTEST] AHCI DMA allocation enforces the 32-bit address ceiling: PASS
  [KTEST] AHCI command timeout returns failure: PASS
  ```

- Both x64 images had SHA-256 `E23424525FE6358BCCFC66E327553FBF111E9223D41976ED7446C999ED0ED827` before and after QEMU. The QEMU logs report one AHCI function and successful MSI completion for both CPU models.
- The existing startup `sector 0 signature: 0xAA55` check is separate from the F01 fixture selection. `0xAA55` is the little-endian interpretation of MBR bytes `0x55, 0xAA`; the fixture is independently selected by its `MYOSF01!` marker, and its MBR bytes are covered by the full image comparison.

### ARM64 implementation and runtime

- ARM64 uses the read-only VirtIO-PCI block backend on the QemuRunner `virt,gic-version=3` platform, which has no AHCI function and does not support ATA PIO. GICv3 baseline run `arm64-baseline-gicv3-20261214-185104-863-278ac227`: 62 PASS / 0 SKIP / 0 FAIL. No-framebuffer run `arm64-no-framebuffer-gicv3-20261214-185109-435-4557d52a`: 61 PASS / 0 SKIP / 0 FAIL.
- Both captures pass the deterministic VirtIO raw-image payload/partial-read and GPT metadata diagnostics. Suite, persistent-worker, controlled-stop and all required markers are present; there are no unexpected skips or failures. The read-only fixture hash is `E23424525FE6358BCCFC66E327553FBF111E9223D41976ED7446C999ED0ED827` both before and after each run.
- D16 remains a separate related storage-driver integration task and is not marked complete by F01. F11 remains the separate timeout-recovery/quiescence task; the F01 timeout test does not claim controller reset, DMA quarantine or physical-device recovery.

### Provenance and artifacts

- Combined current source-worktree fingerprint (binary tracked diff plus paths/content of untracked source files under the kernel/build source roots): `EE8FD0CD15294D64B3A935D2B690ADA222E6EFAE942C94F72523E19FE0A3A163`. The harness-reported tracked-source diff SHA-256 is `7BB3B6771A563C8B1E7118B2EDAFDC37C97B32AD2A59C0A6EB61AE089C4F796B`. Base revision: `88960d38b7c7071af40221f2ed17c4ad5a49b833`; captures are current-worktree evidence, not a clean-commit claim.
- Final `Kernel.bin` SHA-256: x64 Debug `2B70145E8A2DF6C11600F70B289E4045439CF77514C5C8618A387AFFFA41C901`; x64 Release `A07B619B0BC2FC216DF653E83AFA04825E9A1F0ABA44515261DDBB0F0F047C2A`; ARM64 Debug `D955B1DB51E816D73F265ADE85B8E39C792AF3DDE0AE0EA19288A3980AB7AB9B`; ARM64 Release `9520FA75E7D14041C271EC677CF2D75076261861AC0A490A1B3A97B053CA3BBA`.
- Runtime-linked `LibKernel` Debug library SHA-256: x64 `BC567A1C817CFDF7BE1CC9C23DCD340577AEF335285F7E640B8C396AFEE8C59B`; ARM64 `BFBF7A8F098ECC3B8235C9C23DCD340577AEF335285F7E640B8C396AFEE8C59B`.
- Initial read-only QEMU fixture attempts are preserved under the F01 results directory; QEMU rejected them before boot with `Block node is read-only`. Final captures use fresh disposable writable copies and verified their unchanged hashes.
- F01 changed `LibKernel/System/IO/Drivers/Ahci.cpp`, `LibKernel/System/IO/Drivers/Ahci.h`, `Kernel/Diagnostics/StorageDiagnostics.cpp`, and `Tests/run-kernel-regression.ps1`; this task record, the manifest, task index, and kernel execution roadmap record the evidence. Existing unrelated dirty changes were preserved.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#F01
