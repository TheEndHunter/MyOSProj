# D11 — Signed image trust policy

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D07, D09, L02, L03

**Wave:** 10 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Validate immutable executable bytes and signed manifest, determine publisher identity and certificate usages, fail closed for production loads.

## Source anchors and owned changes

`LibCommon/DriverABI/`, `LibKernel/System/Processes/SecurityManager.*`; own `LibKernel/System/Drivers/DriverTrust.*` and trust format specification.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Define signed package envelope: detached signature over exact immutable image bytes (includes manifest), signed algorithm identifiers and publisher key binding. Define trusted root provisioning and key IDs, usage constraints, revocation and rollback version policy. Do not assume secure wall clock exists.
2. Choose reviewed freestanding cryptographic implementation or verified boot-provided trust mechanism; document license, algorithms, test vectors and verification limits. SHA-256 hash alone is not a signature. If dependency or trusted time unavailable, deny policy requiring it; do not hand-roll incomplete X.509 validation.
3. Implement bounded parser/verification for supported envelope; reject unsupported algorithm, malformed chain, mismatched publisher, expired/revoked keys where relevant and wrong certificate usage. Trust derives from core policy, not manifest enum.
4. Keep exact verified immutable byte snapshot or sealed reader through mapping; expose only verified identity and trust result to driver manager. No verify-file-then-reopen gap.
5. Provide explicitly opt-in development policy separately, never usable for production R0/R1. Boot built-ins receive core provenance, not fake signature success.

## Acceptance criteria

- [ ] Known positive signed fixture verifies; one-bit mutation of code or manifest fails.
- [ ] Unknown root, wrong usage, revoked identity, rollback, invalid signature and untrusted time tested.
- [ ] TOCTOU fixture cannot change verified bytes before mapping.
- [ ] No success-returning verifier stub; production loading blocked if crypto backend unavailable.

## Stop condition / exclusions

Crypto implementation selection is a real decision gate; coordinator may split reviewed crypto integration into separate ticket. No dynamic execution until verifier passes.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Design Driver Interface/Tasks/T07-signed-image-trust-policy.md
