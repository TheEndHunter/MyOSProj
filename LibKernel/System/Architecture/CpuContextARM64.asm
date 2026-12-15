    AREA |.text|, CODE, READONLY, ALIGN=4

    EXPORT CpuEnableArm64ContextState
CpuEnableArm64ContextState
    MRS     X0, CurrentEL
    CMP     X0, #4
    BNE     context_state_unsupported
    MRS     X0, ID_AA64PFR0_EL1
    UBFX    X1, X0, #16, #4
    CMP     X1, #0xF
    BEQ     context_state_unsupported
    UBFX    X1, X0, #20, #4
    CMP     X1, #0xF
    BEQ     context_state_unsupported
    MRS     X0, CPACR_EL1
    UBFX    X1, X0, #16, #2
    CBNZ    X1, context_state_unsupported
    UBFX    X1, X0, #24, #2
    CBNZ    X1, context_state_unsupported
    BIC     X0, X0, #0x300000
    ORR     X0, X0, #0x100000
    MSR     CPACR_EL1, X0
    ISB
    MOV     X0, #1
    RET
context_state_unsupported
    MOV     X0, #0
    RET

    EXPORT CpuReadArm64Daif
CpuReadArm64Daif
    MRS     X0, DAIF
    RET

    EXPORT CpuReadArm64Counter
CpuReadArm64Counter
    MRS     X0, CNTVCT_EL0
    RET

    EXPORT CpuReadArm64CounterFrequency
CpuReadArm64CounterFrequency
    MRS     X0, CNTFRQ_EL0
    RET

    EXPORT SwitchCpuContextARM64
