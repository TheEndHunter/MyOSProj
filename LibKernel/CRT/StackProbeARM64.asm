    EXPORT __chkstk
    AREA |.text|, CODE, READONLY, ALIGN=4

__chkstk
    ; Microsoft ARM64 ABI: X15 = bytes / 16. Preserve X15 and SP.
    lsl     x16, x15, #4
    mov     x17, sp
    cbz     x16, probe_done
probe_loop
    cmp     x16, #1, LSL #12
    blo     probe_final
    sub     x17, x17, #1, LSL #12
    ldr     xzr, [x17]
    sub     x16, x16, #1, LSL #12
    cbnz    x16, probe_loop
    b       probe_done
probe_final
    sub     x17, x17, x16
    ldr     xzr, [x17]
probe_done
    ret

    EXPORT VmmArm64CleanInvalidateDataCacheRange
VmmArm64CleanInvalidateDataCacheRange
    MRS     X2, CTR_EL0
    UBFX    X3, X2, #16, #4
    MOV     X4, #4
    LSL     X3, X4, X3
    SUB     X4, X3, #1
    BIC     X5, X0, X4
    ADD     X6, X0, X1
    DSB     SY
cache_clean_invalidate_loop
    DC      CIVAC, X5
    SUB     X7, X6, X5
    CMP     X7, X3
    BLS     cache_clean_invalidate_done
    ADD     X5, X5, X3
    B       cache_clean_invalidate_loop
cache_clean_invalidate_done
    DSB     SY
    RET

    EXPORT VmmArm64DataMemoryBarrier
VmmArm64DataMemoryBarrier
    DSB     SY
    RET

    EXPORT CpuWaitForInterrupt
CpuWaitForInterrupt
    WFI
    RET

    EXPORT SaveAndDisableCpuInterrupts
SaveAndDisableCpuInterrupts
    MRS     X0, DAIF
    MSR     DAIFSet, #0x2
    ISB
    RET

    EXPORT RestoreCpuInterrupts
RestoreCpuInterrupts
    MSR     DAIF, X0
    ISB
    RET

    EXPORT Arm64EnableCpuInterrupts
Arm64EnableCpuInterrupts
    MSR     DAIFClr, #0x2
    ISB
    RET

    EXPORT CpuHaltForever
CpuHaltForever
    MSR     DAIFSet, #0xF
    DSB     SY
cpu_halt_loop
    WFI
    B       cpu_halt_loop

    EXPORT PreemptionAtomicLoad32
PreemptionAtomicLoad32
    LDAR    W0, [X0]
    RET

    EXPORT PreemptionAtomicCompareExchange32
PreemptionAtomicCompareExchange32
compare_exchange_retry
    LDAXR   W3, [X0]
    CMP     W3, W2
    B.NE    compare_exchange_mismatch
    STLXR   W4, W1, [X0]
    CBNZ    W4, compare_exchange_retry
    MOV     W0, W3
    RET
compare_exchange_mismatch
    CLREX
    MOV     W0, W3
    RET

    EXPORT PreemptionAtomicExchange32
PreemptionAtomicExchange32
exchange_retry
    LDAXR   W2, [X0]
    STLXR   W3, W1, [X0]
    CBNZ    W3, exchange_retry
    MOV     W0, W2
    RET

    EXPORT PreemptionAtomicStore32
PreemptionAtomicStore32
    STLR    W1, [X0]
    RET

    EXPORT PreemptionCpuRelax
PreemptionCpuRelax
    YIELD
    RET

    EXPORT VmmArm64ReadCurrentEl
VmmArm64ReadCurrentEl
    MRS     X0, CurrentEL
    RET

    EXPORT VmmArm64ReadTtbr0
VmmArm64ReadTtbr0
    MRS     X0, TTBR0_EL1
    RET

    EXPORT VmmArm64ReadTcr
VmmArm64ReadTcr
    MRS     X0, TCR_EL1
    RET

    EXPORT VmmArm64ReadMair
VmmArm64ReadMair
    MRS     X0, MAIR_EL1
    RET

    EXPORT VmmArm64ReadSctlr
VmmArm64ReadSctlr
    MRS     X0, SCTLR_EL1
    RET

    EXPORT VmmArm64SwitchTtbr0
VmmArm64SwitchTtbr0
    DSB     ISHST
    MSR     TTBR0_EL1, X0
    ISB
    TLBI    VMALLE1
    DSB     ISH
    ISB
    RET

    EXPORT VmmArm64InvalidatePage
VmmArm64InvalidatePage
    LSR     X0, X0, #12
    DSB     ISHST
    TLBI    VAAE1IS, X0
    DSB     ISH
    ISB
    RET

    EXPORT VmmArm64CleanDataCache
VmmArm64CleanDataCache
    MRS     X1, CTR_EL0
    UBFX    X2, X1, #16, #4
    MOV     X3, #4
    LSL     X2, X3, X2
    SUB     X4, X2, #1
    BIC     X5, X0, X4
    ADD     X6, X0, #1, LSL #12
clean_data_cache
    DC      CVAU, X5
    ADD     X5, X5, X2
    CMP     X5, X6
    BLO     clean_data_cache
    DSB     ISH
    RET

    EXPORT VmmArm64InvalidateInstructionCache
VmmArm64InvalidateInstructionCache
    MRS     X1, CTR_EL0
    UBFX    X2, X1, #0, #4
    MOV     X3, #4
    LSL     X2, X3, X2
    SUB     X4, X2, #1
    BIC     X5, X0, X4
    ADD     X6, X0, #1, LSL #12
sync_instruction_cache
    IC      IVAU, X5
    ADD     X5, X5, X2
    CMP     X5, X6
    BLO     sync_instruction_cache
    DSB     ISH
    ISB
    RET

    END
