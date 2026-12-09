    AREA |.arm64_vectors|, CODE, READONLY, ALIGN=11
    IMPORT  KernelArm64ExceptionDispatch

    EXPORT Arm64ExceptionVectorTable
Arm64ExceptionVectorTable
    B       Arm64VectorEntry0
    SPACE   124
    B       Arm64VectorEntry1
    SPACE   124
    B       Arm64VectorEntry2
    SPACE   124
    B       Arm64VectorEntry3
    SPACE   124
    B       Arm64VectorEntry4
    SPACE   124
    B       Arm64VectorEntry5
    SPACE   124
    B       Arm64VectorEntry6
    SPACE   124
    B       Arm64VectorEntry7
    SPACE   124
    B       Arm64VectorEntry8
    SPACE   124
    B       Arm64VectorEntry9
    SPACE   124
    B       Arm64VectorEntry10
    SPACE   124
    B       Arm64VectorEntry11
    SPACE   124
    B       Arm64VectorEntry12
    SPACE   124
    B       Arm64VectorEntry13
    SPACE   124
    B       Arm64VectorEntry14
    SPACE   124
    B       Arm64VectorEntry15
    SPACE   124

Arm64VectorEntry0
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #0
    B       Arm64ExceptionEntry
Arm64VectorEntry1
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #1
    B       Arm64ExceptionEntry
Arm64VectorEntry2
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #2
    B       Arm64ExceptionEntry
Arm64VectorEntry3
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #3
    B       Arm64ExceptionEntry
Arm64VectorEntry4
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #4
    B       Arm64ExceptionEntry
Arm64VectorEntry5
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #5
    B       Arm64ExceptionEntry
Arm64VectorEntry6
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #6
    B       Arm64ExceptionEntry
Arm64VectorEntry7
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #7
    B       Arm64ExceptionEntry
Arm64VectorEntry8
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #8
    B       Arm64ExceptionEntry
Arm64VectorEntry9
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #9
    B       Arm64ExceptionEntry
Arm64VectorEntry10
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #10
    B       Arm64ExceptionEntry
Arm64VectorEntry11
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #11
    B       Arm64ExceptionEntry
Arm64VectorEntry12
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #12
    B       Arm64ExceptionEntry
Arm64VectorEntry13
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #13
    B       Arm64ExceptionEntry
Arm64VectorEntry14
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #14
    B       Arm64ExceptionEntry
Arm64VectorEntry15
    SUB     SP, SP, #16
    STP     X16, X17, [SP]
    MOV     X16, #15

