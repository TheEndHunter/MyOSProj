    AREA |.text|, CODE, READONLY, ALIGN=4

    IMPORT KernelMainArm64
    EXPORT KernelEntryARM64
KernelEntryARM64
    MRS     X9, CurrentEL
    CMP     X9, #4
    B.EQ    KernelEntryAtEL1
    CMP     X9, #8
    B.NE    KernelEntryHalt

    MRS     X19, SCTLR_EL2
    MRS     X20, TCR_EL2
    MRS     X21, TTBR0_EL2
    MRS     X22, MAIR_EL2
    TBNZ    X19, #0, KernelEntryEl2TranslationProbeHalt

    MOV     X9, SP
    MSR     SP_EL1, X9

    MRS     X10, CNTHCTL_EL2
    ORR     X10, X10, #3
    MSR     CNTHCTL_EL2, X10
    MSR     CNTVOFF_EL2, XZR

    MRS     X10, CPTR_EL2
    BIC     X10, X10, #0x400
    MSR     CPTR_EL2, X10

    MOV     X10, #0x80000000
    MSR     HCR_EL2, X10
    ADR     X10, KernelEntryAtEL1
    MSR     ELR_EL2, X10
    MOV     X10, #0x3C5
    MSR     SPSR_EL2, X10
    ISB
    ERET

KernelEntryAtEL1
    MRS     X10, SCTLR_EL1
    BIC     X10, X10, #0x2
    MSR     SCTLR_EL1, X10
    ISB
    MRS     X10, CPACR_EL1
    BIC     X10, X10, #0x300000
    ORR     X10, X10, #0x100000
    MSR     CPACR_EL1, X10
    ISB
    B       KernelMainArm64

KernelEntryEl2TranslationProbeHalt
    WFE
    B       KernelEntryEl2TranslationProbeHalt

KernelEntryHalt
    WFE
    B       KernelEntryHalt

    AREA |.data|, DATA, READWRITE, ALIGN=12
    END
