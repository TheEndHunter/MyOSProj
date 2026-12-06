# X07 — x86 legacy trap and native compatibility groundwork

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** I07, I02, P07

**Wave:** 7 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Current implementation / gap
x86 has legacy shared stubs, no supported VMM/context scheduling in latest roadmap; Win32 build blocked by environment at latest checkpoint.

## Source anchors and likely edit scope
System/Interrupts/InterruptStubsX86.asm; InterruptArchitecture.*; System/Architecture/; System/MemoryManagement/GDT/X86/; VirtualMemoryManager.*

## Implementation steps
1. Replace shared x86 stubs with unique vector/error-normalized entries and 32-bit trap frame layout assertions; preserve calling convention and segment handling. Keep unsupported features explicit.
2. Integrate source-aware controller abstraction for legacy PIC/APIC as actually present. Add spurious and EOI handling, safe fatal diagnostics and controlled breakpoint test.
3. Document requirements for x86 paging, context switching, user entry and INT/SYSENTER; implement each as separate follow-on only after chosen paging mode validated. Do not install DPL3 gate until full trusted entry/return exists.
4. Build Win32 LibKernel via B02; run actual x86 target if boot path available. Keep native 32-bit module rules but no dynamic support until core execution ready.

## Acceptance tests / definition of done
- [ ] Compile and runtime evidence distinguished; unique vectors and error-code shape tested if boot available.
- [ ] Unsupported VMM/syscall/scheduler return explicit failure; no false success placeholders.

## Out of scope / safety boundary
Do not block x64/ARM64 phase on full legacy support.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/T35-x86-legacy-trap-and-native-compatibility-groundwork.md
