# MyOSProj — consolidated architecture and implementation roadmap

**Planning baseline:** 6 December 2026 · GitHub `main` at [`91232f6cdc160c54bfc637d217c10fdc7fe4d409`](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409), “Add x64 timer preemption and timed waits”, committed 13:16:34 UTC. This is the main planning document; the task index is the implementation queue. The underlying repository was not modified.

## 1. Authority and reconciliation rules

- Current source code and actual test evidence are authoritative for implementation status. This roadmap defines intended architecture. The explicit driver, event and runtime contracts supply proposed versioned interfaces; resolve overlapping declarations once with the integration owner before freezing an ABI. Do not let old task numbers or old checkpoint prose create a second implementation.
- The Library architecture roadmap includes Phase 4E.1–4E.5 (CPU inventory, BSP state, guarded VMM ranges, thread/resume, BSP TSS/IST and scheduler stacks). The remote `main` verified for this pack ends at Phase 4D and does not document those changes. Preserve local work if present; tasks P01, M01, M03, M08 and M09 must verify first. Do not mark those features remotely implemented on Library evidence alone. Library-reported 84–90 KTest lines are not the remote baseline.
- No independent build or boot was performed for this document. GitHub commit metadata, latest changed-file diff, remote architecture checkpoint and Library source docs are the evidence. New implementation tasks are not assertions of missing code at every later checkout.
- Existing original phase numbers 1–7 remain historical architecture phases. The new task IDs and dependency waves are planning identifiers, not the old phase numbers. Source crosswalk preserves lineage. Originals remain intact in the Library.

## 2. Architecture invariants

MyOSProj is a freestanding C++/assembly modular monolithic OS, primarily MSVC/Visual Studio. x64 and ARM64 are first-class target architectures; retain reasonable native x86 support and stage RV64 after foundations. Use architecture-neutral service interfaces and explicit architecture-conditioned implementations; unsupported backends return explicit errors. No hosted kernel dependencies, duplicated boot/kernel implementations, or unnecessary second-stage bootloader, initrd or initramfs.

### Boot and storage

Bootloader handles firmware-dependent loading of the kernel and essential named generic boot modules, final memory map and ExitBootServices. Kernel owns memory reclamation, storage discovery, graphics/font handling beyond boot, file interpretation, executable loading and runtime services. Preserve EFI, SYS and LIBS volumes: EFI contains boot files, SYS OS content, LIBS shared libraries. Preserve validated boot protocol, optional module semantics and file/device identity; no fixed drive-number assumptions. Record ownership of every memory range and boot artifact. Common LibCommon structures and bounded readers are shared; LibBoot/LibKernel/LibCPP retain clear dependencies.

Storage stack: controller -> block device -> partition device -> bounded cache -> filesystem driver -> VFS -> authorized file handles. Preserve AHCI/ATA and current FAT/exFAT/Ext read behavior; validate real images before declaring support. FAT12/16/32, exFAT, Ext2, clean Ext3 and selected Ext4 features are distinct feature gates. Unsupported incompatible features, dirty journal or invalid metadata fail closed. Implement writes incrementally, read-only default, explicit durability/flush and failure recovery; never test on real user disks. DMA backing remains pinned until device ownership and quiescence are proven.

### CPU execution, events, time and SMP

Core owns architecture tables, traps, IRQ routing/acknowledgment and entry/return context. Maintain separate portable exception classes, hardware IRQ source identity, lifecycle notifications and syscall service IDs. Reserve critical exceptions, NMI, spurious, timer/IPI and syscall entry for core. Do not mix arbitrary raw frame edits with delegated handler results. Bounded deferred work is the normal driver path; hard IRQ cannot block/allocate or load modules. Fatal core faults have allocation-free diagnostics, recoverable user faults isolated and delivered only through approved sanitized paths. No arbitrary fault retry or instruction-pointer increment.

Keep voluntary context switch distinct from async trap frame; preserve complete relevant GPR, flags, stack and approved extended state. Guard kernel stacks with supervisor RW/NX mappings and explicit references. Monotonic clock is independent from timer interrupts and wall clock; expiry never uses caller-provided or adjustable time. Single-CPU scheduling and preemption are not SMP. Establish per-CPU control blocks, per-CPU entry stacks/descriptors, AP bootstrap, IPIs, remote TLB acknowledgments and memory lifetime before enabling concurrent scheduling. Add affinity and per-CPU time accounting only after safety gates. ARM64 runtime validation, exception vectors/GIC/timer and EL0/SVC separately gated; x86/RV64 separate workstreams.

