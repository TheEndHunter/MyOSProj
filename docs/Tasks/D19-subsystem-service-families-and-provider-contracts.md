# D19 — Subsystem service families and provider contracts

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D06, D05, D18, U09

**Wave:** 16 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Current implementation / gap
Previous design enumerates network, graphics, audio, input, power, crypto, config, virtualization and other services; no complete providers audited for these families.

## Source anchors and likely edit scope
LibCommon/KernelABI/; System/Modules/ServiceRegistry.*; proposed R2 subsystem projects

## Implementation steps
1. Reserve catalogue IDs per 02-CATALOGUE.md; implement service discovery and provider version/capability query, with explicit NotSupported for missing provider. Do not create hundreds of fake syscall bodies.
2. For each family define independent wire contract and test provider: networking sockets; graphics/display/window; audio streams; input events; power/firmware; debug/diagnostics; configuration; crypto; resource quotas; virtualization. Use IPC for high-level operations and kernel-mediated hardware resources.
3. Split implementation into one agent ticket per family (D19-NET, -GFX, -AUD, -INP, -PWR, -DBG, -CFG, -CRYPTO, -RES, -VM). Each owns only its namespace/provider, includes bounded structures, authorization, lifecycle, timeout and negative tests. Do not claim hardware feature without driver/backend.
4. Use existing console/render context and storage providers only where their contracts allow; never publish kernel pointers or unrestricted firmware interfaces. Crypto uses vetted implementation; virtualization requires hardware isolation and core ownership of control state.
5. Keep provider test doubles separate from production registration. Publish availability based on actual runtime readiness.

## Acceptance tests / definition of done
- [ ] Discovery distinguishes absent, unavailable and ready provider; category collision denied.
- [ ] Each completed family has independent tests for invalid size, authorization, provider crash, cancellation and resource cleanup.
- [ ] Missing families return NotSupported, not success; core regression unchanged.

## Out of scope / safety boundary
This is a service-contract umbrella; full network stack/GPU/audio/hypervisor implementations are separate long-term projects.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/T37-subsystem-service-families-and-provider-contracts.md
