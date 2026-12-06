# U11 — Native security, device and module administration services

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** U05, D09, D04, D14, O05

**Wave:** 15 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Current implementation / gap
Existing authorization covers process creation and user-page mapping; broad resource/service checks outstanding.

## Source anchors and likely edit scope
SecurityManager.*; ModuleRegistry.*; InterruptResources.*; DeviceResources.*; SyscallDispatcher.*

## Implementation steps
1. Expose CapabilityRequest/Query and privileged Grant/Revoke only through separately authorized policy identity; validate resource/mask and expiry from KernelClock. Add delegation only as subset of current grant and expiry; audit denied attempts.
2. Add module query/load/unload/configure/suspend/resume/update and driver/device query/control through D04 and F12; user input selects trusted registry identity, not arbitrary executable pointer/path. Restrict query metadata by caller rights.
3. Expose InterruptSubscribe/Wait/Complete only for assigned IRQ endpoint; raw register/configure remain native core APIs or privileged mediated operations. Add device MMIO/DMA operations only for scoped owner and isolated hardware policy.
4. Apply caller checks at each side effect and resource release; handle revocation while operation pending. Avoid holding security spinlock across blocking driver work; use a scoped authorization lease with defined revocation behavior or final locked recheck.
5. Implement structured audit records bounded and sanitized.

## Acceptance tests / definition of done
- [ ] Ordinary R2/app cannot self-grant or load privileged code; wrong device and revoked capability denied.
- [ ] Authorized scoped provider can complete only its IRQ and device operations; malformed request rejected.
- [ ] Expired grant during async wait prevents new side effects; no security lock held across IPC.

## Out of scope / safety boundary
Do not expose raw page table, GDT, vector, syscall table or arbitrary port/MMIO access.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/T32-native-security-device-and-module-administration-services.md
