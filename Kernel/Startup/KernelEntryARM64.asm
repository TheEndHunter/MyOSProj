    AREA |.text|, CODE, READONLY, ALIGN=11

    IMPORT KernelMainArm64
    EXPORT KernelEntryARM64
KernelEntryARM64
    MOV     X23, #0
    MSR     DAIFSet, #0xF
    MOV     X9, SP
    AND     X9, X9, #0xF
    CBNZ    X9, KernelEntryHalt
    MRS     X9, CurrentEL
    CMP     X9, #4
    B.EQ    KernelEntryAtEL1
    CMP     X9, #8
    B.NE    KernelEntryHalt

    MRS     X19, SCTLR_EL2
    TBNZ    X19, #0, KernelEntryConfigureEl1Translation
    MOV     X9, SP
    MSR     SP_EL1, X9
    B       KernelEntryPrepareEl2Exit

KernelEntryConfigureEl1Translation
    MRS     X20, TCR_EL2
    MRS     X21, TTBR0_EL2
    MRS     X22, MAIR_EL2

    UBFX    X10, X20, #0, #6
    CMP     X10, #16
    B.LO    KernelEntryHalt
    CMP     X10, #24
    B.HI    KernelEntryHalt
    UBFX    X10, X20, #14, #2
    CBNZ    X10, KernelEntryHalt
    TBNZ    X20, #7, KernelEntryHalt
    TBNZ    X20, #59, KernelEntryHalt
    UBFX    X10, X20, #16, #3
    CMP     X10, #5
    B.HI    KernelEntryHalt
    UBFX    X11, X21, #12, #36
    CBZ     X11, KernelEntryHalt
    UBFX    X11, X21, #1, #11
    CBNZ    X11, KernelEntryHalt

    CMP     X10, #0
    B.EQ    KernelEntryCheckPhysical32
    CMP     X10, #1
    B.EQ    KernelEntryCheckPhysical36
    CMP     X10, #2
    B.EQ    KernelEntryCheckPhysical40
    CMP     X10, #3
    B.EQ    KernelEntryCheckPhysical42
    CMP     X10, #4
    B.EQ    KernelEntryCheckPhysical44
    B       KernelEntryPhysicalAddressValid
KernelEntryCheckPhysical32
    UBFX    X11, X21, #32, #16
    CBNZ    X11, KernelEntryHalt
    B       KernelEntryPhysicalAddressValid
KernelEntryCheckPhysical36
    UBFX    X11, X21, #36, #12
    CBNZ    X11, KernelEntryHalt
    B       KernelEntryPhysicalAddressValid
KernelEntryCheckPhysical40
    UBFX    X11, X21, #40, #8
    CBNZ    X11, KernelEntryHalt
    B       KernelEntryPhysicalAddressValid
KernelEntryCheckPhysical42
    UBFX    X11, X21, #42, #6
    CBNZ    X11, KernelEntryHalt
    B       KernelEntryPhysicalAddressValid
KernelEntryCheckPhysical44
    UBFX    X11, X21, #44, #4
    CBNZ    X11, KernelEntryHalt

KernelEntryPhysicalAddressValid
    MOV     X11, X22
    MOV     X12, #0
KernelEntryCheckMair
    AND     X13, X11, #0xFF
    CMP     X13, #0xFF
    B.EQ    KernelEntryMairValid
    LSR     X11, X11, #8
    ADD     X12, X12, #1
    CMP     X12, #8
    B.LO    KernelEntryCheckMair
    B       KernelEntryHalt

KernelEntryMairValid
    MOV     X9, SP
    MSR     SP_EL1, X9

    UBFX    X11, X20, #0, #16
    MRS     X10, ID_AA64MMFR0_EL1
    UBFX    X10, X10, #0, #4
    CMP     X10, #5
    B.LS    KernelEntryHardwarePhysicalRangeReady
    CMP     X10, #6
    B.HI    KernelEntryHalt
    MOV     X10, #5
KernelEntryHardwarePhysicalRangeReady
    LSL     X10, X10, #32
    ORR     X11, X11, X10
    MOV     X10, #16
    LSL     X10, X10, #16
    ORR     X11, X11, X10
    MOV     X10, #1
    LSL     X10, X10, #23
    ORR     X11, X11, X10
    MOV     X10, #0x75
    LSL     X10, X10, #24
    ORR     X11, X11, X10
    MOV     X23, #1

KernelEntryPrepareEl2Exit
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
    ADR     X10, KernelEntryExceptionVectors
    MSR     VBAR_EL1, X10
    ISB
    CBZ     X23, KernelEntryConfigureCoprocessor
    DSB     SY
    MSR     MAIR_EL1, X22
    MSR     TCR_EL1, X11
    MSR     TTBR0_EL1, X21
    ISB
    TLBI    VMALLE1
    DSB     SY
    ISB
    MRS     X10, SCTLR_EL1
    BIC     X10, X10, #0x1
    BIC     X10, X10, #0x2
    BIC     X10, X10, #0x4
    BIC     X10, X10, #0x1000
    ORR     X10, X10, #0x1
    TBNZ    X19, #2, KernelEntryEnableEl1DataCache
    B       KernelEntryCheckEl1InstructionCache
KernelEntryEnableEl1DataCache
    ORR     X10, X10, #0x4
KernelEntryCheckEl1InstructionCache
    TBNZ    X19, #12, KernelEntryEnableEl1InstructionCache
    B       KernelEntryEnableEl1Mmu
KernelEntryEnableEl1InstructionCache
    ORR     X10, X10, #0x1000
KernelEntryEnableEl1Mmu
    MSR     SCTLR_EL1, X10
    ISB
KernelEntryConfigureCoprocessor
    MRS     X10, SCTLR_EL1
    BIC     X10, X10, #0x2
    MSR     SCTLR_EL1, X10
    ISB
    MRS     X10, CPACR_EL1
    BIC     X10, X10, #0x300000
    ORR     X10, X10, #0x100000
    MSR     CPACR_EL1, X10
    ISB
    BL      KernelMainArm64
    B       KernelEntryHalt

KernelEntryHalt
    WFE
    B       KernelEntryHalt

KernelEntryExceptionHalt
    WFE
    B       KernelEntryExceptionHalt

    ALIGN 2048
KernelEntryExceptionVectors
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    B       KernelEntryExceptionHalt
    SPACE   124
    END
