# I16 — GIC capability and range conformance

**Status:** NOT_STARTED  
**Prerequisites:** I14, I15  
**Wave:** 12

## Objective

Exercise production GIC capability decoding and register-bank/range selection against independent architectural reference vectors.

## Scope

Cover revision and capability fields, contradictory combinations, SGI/PPI/SPI boundaries, special and reserved INTIDs, implemented limits, EPPI/ESPI boundaries, distributor and redistributor bank selection, redistributor identity/stride, region ends, short mappings, invalid widths, unaligned access and offset overflow. Assert the register-operation trace as well as result/state so unsupported IDs cause no unintended access.

## Source anchors

- `docs/GIC_SYNTHETIC_TESTING_DESIGN.md`: capability, INTID and bounds matrix.
- `LibKernel/System/Interrupts/InterruptArchitecture.cpp`: GIC capability/limit decoding, checked offset helpers and source-to-register-bank selection.
- I14/I15: access seam and model dependencies.

## Prerequisites and architecture scope

Depends on I14 and I15. Shared test vectors and portable production-policy behavior must pass in x64 and ARM64 diagnostic builds. Expected values must be specification-derived and independent of the production helper under test.

## Required evidence and acceptance

- Cover first/last supported IDs, each required boundary and reserved gap, including EPPI 1056–1119 and ESPI 4096–5119 where the model advertises them.
- Verify exact distributor/redistributor bank, frame identity and stride selection.
- Verify region-end/short-map/unaligned/invalid-width/overflow failures with no adjacent-bank access or state mutation.
- Report synthetic PASS separately by architecture. Do not use it as live EPPI/ESPI delivery evidence.

## Security and activation restrictions

Fixtures use only I15's isolated model. They cannot fabricate production capabilities or enable extended sources. Production routing remains disabled.

## Out of scope

Live EPPI/ESPI delivery, physical hardware, a complete emulator, production GIC API changes, GICv5, LPI/ITS, virtual delivery and SMP.