# P09 — Common processor inventory and topology

**Status:** Proposed / not assigned  
**Prerequisites:** P01  
**Proposed wave:** 8

**Architecture scope:** `shared`; x64 and ARM64 are required. This is inventory/topology discovery only. It does not start secondary processors, initialize their execution state, enable concurrent scheduling, or implement SMP.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective

Establish one architecture-independent processor inventory and topology contract, complete the ARM64 discovery backend, and verify the existing x64 inventory against the same contract. Reuse the current common CPU information structures where they can represent the required information; extend them only where a documented gap exists.

The inventory must distinguish, when discoverable, processor packages, dies, clusters, cores, hardware threads/logical processors, and NUMA proximity domains. Preserve full-width native processor identity and keep firmware identifiers distinct from stable MyOS logical processor identities.

## Scope boundaries

- ARM64: discover enabled and disabled processor records from validated ACPI MADT/PPTT/SRAT data or the Device Tree CPU nodes and `cpu-map`/NUMA properties. Preserve the complete MPIDR affinity identity, including Aff3; do not truncate it to a 32-bit value or assume Aff0 alone is unique.
- x64: verify the existing inventory using the same common ownership, identity, topology, unknown-value, and failure contracts. Use available CPUID topology leaves and validated ACPI topology/proximity data without assuming every processor exposes every source.
- Initialize only BSP-local state required for safe discovery. Other discovered processors remain inventory records, not started or schedulable CPUs.
- Keep absent topology levels and NUMA information explicitly unknown. Do not fabricate package, die, cluster, core, thread, or proximity values when firmware/hardware does not provide them.
- Malformed, duplicated, inconsistent, truncated, or out-of-range firmware/topology data must fail or be explicitly rejected according to existing status conventions.

## Implementation steps

1. Inspect P01's common CPU information types, x64 identity/topology discovery, ACPI/DT parsers, and existing ARM64 CPU enumeration. Record which topology levels and firmware sources are currently represented.
2. Define any necessary shared fields and unknown-value semantics before adding architecture-specific discovery. Preserve stable logical identities independently of ACPI UIDs and raw hardware IDs.
3. Implement ARM64 ACPI and Device Tree discovery using validated structures; preserve full MPIDR identity and associate processors with discoverable topology and proximity domains.
4. Verify x64 against the same contract, including topology levels only when reported by CPUID/firmware and explicit unknown values otherwise.
5. Add equivalent architecture diagnostics for duplicate identity rejection, full-width identity preservation, logical-ID uniqueness, topology relationships, disabled CPUs, absent data, and malformed inputs.
6. Build x64 and ARM64 Debug/Release and run the equivalent inventory diagnostics. Do not treat compilation or BSP-only enumeration as validation of SMP startup.

## Acceptance criteria

- [ ] Both architectures expose equivalent common CPU inventory semantics and status/failure behavior.
- [ ] ARM64 ACPI and Device Tree discovery preserve full-width MPIDR affinity identity, including Aff3, without aliasing distinct processors.
- [ ] x64 inventory is checked under the same common identity and topology contract.
- [ ] Logical processor identities are unique and stable within the discovered inventory; firmware identities remain separately available.
- [ ] Package, die, cluster, core, hardware-thread/logical-processor, and NUMA relationships are recorded where supported; unavailable levels remain explicitly unknown.
- [ ] BSP-local state is initialized safely; non-BSP records remain offline and are not passed to startup or scheduling paths.
- [ ] Invalid, duplicate, inconsistent, and truncated ACPI/DT/topology records fail safely with no partial-success inventory publication.
- [ ] x64 and ARM64 Debug/Release builds and equivalent runtime diagnostics pass, with exact artifacts and hardware/tooling limitations recorded.
- [ ] No secondary CPU startup, concurrent SMP scheduling, IPI, TLB shootdown, or scheduler expansion is implemented by P09.
- [ ] Update P06 to consume the verified inventory for ARM64 secondary startup; keep P06 responsible for startup, per-CPU runtime state, TLB/IPI mechanisms, and SMP validation.

## Proposed dependency correction

P06 should retain its existing prerequisites and add P09. Its CPU-discovery step should be removed and replaced with consumption of the P09 inventory. This keeps ARM64 inventory/topology independently verifiable before P06 starts processors, while preserving P06's separate startup and SMP responsibilities.

## Evidence and stop rules

Keep x64 and ARM64 implementation, build, runtime, hardware/toolchain limits, and parity gaps separate. Inventory results do not prove processor startup or concurrent scheduling. Do not enable SMP scheduling or claim that P06/P05 passed as part of this task. No commit or push without explicit permission.