### Logical domains, trust and native ABI

| Domain | Intended access | Default hardware mapping |
|---|---|---|
| R0 core | Exclusive control of GDT/LDT/TSS, IDT, page tables/root registers, syscall entry/table and mandatory policy | CPL0 / EL1 / S-mode |
| R0 driver | Broad approved capabilities; core tables and control operations only via core APIs | Same supervisor mode, trusted code |
| R1 driver | Extended but narrower scoped device/memory/IRQ/service capabilities | Same supervisor mode, trusted code |
| R2 subsystem / restricted driver | Isolated process, selected mediated events, operations and native-CPU syscall services | CPL3 / EL0 / U-mode |
| R3 application | Ordinary application/library services, explicit authorized handles | CPL3 / EL0 / U-mode |

These are logical, not physical ring numbers. Same-CPL R0/R1 native code is part of the trusted computing base: software contracts do not physically sandbox hostile supervisor code. Stronger isolation requires a verified architecture-specific monitor/compartment and DMA isolation (O09). R0/R1 drivers must match native ISA/word size; R2 initially matches native CPU and width. 32-bit R2 hosting on x64 is gated on a real compatibility entry backend, fixed-width IPC and validation; it cannot register foreign caller CPU ABI independently. Compatibility personality is separate from CPU width and native calling convention. No arbitrary public raw register or page-table writes.

Proposed PE Subsystems: `0x4D01` kernel-mode, `0x4D02` restricted driver/subsystem, `0x4D03` application/library. Proposed ELF EI_OSABI: `0xE1`, `0xE2`, `0xE3` respectively. Reserve 0x4D00/E0. Treat values as project conventions pending tooling/format validation (L08); headers never grant privilege. Preserve standard foreign identifiers. x64 native function convention Microsoft x64, x86 Cdecl, ARM64 AAPCS64/compiler platform convention and RV64 psABI when supported. Distinguish binary format, ISA, width, function ABI, personality, category and assigned ring. Unified bounded binary readers and validated common image plan for PE32/PE32+/ELF32/ELF64; verify relocation, import, entry, alignment, W^X, ownership and rollback before execution. User imports cannot resolve kernel addresses.

### Security model and driver lifecycle

Default deny. Requested capabilities are not grants; ring ceiling, verified identity, trust policy, scoped grant, live authorization and resource ownership all apply. Core controls rights and access masks, expiry, revocation, delegation and attenuation. Administrator status, signature and executable headers are not automatic grants. Native/foreign subsystem operations preserve original caller identity; reauthorize redirected calls. Trusted broker proposes decisions, core alone grants. Persistent policy requires validated durable storage; live expiry monotonic. Audit bounded decisions without exposing secrets.

One common versioned driver ABI and manifest; native callbacks vs pointer-free R2 wire records. Load/initialize/start, query, configure, suspend/resume, stop/unload and transactional update. Kernel registry owns package/module/instance identity, resources, dependencies, interface registration and references; capabilities identify approved features and functions. Trust policies distinguish publisher and permitted usage, with real signature validation before execution. Boot-critical static modules remain available; validated optional modules can activate on demand only in safe worker context. Revoke new admissions, drain callbacks/IRQ/DMA/IPC, then unmap; failure retains quarantine. Device reset/restart and update rollback never allow two owners of an exclusive device simultaneously. Kernel owns registration and dispatch tables. R2 receives sanitized deferred messages, no raw trap frames or native kernel pointers.

### Process, objects, shared memory and managed runtimes

One process/thread/handle/IPC model for all environments. Process ID is identity, not authority. Opaque scoped handles resolve to kernel-owned records, typed rights and reference lifetime; no object-generation requirement in the memory allocation itself. Shared objects are designated-size memory blocks, optional registered type/schema and out-of-band metadata. Unique process participant record, explicit strong/weak/borrow/move and lifetime rules, owner-exit recovery, bounded custody and secure reclaim only after mappings and pins drain. Keep ownership cycle detection separate from synchronous call deadlock detection.

Typed interoperability permits validated scalar/flat records, copy, marshal, blit, share, borrow, move, proxy and construct. Kernel can fill known system records (thread/task/process/buffer) or pass ownership; runtime creates actual CLR `System.Object` / Java wrappers and applies GC barriers. No kernel traversal of arbitrary managed object layouts or embedded mandatory generation field. Cross-runtime strong ownership is bounded and conservative; no implicit GC ownership based on pointers. R2 runtimes publish authenticated runtime instance and heap metadata; telemetry advisory, actual released physical pages verified by VMM. GC coordination uses bounded pressure messages, deadlines and explicit response; runtime retains collector responsibility. CLR/JVM ports, language bindings, managed drivers and compatibility providers are staged after native execution, IPC, type and memory foundations.

