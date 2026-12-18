# I18 — GIC acknowledgment and lifecycle conformance

**Status:** NOT_STARTED  
**Prerequisites:** I14, I15  
**Wave:** 12

## Objective

Verify acknowledgment-token fidelity, source-aware completion and callback/source lifetime behavior through the existing portable policy.

## Scope

Test complete acknowledgment-token preservation (including source-CPU information where encoded), source association, exactly-once completion, spurious identifiers, stale/mismatched acknowledgments, duplicate-completion rejection, separate deactivation where applicable, source-clear/completion/mask/unregistration failures, active-source reclamation rejection and safe cleanup.

## Source anchors

- `docs/GIC_SYNTHETIC_TESTING_DESIGN.md`: acknowledgment and lifecycle conformance cases.
- `LibKernel/System/Interrupts/InterruptArchitecture.cpp`: native acknowledgment/completion operations.
- `LibKernel/System/Interrupts/InterruptDispatcher.cpp`: source-dispatch lease and source-aware completion lifecycle.
- I14/I15: access seam and model.

## Prerequisites and architecture scope

Depends on I14 and I15. Shared portable behavior must pass in x64 and ARM64 diagnostic builds. Synthetic tests do not establish native exception entry, live delivery or SMP safety.

## Required evidence and acceptance

- Preserve every token bit from modeled acknowledgment through the single required completion operation.
- Reject spurious, stale, mismatched and duplicate completion without unsafe EOI or success-shaped fallback.
- Inject clearing/completion/masking/unregistration failures and retain active state and callback references until safe cleanup.
- Verify no source/callback is reclaimed while active or referenced; record each architecture's synthetic evidence separately.

## Security and activation restrictions

No test grants handler ownership or bypasses I02. Production dispatcher/lifetime rules remain authoritative and activation remains disabled.

## Out of scope

Production router/dispatcher rewrite, resource-owned device registration, live hardware, physical hardware, SMP, GICv5, LPI/ITS and virtual delivery.