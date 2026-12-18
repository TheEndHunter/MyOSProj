# Synthetic GIC register testing design

**Status:** approved design for the registered I14-I19 implementation assignments. No production register backend, GIC emulator, project wiring or kernel source is authorized or changed by this design document alone.

## Existing boundary and smallest useful seam

`InterruptArchitecture.cpp` currently computes distributor/redistributor offsets and dereferences bounded volatile MMIO pointers in the controller policy paths. GICv3 CPU-interface operations use ARM64 system-register helpers such as `Arm64ReadIccIar1El1` and `Arm64WriteIccSgi1rEl1`. The private accessors `GetGicMmio32`/`GetGicMmio8` enforce identity-mapped range checks, but they are not injectable. `InterruptControllerOperations` and `FakeInterruptControllerState` already test dispatcher acknowledgment/mask/completion ordering; that fake is above the GIC register logic and does not cover capability discovery, register-bank selection, register bounds, priority rollback or GIC state transitions.

The minimum seam is an **internal, test-only-injectable register access contract** at the ARM64 GIC backend boundary. Keep GIC source classification, capability policy, register-offset selection, configuration/rollback and acknowledgment-token rules in portable C++ policy code. Supply two access implementations:

1. The existing production ARM64 adapter performs validated MMIO reads/writes, ARM64 CPU-interface system-register operations and the existing barriers. It remains the only production backend and retains all current mapping, memory-ordering and exception-entry rules.
2. A portable synthetic adapter stores typed distributor, redistributor and CPU-interface registers and models their specified read/write effects. It is compiled only in diagnostics/tests and uses no ARM64 instructions or MMIO pointers.

Do not expose this seam through the common x64 production interrupt API. x64 and ARM64 test builds can instantiate the portable policy and synthetic adapter without claiming that x64 supports GIC hardware. Keep actual ARM64 exception entry, architectural system-register access and the production MMIO mapping checks in the ARM64 runtime suite.

The adapter should model register operations, not the entire GIC. It needs only the implemented operations under test: capability fields, implemented limits, source configuration, enable/disable, pending/active state, priority, acknowledge, completion and deactivation where the current backend supports them. Unsupported accesses must return an explicit failure and leave the model unchanged.

## Synthetic acceptance matrix

Expected IDs, architectural fields, bank boundaries and side effects must come from an independent GIC specification table/test vector, not from production helper calculations copied into the test. A test must assert observable register reads/writes and final state, not just compare a helper with itself.

| Area | Required assertions |
|---|---|
| Revision and capabilities | Decode revision and feature fields independently; advertise only supplied capabilities; reject contradictory or unsupported combinations. |
| INTID classes and limits | Check SGI/PPI/SPI and EPPI 1056–1119 / ESPI 4096–5119 boundaries, reserved IDs, implemented-count limits and first/last supported IDs. An unadvertised or out-of-range source produces no register access. |
| Register-bank selection | Assert SPIs/ESPIs use the distributor bank and PPIs/EPPIs use the selected redistributor bank. Include per-frame bounds, stride, frame identity and the final valid register. |
| Register bounds | Test exact region-end accesses, unaligned/invalid widths, offset overflow and short mappings. Failure must not access the adjacent bank or mutate state. |
| Priority and rollback | Configure supported priority bits, preserve reserved/unimplemented bits, verify readback and restore the exact prior value on a failed write/readback. |
| Mask/unmask/query | Enable and disable an individual source without affecting neighbors; query the modeled enable state rather than acknowledgment state. Verify unsupported operations do not change state. |
| Pending and active state | Exercise pending-set/clear and active-set/clear independently. Verify masked, pending, active and re-pended states for edge and level sources. |
| Acknowledgment and completion | Preserve the complete acknowledgment token, including source-CPU information where the controller encoding provides it. Complete only the acknowledged source/token once; reject spurious, stale or mismatched completion without a second EOI. Model deactivation separately where required. |
| Failure cleanup | Inject register access, readback, configuration, source-clear and completion failures. Confirm masks, priorities, trigger fields and handler/source state roll back; no unsafe EOI, duplicate completion, active-state reclamation or success-shaped fallback occurs. |
| Parity | Run the same portable test vectors in x64 and ARM64 test builds. This proves shared policy behavior only; it does not prove either architecture's live controller delivery. |

## Still requires live platform evidence

Synthetic tests cannot prove ARM64 exception-vector entry, real ICC system-register semantics, barriers, real redistributor affinity selection, firmware region correctness, MMIO device-memory attributes, physical interrupt assertion, actual acknowledge/EOI/deactivation behavior or absence of a hardware interrupt storm. These remain QemuRunner or physical-platform checks. EPPI/ESPI runtime acceptance additionally requires a platform that advertises and exposes those ranges. The current QEMU 11.1.0 GICv2/v3/v4 profiles do not; their unsupported result remains deferred under I10 and is not converted into a synthetic PASS.

## Proposed independent implementation tasks

The approved canonical task mapping is:

1. **I14 — Portable access seam:** isolate only the GIC register operations needed by existing policy, preserve the production ARM64 adapter and its fail-closed bounds/barrier behavior, and provide injectable access in diagnostic builds. No behavior change or x64 production GIC API.
2. **I15 — Synthetic register model:** implement the small typed distributor/redistributor/CPU-interface model, capability fixtures and explicit unsupported-access behavior.
3. **I16 — Capability and range conformance:** test revision decoding, INTID classes/limits, extended-bank selection and mapped bounds using independent architectural vectors.
4. **I17 — Configuration and state conformance:** test priority, trigger, enable, pending/active behavior, masked/unmasked transitions and failure rollback.
5. **I18 — Acknowledgment and lifecycle conformance:** test complete-token preservation, source-aware completion, spurious/stale IDs, deactivation and failure cleanup without freeing live state.
6. **I19 — Cross-architecture integration:** wire the portable suite into both x64 and ARM64 test configurations, run the focused synthetic suite on each, then preserve the existing ARM64 GICv2/v3/v4 QemuRunner runtime workflow. Keep synthetic and live results separate in the manifest.

The original proposed IDs I11-I16 conflicted with existing canonical tasks I11-I13 and were therefore mapped to unused I14-I19. I14 uses only the existing I10 standard-physical-delivery capability implementation gate. These are verification follow-ups, not new implementation prerequisites for SER07 or I10; no task status or activation state is promoted by registration.

Tasks 3–5 can be split after the seam and model contracts are reviewed; task 6 depends on them. None authorizes SER07 activation, SMP, user-mode execution or syscall entry.