### Virtualization and host tooling

Preserve QEMU TCG/q35/OVMF reproducibility and serial KTest capture. New B06–B08 tasks propose backend-neutral runner config, optional VirtualBox x64 adapter, deterministic disk artifacts and per-run copies. Hypervisor-specific features are not silently treated as equivalent. Real hardware testing remains distinct; compile-only and mock provider tests are not runtime claims.

## 3. Pinned implementation baseline

See [BASELINE.md](BASELINE.md) for source anchors and detailed verified-vs-reported checkpoint. Current GitHub additions: single-CPU x64 timer preemption, safe-boundary deferral, register/flags/stack and x87/SSE/AVX preservation, monotonic timed waits and sleep, syscall dispatcher fail-closed (`EntryDisabled`, no DPL3 INT 0x80, vector 0x80 reserved). Existing cooperative path, kernel thread manager, physical allocator/VMM, process registry, capability scaffolding, VFS/read-only filesystems and DMA foundations are retained. No enabled user execution, real syscall registration, actual SMP, production dynamic driver lifecycle or managed runtime integration. ARM64 runtime not established. Latest recorded 70 KTest lines per x64 model, not independently reproduced.

## 4. Implementation sequence and gates

Use the exact prerequisite graph in [TASK_INDEX.md](TASK_INDEX.md) and [task-manifest.json](task-manifest.json). Start B01, then B02 and independent interface/build tasks. Do not assign a whole wave to a small agent.

| Track | Owner/task series | Exit gate |
|---|---|---|
| Build/boot/VM | B01–B08 | Clean native VS build, repeatable serial captures, deterministic images, explicit support matrix |
| Memory/stacks | M01–M09 | Guarded mappings and all x64 kernel stack owners, safe user copies, mapping lifetime and W^X |
| Events/exceptions | I01–I08 | Classified traps, reserved resources, source-aware EOI, IRQ ownership and deferred work |
| Scheduler/time | S01–S09 | Verified idle/wakeup, timed waits, exit cleanup, workers, bounded deadlines; wall clock separate |
| Native execution | U01–U11 | Isolated x64 user program, trusted syscall entry/return, typed and authorized services; ARM64 gate separate |
| SMP/architecture | P01–P08, X07/X08 | BSP/AP bring-up, IPIs and shootdown before concurrent scheduling; non-x64 explicit |
| Storage | F01–F14 | Real image fixtures, read conformance, VFS lifetime, DMA quiescence, first gated write |
| Executable/SDK | L01–L08 | Common PE/ELF plan, mapping/relocation, native startup/import/TLS/ABI tooling |
| Security/handles | O01–O09 | Scoped handles, capability enforcement/delegation, trust broker and policy, isolation threat model |
| Drivers/modules | D01–D19 | Frozen ABI, manifest trust, registry/lifecycle, broker, R2 launch, dispatch ownership, device binding and update |
| Shared memory/IPC | H01–H08, C01–C04 | Unique participants, revocation/recovery, move, authenticated IPC, bounded cycle/deadlock handling |
| Types/runtime | T01–T08, R01–R14 | Registered types, marshal/proxy/factory, GC coordination, runtime host pilots; real ports separately planned |
| Compatibility/providers | X01–X08, V-prefixed | Independent ABI/personality/provider feature gates; mocks clearly labelled |
| Integration | G01 | Verified x64/ARM64 required matrix and actual architecture, security, lifetime, service evidence |
| Later epics | Z01–Z06 | Planning-only decomposition into one-patch tasks, not a promise of completed feature |

Phase 4 execution and Phase 5 storage progress remain independent. Do not mark the entire OS complete after one milestone. Optional providers and full compatibility are outside the initial core gate. Full desktop stacks, arbitrary driver isolation, demand paging, native x86/RV64 runtime/SMP and complete CLR/JVM ports require further decomposed tasks once prerequisites and specific backends are chosen.

## 5. Assignment and ownership

For each agent give only `AGENT_CONTRACT.md`, one file under `Tasks/`, and its needed interface contract section/actual headers. Verify the prerequisite state in the checkout. Use separate worktrees; coordinate shared headers, project files, kernel startup and ownership/lock changes. Report exact commit, commands, logs and PASS/FAIL/SKIP/BLOCKED; only mark VERIFIED after evidence. The index/manifest is the authoritative task tracker, not the old prompt files.

