# Current checkpoint gates

All five remain OPEN in the canonical manifest at this review. The table shows only unresolved member tasks, not additional transitive dependencies.

| Gate | Verified | Outstanding |
|---|---|---|
| interrupts | I01, I05 | I06, I07, I02 |
| guarded_stacks | M03, I05 | M08, M09 |
| smp | — | P01, P02, P08, P04, P03, P06, P05 |
| native_execution | — | U01, U02, U03, U08, U04, U07, U05, L05 |
| integration | B02, B09 | G01 |

Do not enable SMP or native entry prematurely. See canonical manifest parityPolicy.checkpointGates for exact rules.
