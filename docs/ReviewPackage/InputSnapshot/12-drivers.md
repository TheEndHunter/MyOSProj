# Driver/module management

19 tasks; 0 verified. Canonical task specifications linked within each card.

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [D01 — Driver ABI and privilege domain specification](tasks/D01-driver-abi-and-privilege-domain-specification.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | L08 |
| [D07 — Parse and validate driver manifests](tasks/D07-parse-and-validate-driver-manifests.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | D01 |
| [D08 — Logical rings and principal identity](tasks/D08-logical-rings-and-principal-identity.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | D01, O01 |
| [D10 — Reserve kernel core resources](tasks/D10-reserve-kernel-core-resources.md) | VERIFICATION_REQUIRED | 6 | x64, ARM64 | D08, I07 |
| [D09 — Unify capability and ring policy](tasks/D09-unify-capability-and-ring-policy.md) | VERIFICATION_REQUIRED | 9 | x64, ARM64 | D08, O05 |
| [D11 — Signed image trust policy](tasks/D11-signed-image-trust-policy.md) | VERIFICATION_REQUIRED | 10 | x64, ARM64 | D07, D09, L02, L03 |
| [D12 — Driver registry and execution references](tasks/D12-driver-registry-and-execution-references.md) | VERIFICATION_REQUIRED | 10 | x64, ARM64 | D07, D09, D10, O02 |
| [D13 — Dependency graph and interface broker](tasks/D13-dependency-graph-and-interface-broker.md) | VERIFICATION_REQUIRED | 11 | x64, ARM64 | D12 |
| [D14 — Device registry and resource assignment](tasks/D14-device-registry-and-resource-assignment.md) | VERIFICATION_REQUIRED | 11 | x64, ARM64 | D09, D12, F01 |
| [D02 — Static module registry and service table](tasks/D02-static-module-registry-and-service-table.md) | VERIFICATION_REQUIRED | 12 | x64, ARM64 | D01, O02, D12, D13 |
| [D03 — Trusted dynamic module loading](tasks/D03-trusted-dynamic-module-loading.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | D02, L04, F09, D11, D13 |
| [D16 — Migrate built-in storage and device drivers](tasks/D16-migrate-built-in-storage-and-device-drivers.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | D02, D14, F09 |
| [D04 — Driver lifecycle quiescence and update](tasks/D04-driver-lifecycle-quiescence-and-update.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | D02, S04, D03 |
| [D06 — Loadable exception, interrupt and syscall policy modules](tasks/D06-loadable-exception-interrupt-and-syscall-policy-modules.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | D02, I04, U05, D10, D12 |
| [D17 — Driver packaging and boot module discovery](tasks/D17-driver-packaging-and-boot-module-discovery.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | D03 |
| [D05 — R2 isolated driver and subsystem hosting](tasks/D05-r2-isolated-driver-and-subsystem-hosting.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | D03, D04, U06, C02, L05, D13 |
| [D15 — Authorised syscall filters and redirection](tasks/D15-authorised-syscall-filters-and-redirection.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | U05, D09, D06, C03 |
| [D18 — On-demand service activation](tasks/D18-on-demand-service-activation.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | D03, D04, D06, U05 |
| [D19 — Subsystem service families and provider contracts](tasks/D19-subsystem-service-families-and-provider-contracts.md) | VERIFICATION_REQUIRED | 16 | x64, ARM64 | D06, D05, D18, U09 |