## 6. Documents

- [Baseline](BASELINE.md): current checkpoint, evidence and gaps.
- [Architecture contracts](ARCHITECTURE_CONTRACTS.md): detailed shared object, IPC, runtime, driver and event interfaces; proposals awaiting ABI freeze.
- [Task index](TASK_INDEX.md): every separate task, prerequisite and wave.
- [Agent contract](AGENT_CONTRACT.md): short execution and reporting requirements.
- [Source crosswalk](SOURCE_CROSSWALK.md): original document inventory and ID mapping.
- [Manifest](task-manifest.json): machine-readable task graph.

## B01 — reproducible build matrix checkpoint (2026-12-06)

- Task base/final Git HEAD: `ef998c69602f9b8ae7e41d980ecfa96d03fc9ebb` (unchanged; implementation edits are uncommitted). The pinned baseline `91232f6cdc160c54bfc637d217c10fdc7fe4d409` is an ancestor of the checkout. B01 has no task prerequisites.
- The current `MyOSProj.slnx` declares x64 and ARM64 only. Kernel, LibCPP, LibKernel, LibBoot, UEFI and Bootloader expose Debug/Release for x64 and ARM64; no current Win32/x86 native target exists. A direct Kernel Win32 rebuild is blocked by missing Win32 configurations in LibCPP and LibKernel (`MSB8013`); existing IA32 output artifacts do not establish a buildable target. Native outputs/intermediates separate by `$(Platform)` and `$(Configuration)` under `bin\` and `binInt\`.
- ImageBuilder and QemuRunner now emit to `Tools\$(Platform)\$(Configuration)\ImageBuilder\` and `Tools\$(Platform)\$(Configuration)\QemuRunner\`. `dotnet msbuild -getProperty:OutDir` evaluation verified distinct output paths for x86, x64 and ARM64, Debug and Release, on both managed projects; this was project evaluation, not a VC++ build.
- The native toolchain is present at `A:\Programs\Microsoft Visual Studio\18\Insiders`: MSBuild 18.13.1.56102, MSVC 19.53.36930, toolset `v145`. `vswhere` still reports no registered installation, so commands use the discovered executable path directly. Clean x64 Debug and Release solution rebuilds succeeded. ARM64 kernel-only builds succeeded, but the full ARM64 solution is blocked at EFI linking: MSVC rejects both `/DYNAMICBASE` (`LNK1295`) and `/DYNAMICBASE:NO` (`LNK1246`) for ARM64 `EFI_APPLICATION`. Do not substitute `dotnet msbuild` for VC++ targets.
- Existing output inventory (not a fresh build): x64 Debug/Release contain EFI, SYS kernel and LIBS artifacts; prior Win32 Debug/Release outputs contain IA32 EFI and libraries but no SYS kernel image; ARM64 Debug/Release contain Kernel.bin and library artifacts, without a successfully linked EFI image. These files do not establish current build success.
- The latest fresh x64 Debug QEMU acceptance used independent copies of EFI/LIBS/SYS plus separate writable OVMF variable stores on QEMU 11.1.0, TCG/q35, 4096 MiB. `-cpu max`: 90 KTEST records, 86 PASS, 1 expected invariant-TSC SKIP (HPET fallback), 0 FAIL, suite PASS. Four independent `-cpu qemu64` runs each completed 90 records, 83 PASS, 4 expected XSAVE/AVX/TSC SKIPs, 0 FAIL, suite PASS; the latest run used the post-map kernel rebuild. Final serial captures are in the session evidence directory as `B01-postmaps-max.serial.log` and `B01-postmaps-qemu64.serial.log`.
- Earlier qemu64 runs intermittently stopped after 76 records (70 PASS, 3 skips, 0 FAIL, 3 diagnostics). QMP inspection of a stalled run showed the vCPU in `CpuHaltForever`'s HLT loop with interrupts disabled and local-APIC timer vector 48 pending. This prior stall was not reproduced in four fresh runs; no kernel-semantic change was made.
- The 90-record serial output is 20 records above the historical 70-record note in section 3. It includes the later guarded-stack, CPU inventory/per-CPU, asynchronous state-preservation and timed-scheduling diagnostics/tests; architecture-dependent skips are reported above.
- Managed build matrix: `dotnet build` with `--no-restore --nologo -v:minimal` passed for ImageBuilder and QemuRunner across x86, x64 and ARM64 Debug/Release. ImageBuilder had zero warnings. QemuRunner had three existing nullable warnings in x86 Debug/Release, x64 Release and ARM64 Debug/Release (LLDB.cs:52, TypeDiscriminatorRegistry.cs:38, PolymorphicConverterFactory.cs:23); x64 Debug had zero warnings. These builds do not validate native C++ projects.
- Full solution `Rebuild` results (logs in `%TEMP%\MyOSProj-B01-*.log`): x64 Debug succeeded with 68 warnings; x64 Release succeeded with 28 warnings after the PCSF1 private cleanup method was renamed to avoid the Release macro collision. ARM64 Debug/Release kernel builds linked, but full solution builds are blocked at the Bootloader link by the incompatible ARM64 EFI dynamic-base options above. `Platform=x86` is not declared in the current solution; direct `Platform=Win32` Kernel builds are blocked because dependent LibCPP and LibKernel do not define Win32 configurations (`MSB8013`). Source-level changes address the previously observed duplicate x86 runtime helper symbols and Release `__aulldvrm` reference, but remain unvalidated because no x86/Win32 native target can build.
- Kernel linker maps were captured at `bin\<Platform>\<Configuration>\SYS\Kernel.map` for successful links (x64 Debug 428,527 bytes; x64 Release 146,101 bytes; ARM64 Debug 200,691 bytes; ARM64 Release 100,066 bytes). Map-generation settings were supplied by a session-scoped MSBuild import.
- Clean x64 Debug command:

  ```powershell
  $msbuild = 'A:\Programs\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\MSBuild.exe'
  $log = Join-Path $env:TEMP 'MyOSProj-B01-x64-Debug.log'
  & $msbuild '.\MyOSProj.slnx' -t:Rebuild '-p:Configuration=Debug' '-p:Platform=x64' '-v:quiet' "-flp:LogFile=$log;Verbosity=normal"
  ```

  B01 remains IMPLEMENTED_UNVALIDATED: the managed matrix, x64 Debug/Release builds and both fresh x64 QEMU CPU-model runs pass, with warnings and available kernel maps recorded. The current checkout has no Win32/x86 target, and full ARM64 builds remain blocked by MSVC's ARM64 EFI linker-option incompatibility. No generated binaries are committed.

## B02 - automated kernel regression captures (2026-12-06)

- Task base/pinned baseline: `91232f6cdc160c54bfc637d217c10fdc7fe4d409`. The working-tree base/final HEAD is `ef998c69602f9b8ae7e41d980ecfa96d03fc9ebb` (unchanged; changes are uncommitted). B01's implementation and x64 Debug runtime evidence are present; its full native matrix remains IMPLEMENTED_UNVALIDATED as recorded above.
- Added `Tests/run-kernel-regression.ps1`: headless QEMU TCG/q35/OVMF baseline runs for `max` and `qemu64`, per-run EFI/LIBS/SYS directory copies and writable OVMF variable state, bounded timeout, KTest PASS/FAIL/SKIP parsing, mandatory suite marker, retained serial/command/stdout/stderr/result artifacts, and an independent expected-fatal pattern mode. Overall suite completion is not counted as an individual test PASS.
- Harness self-test command: `& '.\Tests\run-kernel-regression.ps1' -SelfTest` - PASS. It confirmed synthetic FAIL, absent suite marker and timeout rejection; AVX/YMM and TSC SKIPs are categorized separately from PASS; expected-fatal mode uses its own success condition.
- Baseline command: `& '.\Tests\run-kernel-regression.ps1' -ImageDirectory '.\bin\x64\Debug' -OvmfDirectory '.\Tools\x64\QemuRunner\OVMF_BIN\Latest\x64\debug' -TimeoutSeconds 90` - PASS for both CPU models. `max`: 85 PASS, 1 unsupported-feature SKIP, 0 FAIL. `qemu64`: 82 PASS, 4 unsupported-feature SKIPs, 0 FAIL. Both emitted the overall suite PASS marker. Artifact verification confirmed separate per-run volume and OVMF-state copies plus serial logs, command lines and JSON results.
- Captures are outside the repository at `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261206-191011-614-max-6d033507` and `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261206-191027-174-qemu64-1ba4087e`.
- Visual Studio solution build integration (`run_build`, selected configuration not reported) returned `Build successful`. No x86/ARM64 QEMU run was performed; B01's missing x86 target and ARM64 EFI linker-option blocker remain. Expected-fatal behavior was tested synthetically; no real fatal fixture was available or run. No kernel behavior or public ABI changed.
- B02 acceptance is VERIFIED for the tested x64 Debug image. B01 remains IMPLEMENTED_UNVALIDATED due to the broader build-matrix limitations above; no claim is made for unavailable configurations.