Arm64ExceptionEntry
    SUB     SP, SP, #832
    STP     X0, X1, [SP, #0]
    STP     X2, X3, [SP, #16]
    STP     X4, X5, [SP, #32]
    STP     X6, X7, [SP, #48]
    STP     X8, X9, [SP, #64]
    STP     X10, X11, [SP, #80]
    STP     X12, X13, [SP, #96]
    STP     X14, X15, [SP, #112]
    STP     X16, X17, [SP, #128]
    STP     X18, X19, [SP, #144]
    STP     X20, X21, [SP, #160]
    STP     X22, X23, [SP, #176]
    STP     X24, X25, [SP, #192]
    STP     X26, X27, [SP, #208]
    STP     X28, X29, [SP, #224]
    STR     X30, [SP, #240]
    STR     X16, [SP, #288]
    LDR     X10, [SP, #832]
    STR     X10, [SP, #128]
    LDR     X10, [SP, #840]
    STR     X10, [SP, #136]
    ADD     X10, SP, #848
    STR     X10, [SP, #248]
    MRS     X10, ELR_EL1
    STR     X10, [SP, #256]
    MRS     X10, SPSR_EL1
    STR     X10, [SP, #264]
    MRS     X10, ESR_EL1
    STR     X10, [SP, #272]
    MRS     X10, FAR_EL1
    STR     X10, [SP, #280]
    MRS     X10, FPCR
    STR     X10, [SP, #296]
    MRS     X10, FPSR
    STR     X10, [SP, #304]
    STP     Q0, Q1, [SP, #320]
    STP     Q2, Q3, [SP, #352]
    STP     Q4, Q5, [SP, #384]
    STP     Q6, Q7, [SP, #416]
    STP     Q8, Q9, [SP, #448]
    STP     Q10, Q11, [SP, #480]
    STP     Q12, Q13, [SP, #512]
    STP     Q14, Q15, [SP, #544]
    STP     Q16, Q17, [SP, #576]
    STP     Q18, Q19, [SP, #608]
    STP     Q20, Q21, [SP, #640]
    STP     Q22, Q23, [SP, #672]
    STP     Q24, Q25, [SP, #704]
    STP     Q26, Q27, [SP, #736]
    STP     Q28, Q29, [SP, #768]
    STP     Q30, Q31, [SP, #800]
    MOV     X19, SP
    LDR     X10, [X19, #288]
    CMP     X10, #5
    B.EQ    Arm64ExceptionDispatchOnThreadStack
    LDR     X20, =Arm64ExceptionStackTop
    MOV     SP, X20
Arm64ExceptionDispatchOnThreadStack
    MOV     X0, X19
    BL      KernelArm64ExceptionDispatch
    MOV     SP, X19
    LDR     X10, [SP, #256]
    MSR     ELR_EL1, X10
    LDR     X10, [SP, #264]
    MSR     SPSR_EL1, X10
    LDR     X10, [SP, #296]
    MSR     FPCR, X10
    LDR     X10, [SP, #304]
    MSR     FPSR, X10
    LDP     Q0, Q1, [SP, #320]
    LDP     Q2, Q3, [SP, #352]
    LDP     Q4, Q5, [SP, #384]
    LDP     Q6, Q7, [SP, #416]
    LDP     Q8, Q9, [SP, #448]
    LDP     Q10, Q11, [SP, #480]
    LDP     Q12, Q13, [SP, #512]
    LDP     Q14, Q15, [SP, #544]
    LDP     Q16, Q17, [SP, #576]
    LDP     Q18, Q19, [SP, #608]
    LDP     Q20, Q21, [SP, #640]
    LDP     Q22, Q23, [SP, #672]
    LDP     Q24, Q25, [SP, #704]
    LDP     Q26, Q27, [SP, #736]
    LDP     Q28, Q29, [SP, #768]
    LDP     Q30, Q31, [SP, #800]
    LDP     X0, X1, [SP, #0]
    LDP     X2, X3, [SP, #16]
    LDP     X4, X5, [SP, #32]
    LDP     X6, X7, [SP, #48]
    LDP     X8, X9, [SP, #64]
    LDP     X10, X11, [SP, #80]
    LDP     X12, X13, [SP, #96]
    LDP     X14, X15, [SP, #112]
    LDP     X16, X17, [SP, #128]
    LDP     X18, X19, [SP, #144]
    LDP     X20, X21, [SP, #160]
    LDP     X22, X23, [SP, #176]
    LDP     X24, X25, [SP, #192]
    LDP     X26, X27, [SP, #208]
    LDP     X28, X29, [SP, #224]
    LDR     X30, [SP, #240]
    ADD     SP, SP, #832
    ADD     SP, SP, #16
    ERET

    EXPORT Arm64InstallExceptionVectorTable
Arm64InstallExceptionVectorTable
    ADR     X0, Arm64ExceptionVectorTable
    MSR     VBAR_EL1, X0
    ISB
    RET

    EXPORT Arm64RunExceptionFrameDiagnostic
Arm64RunExceptionFrameDiagnostic
    STP     X19, X20, [SP, #-16]!
    MOV     X19, #0x1357
    MOV     X20, #0x2468
    MOV     X0, #0xA51F
    SVC     #0x51
    CMP     X0, #1
    CSET    W0, EQ
    LDP     X19, X20, [SP], #16
    RET

    EXPORT Arm64EnableGicSystemRegisters
Arm64EnableGicSystemRegisters
    MRS     X0, ICC_SRE_EL1
    ORR     X0, X0, #1
    MSR     ICC_SRE_EL1, X0
    ISB
    MRS     X0, ICC_SRE_EL1
    AND     X0, X0, #1
    RET

    EXPORT Arm64ReadIccIar1El1
Arm64ReadIccIar1El1
    MRS     X0, ICC_IAR1_EL1
    RET

    EXPORT Arm64WriteIccEoir1El1
Arm64WriteIccEoir1El1
    MSR     ICC_EOIR1_EL1, X0
    ISB
    RET

    EXPORT Arm64SetIccPriorityMask
Arm64SetIccPriorityMask
    MSR     ICC_PMR_EL1, X0
    ISB
    RET

    EXPORT Arm64EnableIccGroup1
Arm64EnableIccGroup1
    MOV     X0, #1
    MSR     ICC_IGRPEN1_EL1, X0
    ISB
    RET

    EXPORT Arm64ReadMpidr
Arm64ReadMpidr
    MRS     X0, MPIDR_EL1
    RET

    EXPORT Arm64ProgramVirtualTimer
Arm64ProgramVirtualTimer
    MSR     CNTV_CTL_EL0, XZR
    MSR     CNTV_TVAL_EL0, X0
    MOV     X1, #1
    MSR     CNTV_CTL_EL0, X1
    ISB
    RET

    EXPORT Arm64DisableVirtualTimer
Arm64DisableVirtualTimer
    MSR     CNTV_CTL_EL0, XZR
    ISB
    RET

    AREA |.arm64_exception_stack|, NOINIT, READWRITE, ALIGN=4
    EXPORT Arm64ExceptionStackTop
Arm64ExceptionStackBottom
    SPACE 16384
Arm64ExceptionStackTop

    END
