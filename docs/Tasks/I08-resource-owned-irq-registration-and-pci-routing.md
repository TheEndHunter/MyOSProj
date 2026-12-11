# I08 — Resource-owned IRQ registration and PCI routing

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** I02, D10, D14, SER07

**Wave:** 12 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Current implementation / gap
Existing registry stores one raw function/context per vector, counts active callbacks and waits in unregister; AHCI uses IRQ path. No public resource owner handle.

## Source anchors and likely edit scope
LibKernel/System/Interrupts/InterruptDispatcher.*; InterruptArchitecture.*; System/IO/Drivers/Ahci.*; PciEcam.*; proposed InterruptResources.*

## Implementation steps
1. Add opaque IRQ resource handle bound to kernel-assigned device and source descriptor; register only while masked, verify owner and required access. Reject duplicates, reserved sources and unowned vectors.
2. Migrate AHCI to allocate/register/mask/unregister through resource APIs, preserving existing MSI behavior and DMA ownership. Audit all RegisterHandler callers (including tests and PS2) and migrate or explicitly mark core-only.
3. Reuse SER07's validated core external-source routing and xAPIC destination checks. Bind PCI resources to those routes, implement MSI allocation and MSI-X only when PCI table bounds and mappings are validated. Split MSI-X to F12 if necessary; unsupported features return explicit status.
4. On unregister stop new dispatch, mask device/controller, wait at passive context without lock, drain active references and release vector only after quiescence. Self-unregister returns Busy/WouldDeadlock or queues a deferred request; never spin forever.
5. For shared level IRQs use bounded subscriber list and handled/not-handled result; leave unimplemented if current backend cannot support sharing safely.

## Acceptance tests / definition of done
- [ ] Ownership/duplicate/invalid vector rejection; callback cannot unregister itself synchronously.
- [ ] Repeated bind/unbind, forced active callback, rollback and exhaustion tests.
- [ ] AHCI interrupt and read diagnostics pass on both CPU models; no IRQ after resource release.

## Out of scope / safety boundary
No R2 raw vector access; no MSI-X success claims without tests.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/T07-resource-owned-irq-registration-and-pci-routing.md
