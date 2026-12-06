# D14 — Device registry and resource assignment

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D09, D12, F01

**Wave:** 11 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Implement physical/virtual device identity, per-device ownership and scoped resource leases; no PCI hardware rewrite.

## Source anchors and owned changes

`LibKernel/System/IO/PciEcam.*`, `IO/BlockDevice.h`, `System/Memory/PageAllocator.*`; new `Drivers/DeviceManager.*`, `DriverResource.*`.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Define device record with immutable hardware/virtual ID, parent bus, state, assigned driver, resource descriptors, generation or non-reused handle. Match vendor/device/class plus optional subsystem revision through validated match rules; deterministic priority, no implicit trust from match.
2. Register bus-discovered devices through core; attach/detach callbacks outside lock, transactional ownership. Only one exclusive owner per resource; virtual devices allowed. Distinguish module, driver instance and device instance.
3. Represent MMIO, I/O ports, interrupt source, DMA mask and block range using checked ranges. Authorize requests with D09 scope and D10 exclusions; no raw arbitrary physical mapping.
4. On remove mark unavailable first, close operations, drain IRQ/DMA/interface refs then release ownership. If device cannot quiesce, quarantine resources instead of unsafe reuse.
5. Add fake bus/device fixture; integrate real PCI enumeration only in migration task or through small adapter.

## Acceptance criteria

- [ ] Two devices bound independently to same driver; exclusive resource collision rejected.
- [ ] Out-of-range MMIO/DMA/port request denied, core ranges always denied.
- [ ] Failed attach/detach leaves consistent record; hot removal prevents new requests.
- [ ] No resource release while device ownership outstanding.

## Stop condition / exclusions

IOMMU backend F12; do not grant direct R2 hardware/DMA until mediation or isolation exists.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Design Driver Interface/Tasks/T19-device-registry-and-resource-assignment.md