SwitchCpuContextARM64
    STP     X19, X20, [X0, #16]
    STP     X21, X22, [X0, #32]
    STP     X23, X24, [X0, #48]
    STP     X25, X26, [X0, #64]
    STP     X27, X28, [X0, #80]
    STP     X29, X30, [X0, #96]
    MOV     X2, SP
    STR     X2, [X0, #0]
    ADR     X2, SwitchCpuContextResumeARM64
    STR     X2, [X0, #8]
    MRS     X2, FPCR
    STR     X2, [X0, #112]
    MRS     X2, FPSR
    STR     X2, [X0, #120]
    MRS     X2, DAIF
    STR     X2, [X0, #128]
    STP     Q0, Q1, [X0, #144]
    STP     Q2, Q3, [X0, #176]
    STP     Q4, Q5, [X0, #208]
    STP     Q6, Q7, [X0, #240]
    STP     Q8, Q9, [X0, #272]
    STP     Q10, Q11, [X0, #304]
    STP     Q12, Q13, [X0, #336]
    STP     Q14, Q15, [X0, #368]
    STP     Q16, Q17, [X0, #400]
    STP     Q18, Q19, [X0, #432]
    STP     Q20, Q21, [X0, #464]
    STP     Q22, Q23, [X0, #496]
    STP     Q24, Q25, [X0, #528]
    STP     Q26, Q27, [X0, #560]
    STP     Q28, Q29, [X0, #592]
    STP     Q30, Q31, [X0, #624]

    LDP     Q0, Q1, [X1, #144]
    LDP     Q2, Q3, [X1, #176]
    LDP     Q4, Q5, [X1, #208]
    LDP     Q6, Q7, [X1, #240]
    LDP     Q8, Q9, [X1, #272]
    LDP     Q10, Q11, [X1, #304]
    LDP     Q12, Q13, [X1, #336]
    LDP     Q14, Q15, [X1, #368]
    LDP     Q16, Q17, [X1, #400]
    LDP     Q18, Q19, [X1, #432]
    LDP     Q20, Q21, [X1, #464]
    LDP     Q22, Q23, [X1, #496]
    LDP     Q24, Q25, [X1, #528]
    LDP     Q26, Q27, [X1, #560]
    LDP     Q28, Q29, [X1, #592]
    LDP     Q30, Q31, [X1, #624]
    LDR     X2, [X1, #112]
    MSR     FPCR, X2
    LDR     X2, [X1, #120]
    MSR     FPSR, X2
    LDR     X4, [X1, #0]
    MOV     SP, X4
    LDR     X2, [X1, #8]
    LDR     X3, [X1, #128]
    LDP     X19, X20, [X1, #16]
    LDP     X21, X22, [X1, #32]
    LDP     X23, X24, [X1, #48]
    LDP     X25, X26, [X1, #64]
    LDP     X27, X28, [X1, #80]
    LDP     X29, X30, [X1, #96]
    MSR     DAIF, X3
    ISB
    BR      X2
SwitchCpuContextResumeARM64
    RET

    EXPORT CpuContextEntryTrampolineARM64
CpuContextEntryTrampolineARM64
    LDR     X16, [X19, #656]
    LDR     X0, [X19, #664]
    BLR     X16
    MOV     X0, X19
    LDR     X1, [X19, #672]
    BL      SwitchCpuContextARM64
    B       CpuContextReturnTrapARM64

    EXPORT CpuContextReturnTrapARM64
CpuContextReturnTrapARM64
    MSR     DAIFSet, #0xF
    ISB
context_return_trap_loop
    WFI
    B       context_return_trap_loop

    EXPORT Arm64SchedulerContextDiagnosticEntry
Arm64SchedulerContextDiagnosticEntry
    SUB     SP, SP, #16
    STP     X0, X30, [SP]
    MOV     X17, X0
    STP     X19, X20, [X17, #0]
    STP     X21, X22, [X17, #16]
    STP     X23, X24, [X17, #32]
    STP     X25, X26, [X17, #48]
    STP     X27, X28, [X17, #64]
    STP     X29, X30, [X17, #80]
    MOV     X16, SP
    STR     X16, [X17, #96]
    MRS     X16, FPCR
    STR     X16, [X17, #104]
    MRS     X16, FPSR
    STR     X16, [X17, #112]
    MRS     X16, DAIF
    STR     X16, [X17, #120]
    MOV     X16, SP
    AND     X16, X16, #0xF
    STR     X16, [X17, #128]
    STP     Q0, Q1, [X17, #144]
    STP     Q2, Q3, [X17, #176]
    STP     Q4, Q5, [X17, #208]
    STP     Q6, Q7, [X17, #240]
    STP     Q8, Q9, [X17, #272]
    STP     Q10, Q11, [X17, #304]
    STP     Q12, Q13, [X17, #336]
    STP     Q14, Q15, [X17, #368]
    STP     Q16, Q17, [X17, #400]
    STP     Q18, Q19, [X17, #432]
    STP     Q20, Q21, [X17, #464]
    STP     Q22, Q23, [X17, #496]
    STP     Q24, Q25, [X17, #528]
    STP     Q26, Q27, [X17, #560]
    STP     Q28, Q29, [X17, #592]
    STP     Q30, Q31, [X17, #624]

    MOV     X0, X19
    LDR     X1, [X19, #672]
    BL      SwitchCpuContextARM64

    LDR     X17, [SP]
    ADD     X17, X17, #656
    STP     X19, X20, [X17, #0]
    STP     X21, X22, [X17, #16]
    STP     X23, X24, [X17, #32]
    STP     X25, X26, [X17, #48]
    STP     X27, X28, [X17, #64]
    STP     X29, X30, [X17, #80]
    MOV     X16, SP
    STR     X16, [X17, #96]
    MRS     X16, FPCR
    STR     X16, [X17, #104]
    MRS     X16, FPSR
    STR     X16, [X17, #112]
    MRS     X16, DAIF
    STR     X16, [X17, #120]
    MOV     X16, SP
    AND     X16, X16, #0xF
    STR     X16, [X17, #128]
    STP     Q0, Q1, [X17, #144]
    STP     Q2, Q3, [X17, #176]
    STP     Q4, Q5, [X17, #208]
    STP     Q6, Q7, [X17, #240]
    STP     Q8, Q9, [X17, #272]
    STP     Q10, Q11, [X17, #304]
    STP     Q12, Q13, [X17, #336]
    STP     Q14, Q15, [X17, #368]
    STP     Q16, Q17, [X17, #400]
    STP     Q18, Q19, [X17, #432]
    STP     Q20, Q21, [X17, #464]
    STP     Q22, Q23, [X17, #496]
    STP     Q24, Q25, [X17, #528]
    STP     Q26, Q27, [X17, #560]
    STP     Q28, Q29, [X17, #592]
    STP     Q30, Q31, [X17, #624]

    LDP     X0, X30, [SP]
    ADD     SP, SP, #16
    RET

    END
