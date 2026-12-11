OPTION CASEMAP:NONE

EXTERN KernelInterruptDispatch:PROC
PUBLIC ResumeInterruptedContextX64
PUBLIC InterruptDefaultTrapStub
PUBLIC InterruptSpuriousStub
PUBLIC LoadInterruptDescriptorTable
PUBLIC ReadCurrentCodeSegment
PUBLIC ReadControlRegister2
PUBLIC MaskLegacyInterrupts
PUBLIC ReadModelSpecificRegister
PUBLIC WriteModelSpecificRegister
PUBLIC EnableCpuInterrupts
PUBLIC WaitForPitChannel0Expiration
PUBLIC HasApicAndFxSaveSupport
PUBLIC EnableFxSaveSupport
PUBLIC MemoryFence

.code

InterruptDefaultTrapStub PROC
    cli
DefaultTrapLoop:
    hlt
    jmp DefaultTrapLoop
InterruptDefaultTrapStub ENDP

InterruptSpuriousStub PROC
    iretq
InterruptSpuriousStub ENDP

InterruptStubSlot MACRO vectorNumber
IF (vectorNumber EQ 8) OR (vectorNumber EQ 10) OR (vectorNumber EQ 11) OR (vectorNumber EQ 12) OR (vectorNumber EQ 13) OR (vectorNumber EQ 14) OR (vectorNumber EQ 17) OR (vectorNumber EQ 21) OR (vectorNumber EQ 29) OR (vectorNumber EQ 30)
    DB 068h
    DD vectorNumber
ELSE
    DB 068h, 0, 0, 0, 0, 068h
    DD vectorNumber
ENDIF
    DB 0E9h
    DD OFFSET InterruptCommonStub - ($ + 4)
    ALIGN 16
ENDM

ALIGN 16
InterruptStubCode LABEL BYTE
vectorNumber = 0
REPT 255
    InterruptStubSlot %vectorNumber
    vectorNumber = vectorNumber + 1
ENDM

.data
ALIGN 8
PUBLIC InterruptStubTable
InterruptStubTable LABEL QWORD
vectorNumber = 0
REPT 255
    DQ OFFSET InterruptStubCode + (vectorNumber * 16)
    vectorNumber = vectorNumber + 1
ENDM
ALIGN 4
InterruptXStateSaveFeatures DWORD 0
InterruptXStateSaveMask DWORD 0
.code

InterruptCommonStub PROC
    push rax
    push rcx
    push rdx
    push rbx
    push rbp
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    mov r12, rsp
    and rsp, -64
    sub rsp, 960          ; Shadow space, aligned xstate area, and diagnostic scratch
    test dword ptr [InterruptXStateSaveFeatures], 1
    jz InterruptSaveLegacyState
    mov qword ptr [rsp + 576], 0
    mov qword ptr [rsp + 584], 0
    mov qword ptr [rsp + 592], 0
    mov qword ptr [rsp + 600], 0
    mov qword ptr [rsp + 608], 0
    mov qword ptr [rsp + 616], 0
    mov qword ptr [rsp + 624], 0
    mov qword ptr [rsp + 632], 0
    mov eax, dword ptr [InterruptXStateSaveMask]
    xor edx, edx
    xsave64 [rsp + 64]
    jmp InterruptStateSaved
InterruptSaveLegacyState:
    fxsave64 [rsp + 64]
InterruptStateSaved:
    cld

    mov rcx, qword ptr [r12 + 120] ; Vector number pushed by stub
    mov rdx, r12                   ; Interrupt frame pointer
    lea r8, [rsp + 64]             ; Saved x87/SSE/AVX state
    call KernelInterruptDispatch

    test dword ptr [InterruptXStateSaveFeatures], 1
    jz InterruptRestoreLegacyState
    mov eax, dword ptr [InterruptXStateSaveMask]
    xor edx, edx
    xrstor64 [rsp + 64]
    jmp InterruptStateRestored
InterruptRestoreLegacyState:
    fxrstor64 [rsp + 64]
InterruptStateRestored:
    mov rsp, r12
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    pop rdx
    pop rcx
    pop rax
    add rsp, 16            ; Clean up normalized vector and error-code slots
    iretq
InterruptCommonStub ENDP

ResumeInterruptedContextX64 PROC
    mov r10, rcx
    mov r11, rdx
    test dword ptr [InterruptXStateSaveFeatures], 1
    jz ResumeInterruptedFxState
    mov eax, dword ptr [InterruptXStateSaveMask]
    xor edx, edx
    xrstor64 [r11]
    jmp ResumeInterruptedStateRestored
ResumeInterruptedFxState:
    fxrstor64 [r11]
ResumeInterruptedStateRestored:
    mov rsp, r10
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    pop rdx
    pop rcx
    pop rax
    add rsp, 16
    iretq
ResumeInterruptedContextX64 ENDP

LoadInterruptDescriptorTable PROC
    lidt fword ptr [rcx]
    ret
LoadInterruptDescriptorTable ENDP

ReadCurrentCodeSegment PROC
    xor eax, eax
    mov ax, cs
    ret
ReadCurrentCodeSegment ENDP

ReadControlRegister2 PROC
    mov rax, cr2
    ret
ReadControlRegister2 ENDP

MaskLegacyInterrupts PROC
    mov al, 0FFh
    out 0A1h, al
    out 21h, al
    ret
MaskLegacyInterrupts ENDP

ReadModelSpecificRegister PROC
    rdmsr
    shl rdx, 32
    or rax, rdx
    ret
ReadModelSpecificRegister ENDP

WriteModelSpecificRegister PROC
    mov rax, rdx
    shr rdx, 32
    wrmsr
    ret
WriteModelSpecificRegister ENDP

EnableCpuInterrupts PROC
    sti
    ret
EnableCpuInterrupts ENDP

WaitForPitChannel0Expiration PROC
    mov dx, 43h
    mov al, 30h
    out dx, al
    mov dx, 40h
    mov ax, 11932
    out dx, al
    mov al, ah
    out dx, al
    mov ecx, 1000000
WaitForPitChannel0Poll:
    mov dx, 43h
    xor al, al
    out dx, al
    mov dx, 40h
    in al, dx
    mov ah, al
    in al, dx
    xchg al, ah
    test ax, ax
    jz WaitForPitChannel0Complete
    pause
    dec ecx
    jnz WaitForPitChannel0Poll
    xor eax, eax
    ret
WaitForPitChannel0Complete:
    mov eax, 1
    ret
WaitForPitChannel0Expiration ENDP

PUBLIC CalibrateInvariantTscFrequency
CalibrateInvariantTscFrequency PROC
    push r12
    xor r8d, r8d
    xor r9d, r9d
    mov r10, -1
    xor r11d, r11d
CalibrateTscSample:
    mov dx, 43h
    mov al, 30h
    out dx, al
    mov dx, 40h
    mov ax, 11932
    out dx, al
    mov al, ah
    out dx, al

    rdtsc
    shl rdx, 32
    or rax, rdx
    mov r12, rax
    mov ecx, 1000000
CalibrateTscWait:
    mov dx, 43h
    xor al, al
    out dx, al
    mov dx, 40h
    in al, dx
    mov ah, al
    in al, dx
    xchg al, ah
    test ax, ax
    jz CalibrateTscExpired
    pause
    dec ecx
    jnz CalibrateTscWait
    xor eax, eax
    jmp CalibrateTscDone

CalibrateTscExpired:
    rdtsc
    shl rdx, 32
    or rax, rdx
    sub rax, r12
    test rax, rax
    jz CalibrateTscFailure
    imul rax, 1193182
    mov ecx, 11932
    xor edx, edx
    div rcx
    test rax, rax
    jz CalibrateTscFailure

    add r9, rax
    cmp rax, r10
    jae CalibrateTscMinimumReady
    mov r10, rax
CalibrateTscMinimumReady:
    cmp rax, r11
    jbe CalibrateTscMaximumReady
    mov r11, rax
CalibrateTscMaximumReady:
    inc r8d
    cmp r8d, 3
    jb CalibrateTscSample

    mov rax, r11
    sub rax, r10
    imul rax, 100
    cmp rax, r10
    ja CalibrateTscFailure
    mov rax, r9
    xor edx, edx
    mov ecx, 3
    div rcx
    imul rax, 99
    xor edx, edx
    mov ecx, 100
    div rcx
    jmp CalibrateTscDone

CalibrateTscFailure:
    xor eax, eax
CalibrateTscDone:
    pop r12
    ret
CalibrateInvariantTscFrequency ENDP

PUBLIC SaveAndDisableCpuInterrupts
SaveAndDisableCpuInterrupts PROC
    pushfq
    pop rax
    cli
    ret
SaveAndDisableCpuInterrupts ENDP

PUBLIC RestoreCpuInterrupts
RestoreCpuInterrupts PROC
    test rcx, 200h
    jnz RestoreInterruptStateEnabled
    cli
    ret
RestoreInterruptStateEnabled:
    sti
    ret
RestoreCpuInterrupts ENDP

HasApicAndFxSaveSupport PROC
    push rbx
    mov eax, 1
    cpuid
    and edx, 05000200h
    cmp edx, 05000200h
    sete al
    movzx eax, al
    pop rbx
    ret
HasApicAndFxSaveSupport ENDP

EnableFxSaveSupport PROC
    mov rax, cr0
    btr rax, 2
    btr rax, 3
    bts rax, 1
    mov cr0, rax
    mov rax, cr4
    or rax, 600h
    mov cr4, rax
    ret
EnableFxSaveSupport ENDP

PUBLIC ConfigureXsaveState
ConfigureXsaveState PROC
    push rbx
    mov dword ptr [InterruptXStateSaveFeatures], 0
    mov dword ptr [InterruptXStateSaveMask], 0

    xor eax, eax
    cpuid
    cmp eax, 0Dh
    jb ConfigureXsaveDone

    mov eax, 1
    cpuid
    test ecx, 04000000h
    jz ConfigureXsaveDone

    mov rax, cr4
    bts rax, 18
    mov cr4, rax
    mov eax, 1
    cpuid
    test ecx, 08000000h
    jz ConfigureXsaveDone

    mov eax, 0Dh
    xor ecx, ecx
    cpuid
    mov r10d, eax
    and r10d, 3
    cmp r10d, 3
    jne ConfigureXsaveDone

    mov r8d, 3
    mov r9d, 1
    mov eax, 1
    cpuid
    test ecx, 10000000h
    jz ConfigureXsaveSetMask
    mov eax, 0Dh
    xor ecx, ecx
    cpuid
    test eax, 4
    jz ConfigureXsaveSetMask
    or r8d, 4
    or r9d, 2

ConfigureXsaveSetMask:
    xor ecx, ecx
    mov eax, r8d
    xor edx, edx
    xsetbv
    mov dword ptr [InterruptXStateSaveMask], r8d
    mov dword ptr [InterruptXStateSaveFeatures], r9d

    mov eax, 0Dh
    xor ecx, ecx
    cpuid
    cmp ebx, 576
    jb ConfigureXsaveInvalid
    cmp ebx, 832
    jbe ConfigureXsaveDone

    mov ecx, 0
    mov eax, 3
    xor edx, edx
    xsetbv
    mov dword ptr [InterruptXStateSaveMask], 3
    mov dword ptr [InterruptXStateSaveFeatures], 1
    mov eax, 0Dh
    xor ecx, ecx
    cpuid
    cmp ebx, 576
    jb ConfigureXsaveInvalid
    cmp ebx, 832
    jbe ConfigureXsaveDone

ConfigureXsaveInvalid:
    mov dword ptr [InterruptXStateSaveMask], 0
    mov dword ptr [InterruptXStateSaveFeatures], 0

ConfigureXsaveDone:
    mov eax, dword ptr [InterruptXStateSaveFeatures]
    pop rbx
    ret
ConfigureXsaveState ENDP

PUBLIC PanicReadFaultAddress
PanicReadFaultAddress PROC
    mov rax, cr2
    ret
PanicReadFaultAddress ENDP

PUBLIC ReadCurrentPageTableRoot
ReadCurrentPageTableRoot PROC
    mov rax, cr3
    ret
ReadCurrentPageTableRoot ENDP

MemoryFence PROC
    mfence
    ret
MemoryFence ENDP

PUBLIC CpuWaitForInterrupt
CpuWaitForInterrupt PROC
    hlt
    ret
CpuWaitForInterrupt ENDP

PUBLIC CpuEnableInterruptsAndWait
CpuEnableInterruptsAndWait PROC
    sti
    hlt
    ret
CpuEnableInterruptsAndWait ENDP

PUBLIC ReadCpuFlagsX64
ReadCpuFlagsX64 PROC
    pushfq
    pop rax
    ret
ReadCpuFlagsX64 ENDP

PUBLIC CpuHaltForever
CpuHaltForever PROC
    cli
cpu_halt_loop:
    hlt
    jmp cpu_halt_loop
CpuHaltForever ENDP

PUBLIC SwitchCpuContextX64
SwitchCpuContextX64 PROC
    pushfq
    pop rax
    cli
    mov qword ptr [rcx + 80], rax
    lea rax, [rsp + 8]
    mov qword ptr [rcx], rax
    mov rax, qword ptr [rsp]
    mov qword ptr [rcx + 8], rax
    mov qword ptr [rcx + 16], rbx
    mov qword ptr [rcx + 24], rbp
    mov qword ptr [rcx + 32], rsi
    mov qword ptr [rcx + 40], rdi
    mov qword ptr [rcx + 48], r12
    mov qword ptr [rcx + 56], r13
    mov qword ptr [rcx + 64], r14
    mov qword ptr [rcx + 72], r15
    mov r8, rcx
    mov r9, rdx

    test dword ptr [InterruptXStateSaveFeatures], 1
    jz SwitchContextSaveFxState
    mov qword ptr [r8 + 640], 0
    mov qword ptr [r8 + 648], 0
    mov qword ptr [r8 + 656], 0
    mov qword ptr [r8 + 664], 0
    mov qword ptr [r8 + 672], 0
    mov qword ptr [r8 + 680], 0
    mov qword ptr [r8 + 688], 0
    mov qword ptr [r8 + 696], 0
    mov eax, dword ptr [InterruptXStateSaveMask]
    xor edx, edx
    xsave64 [r8 + 128]
    jmp SwitchContextRestoreState
SwitchContextSaveFxState:
    fxsave64 [r8 + 128]
SwitchContextRestoreState:
    test dword ptr [InterruptXStateSaveFeatures], 1
    jz SwitchContextRestoreFxState
    mov eax, dword ptr [InterruptXStateSaveMask]
    xor edx, edx
    xrstor64 [r9 + 128]
    jmp SwitchContextRestoreRegisters
SwitchContextRestoreFxState:
    fxrstor64 [r9 + 128]
SwitchContextRestoreRegisters:
    mov r10, qword ptr [r9 + 8]
    mov r11, qword ptr [r9 + 80]
    mov rsp, qword ptr [r9]
    mov rbx, qword ptr [r9 + 16]
    mov rbp, qword ptr [r9 + 24]
    mov rsi, qword ptr [r9 + 32]
    mov rdi, qword ptr [r9 + 40]
    mov r12, qword ptr [r9 + 48]
    mov r13, qword ptr [r9 + 56]
    mov r14, qword ptr [r9 + 64]
    mov r15, qword ptr [r9 + 72]
    push r11
    popfq
    jmp r10
SwitchCpuContextX64 ENDP

PUBLIC CpuContextEntryTrampolineX64
CpuContextEntryTrampolineX64 PROC
    mov rax, qword ptr [r12 + 88]
    mov rcx, qword ptr [r12 + 96]
    sub rsp, 40
    call rax
    add rsp, 40
    mov rcx, r12
    mov rdx, qword ptr [r12 + 104]
    sub rsp, 40
    call SwitchCpuContextX64
    add rsp, 40
    jmp CpuContextReturnTrapX64
CpuContextEntryTrampolineX64 ENDP

PUBLIC CpuContextReturnTrapX64
CpuContextReturnTrapX64 PROC
    cli
CpuContextReturnTrapLoop:
    hlt
    jmp CpuContextReturnTrapLoop
CpuContextReturnTrapX64 ENDP

PUBLIC TriggerKernelBreakpoint
TriggerKernelBreakpoint PROC
    int 3
    ret
TriggerKernelBreakpoint ENDP

PUBLIC TriggerKernelPageFault
TriggerKernelPageFault PROC
    mov rax, 0FFFF800000000000h
    mov rax, qword ptr [rax]
    ret
TriggerKernelPageFault ENDP

PUBLIC TriggerKernelNmiVector
TriggerKernelNmiVector PROC
    int 2
    ret
TriggerKernelNmiVector ENDP

PUBLIC RunKernelExtendedStateDiagnostic
RunKernelExtendedStateDiagnostic PROC
    push r12
    mov r12, rsp
    and rsp, -64
    sub rsp, 1152
    fxsave64 [rsp + 64]
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz ExtendedStateDiagnosticSaved
    vmovdqu ymmword ptr [rsp + 576], ymm0
    vmovdqu ymmword ptr [rsp + 608], ymm1
    vmovdqu ymmword ptr [rsp + 640], ymm2
    vmovdqu ymmword ptr [rsp + 672], ymm3
    vmovdqu ymmword ptr [rsp + 704], ymm4
    vmovdqu ymmword ptr [rsp + 736], ymm5
    vmovdqu ymmword ptr [rsp + 768], ymm6
    vmovdqu ymmword ptr [rsp + 800], ymm7
    vmovdqu ymmword ptr [rsp + 832], ymm8
    vmovdqu ymmword ptr [rsp + 864], ymm9
    vmovdqu ymmword ptr [rsp + 896], ymm10
    vmovdqu ymmword ptr [rsp + 928], ymm11
    vmovdqu ymmword ptr [rsp + 960], ymm12
    vmovdqu ymmword ptr [rsp + 992], ymm13
    vmovdqu ymmword ptr [rsp + 1024], ymm14
    vmovdqu ymmword ptr [rsp + 1056], ymm15
ExtendedStateDiagnosticSaved:
    fninit
    fld1
    fnstsw ax
    mov word ptr [rsp + 1114], ax
    mov dword ptr [rsp + 1104], 03FBFh
    mov rax, 0123456789ABCDEFh
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz ExtendedStateDiagnosticSetSse
    vmovq xmm0, rax
    mov rax, 0FEDCBA987654321h
    vmovq xmm1, rax
    vinsertf128 ymm0, ymm0, xmm1, 1
    jmp ExtendedStateDiagnosticSet
ExtendedStateDiagnosticSetSse:
    movq xmm0, rax
ExtendedStateDiagnosticSet:
    ldmxcsr dword ptr [rsp + 1104]
    int 0F1h

    mov dword ptr [rsp + 1096], 0
    fnstcw word ptr [rsp + 1112]
    cmp word ptr [rsp + 1112], 037Fh
    jne ExtendedStateDiagnosticCheckSse
    fnstsw ax
    cmp ax, word ptr [rsp + 1114]
    jne ExtendedStateDiagnosticCheckSse
    fstp qword ptr [rsp + 1088]
    mov rdx, 0123456789ABCDEFh
    mov rax, 03FF0000000000000h
    cmp qword ptr [rsp + 1088], rax
    jne ExtendedStateDiagnosticCheckSse
    or dword ptr [rsp + 1096], 1
ExtendedStateDiagnosticCheckSse:
    movq rcx, xmm0
    mov rdx, 0123456789ABCDEFh
    cmp rcx, rdx
    jne ExtendedStateDiagnosticCheckAvx
    stmxcsr dword ptr [rsp + 1116]
    mov ecx, dword ptr [rsp + 1116]
    cmp ecx, dword ptr [rsp + 1104]
    jne ExtendedStateDiagnosticCheckAvx
    or dword ptr [rsp + 1096], 2
ExtendedStateDiagnosticCheckAvx:
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz ExtendedStateDiagnosticRestore
    vextractf128 xmm1, ymm0, 1
    movq rcx, xmm1
    mov rdx, 0FEDCBA987654321h
    cmp rcx, rdx
    jne ExtendedStateDiagnosticRestore
    or dword ptr [rsp + 1096], 4
ExtendedStateDiagnosticRestore:
    fxrstor64 [rsp + 64]
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz ExtendedStateDiagnosticRestored
    vmovdqu ymm0, ymmword ptr [rsp + 576]
    vmovdqu ymm1, ymmword ptr [rsp + 608]
    vmovdqu ymm2, ymmword ptr [rsp + 640]
    vmovdqu ymm3, ymmword ptr [rsp + 672]
    vmovdqu ymm4, ymmword ptr [rsp + 704]
    vmovdqu ymm5, ymmword ptr [rsp + 736]
    vmovdqu ymm6, ymmword ptr [rsp + 768]
    vmovdqu ymm7, ymmword ptr [rsp + 800]
    vmovdqu ymm8, ymmword ptr [rsp + 832]
    vmovdqu ymm9, ymmword ptr [rsp + 864]
    vmovdqu ymm10, ymmword ptr [rsp + 896]
    vmovdqu ymm11, ymmword ptr [rsp + 928]
    vmovdqu ymm12, ymmword ptr [rsp + 960]
    vmovdqu ymm13, ymmword ptr [rsp + 992]
    vmovdqu ymm14, ymmword ptr [rsp + 1024]
    vmovdqu ymm15, ymmword ptr [rsp + 1056]
ExtendedStateDiagnosticRestored:
    mov eax, dword ptr [rsp + 1096]
ExtendedStateDiagnosticDone:
    mov rsp, r12
    pop r12
    ret
RunKernelExtendedStateDiagnostic ENDP

PUBLIC ClobberKernelExtendedState
ClobberKernelExtendedState PROC
    sub rsp, 16
    fnstcw word ptr [rsp]
    stmxcsr dword ptr [rsp + 4]
    fninit
    fldcw word ptr [rsp]
    or dword ptr [rsp + 4], 03Fh
    ldmxcsr dword ptr [rsp + 4]
    pxor xmm0, xmm0
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz ClobberKernelExtendedStateDone
    vxorps ymm0, ymm0, ymm0
    vxorps ymm1, ymm1, ymm1
    vxorps ymm2, ymm2, ymm2
    vxorps ymm3, ymm3, ymm3
    vxorps ymm4, ymm4, ymm4
    vxorps ymm5, ymm5, ymm5
    vzeroupper
ClobberKernelExtendedStateDone:
    add rsp, 16
    ret
ClobberKernelExtendedState ENDP

PUBLIC RunX64NonvolatileStatePattern
RunX64NonvolatileStatePattern PROC
    push rbx
    push rbp
    push rsi
    push rdi
    push r12
    push r13
    push r14
    push r15
    mov rax, rsp
    and rsp, -64
    sub rsp, 1152
    mov qword ptr [rsp + 32], rax
    mov qword ptr [rsp + 40], rcx
    mov qword ptr [rsp + 1104], rsp
    fxsave64 [rsp + 64]
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz NonvolatilePatternSaved
    vmovdqu ymmword ptr [rsp + 576], ymm0
    vmovdqu ymmword ptr [rsp + 608], ymm1
    vmovdqu ymmword ptr [rsp + 640], ymm2
    vmovdqu ymmword ptr [rsp + 672], ymm3
    vmovdqu ymmword ptr [rsp + 704], ymm4
    vmovdqu ymmword ptr [rsp + 736], ymm5
    vmovdqu ymmword ptr [rsp + 768], ymm6
    vmovdqu ymmword ptr [rsp + 800], ymm7
    vmovdqu ymmword ptr [rsp + 832], ymm8
    vmovdqu ymmword ptr [rsp + 864], ymm9
    vmovdqu ymmword ptr [rsp + 896], ymm10
    vmovdqu ymmword ptr [rsp + 928], ymm11
    vmovdqu ymmword ptr [rsp + 960], ymm12
    vmovdqu ymmword ptr [rsp + 992], ymm13
    vmovdqu ymmword ptr [rsp + 1024], ymm14
    vmovdqu ymmword ptr [rsp + 1056], ymm15
NonvolatilePatternSaved:
    mov rbx, 1122334455667788h
    mov rbp, 2233445566778899h
    mov rsi, 33445566778899AAh
    mov rdi, 445566778899AABBh
    mov r12, 1234567890ABCDEFh
    mov r13, 66778899AABBCCDDh
    mov r14, 778899AABBCCDDEEh
    mov r15, 8899AABBCCDDEEFFh
    mov rax, 6600000000000006h
    movq xmm6, rax
    punpcklqdq xmm6, xmm6
    mov rax, 6600000000000007h
    movq xmm7, rax
    punpcklqdq xmm7, xmm7
    mov rax, 6600000000000008h
    movq xmm8, rax
    punpcklqdq xmm8, xmm8
    mov rax, 6600000000000009h
    movq xmm9, rax
    punpcklqdq xmm9, xmm9
    mov rax, 660000000000000Ah
    movq xmm10, rax
    punpcklqdq xmm10, xmm10
    mov rax, 660000000000000Bh
    movq xmm11, rax
    punpcklqdq xmm11, xmm11
    mov rax, 660000000000000Ch
    movq xmm12, rax
    punpcklqdq xmm12, xmm12
    mov rax, 660000000000000Dh
    movq xmm13, rax
    punpcklqdq xmm13, xmm13
    mov rax, 660000000000000Eh
    movq xmm14, rax
    punpcklqdq xmm14, xmm14
    mov rax, 660000000000000Fh
    movq xmm15, rax
    punpcklqdq xmm15, xmm15
    mov word ptr [rsp + 52], 077Fh
    mov dword ptr [rsp + 56], 03F80h
    fldcw word ptr [rsp + 52]
    ldmxcsr dword ptr [rsp + 56]
    call qword ptr [rsp + 40]
    mov dword ptr [rsp + 48], eax
    pushfq
    pop rax
    test rax, 400h
    jnz NonvolatilePatternFailed
    cmp rsp, qword ptr [rsp + 1104]
    jne NonvolatilePatternFailed
    mov rax, 1122334455667788h
    cmp rbx, rax
    jne NonvolatilePatternFailed
    mov rax, 2233445566778899h
    cmp rbp, rax
    jne NonvolatilePatternFailed
    mov rax, 33445566778899AAh
    cmp rsi, rax
    jne NonvolatilePatternFailed
    mov rax, 445566778899AABBh
    cmp rdi, rax
    jne NonvolatilePatternFailed
    mov rax, 1234567890ABCDEFh
    cmp r12, rax
    jne NonvolatilePatternFailed
    mov rax, 66778899AABBCCDDh
    cmp r13, rax
    jne NonvolatilePatternFailed
    mov rax, 778899AABBCCDDEEh
    cmp r14, rax
    jne NonvolatilePatternFailed
    mov rax, 8899AABBCCDDEEFFh
    cmp r15, rax
    jne NonvolatilePatternFailed
    movq rax, xmm6
    mov rdx, 6600000000000006h
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movhlps xmm0, xmm6
    movq rax, xmm0
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movq rax, xmm7
    mov rdx, 6600000000000007h
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movhlps xmm0, xmm7
    movq rax, xmm0
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movq rax, xmm8
    mov rdx, 6600000000000008h
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movhlps xmm0, xmm8
    movq rax, xmm0
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movq rax, xmm9
    mov rdx, 6600000000000009h
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movhlps xmm0, xmm9
    movq rax, xmm0
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movq rax, xmm10
    mov rdx, 660000000000000Ah
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movhlps xmm0, xmm10
    movq rax, xmm0
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movq rax, xmm11
    mov rdx, 660000000000000Bh
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movhlps xmm0, xmm11
    movq rax, xmm0
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movq rax, xmm12
    mov rdx, 660000000000000Ch
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movhlps xmm0, xmm12
    movq rax, xmm0
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movq rax, xmm13
    mov rdx, 660000000000000Dh
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movhlps xmm0, xmm13
    movq rax, xmm0
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movq rax, xmm14
    mov rdx, 660000000000000Eh
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movhlps xmm0, xmm14
    movq rax, xmm0
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movq rax, xmm15
    mov rdx, 660000000000000Fh
    cmp rax, rdx
    jne NonvolatilePatternFailed
    movhlps xmm0, xmm15
    movq rax, xmm0
    cmp rax, rdx
    jne NonvolatilePatternFailed
    fnstcw word ptr [rsp + 60]
    mov ax, word ptr [rsp + 60]
    cmp ax, word ptr [rsp + 52]
    jne NonvolatilePatternFailed
    stmxcsr dword ptr [rsp + 60]
    mov eax, dword ptr [rsp + 60]
    and eax, 0FFC0h
    cmp eax, dword ptr [rsp + 56]
    jne NonvolatilePatternFailed
    cmp dword ptr [rsp + 48], 0
    jne NonvolatilePatternFailed
    mov dword ptr [rsp + 48], 1
    jmp NonvolatilePatternRestore
NonvolatilePatternFailed:
    mov dword ptr [rsp + 48], 0
NonvolatilePatternRestore:
    fxrstor64 [rsp + 64]
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz NonvolatilePatternRestored
    vmovdqu ymm0, ymmword ptr [rsp + 576]
    vmovdqu ymm1, ymmword ptr [rsp + 608]
    vmovdqu ymm2, ymmword ptr [rsp + 640]
    vmovdqu ymm3, ymmword ptr [rsp + 672]
    vmovdqu ymm4, ymmword ptr [rsp + 704]
    vmovdqu ymm5, ymmword ptr [rsp + 736]
    vmovdqu ymm6, ymmword ptr [rsp + 768]
    vmovdqu ymm7, ymmword ptr [rsp + 800]
    vmovdqu ymm8, ymmword ptr [rsp + 832]
    vmovdqu ymm9, ymmword ptr [rsp + 864]
    vmovdqu ymm10, ymmword ptr [rsp + 896]
    vmovdqu ymm11, ymmword ptr [rsp + 928]
    vmovdqu ymm12, ymmword ptr [rsp + 960]
    vmovdqu ymm13, ymmword ptr [rsp + 992]
    vmovdqu ymm14, ymmword ptr [rsp + 1024]
    vmovdqu ymm15, ymmword ptr [rsp + 1056]
NonvolatilePatternRestored:
    mov eax, dword ptr [rsp + 48]
    mov rsp, qword ptr [rsp + 32]
    pop r15
    pop r14
    pop r13
    pop r12
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    ret
RunX64NonvolatileStatePattern ENDP

PUBLIC RunAsyncRegisterDiagnostic
RunAsyncRegisterDiagnostic PROC
    push rbx
    push rbp
    push rsi
    push rdi
    push r12
    push r13
    push r14
    push r15
    sub rsp, 72
    mov qword ptr [rsp + 32], rcx
    mov qword ptr [rsp + 40], rdx
    mov qword ptr [rsp + 48], rsp
    mov r15, rcx
    mov r14, rdx

    mov qword ptr [r15 + 96 + r14 * 8], 1
    mov ecx, 30000000
AsyncRegisterBarrierWait:
    mov rax, r14
    xor rax, 1
    cmp qword ptr [r15 + 96 + rax * 8], 1
    je AsyncRegisterBarrierPassed
    pause
    loop AsyncRegisterBarrierWait
    jmp AsyncRegisterFailed
AsyncRegisterBarrierPassed:
    mov qword ptr [r15 + 112 + r14 * 8], 1

    mov rbx, 01122334455667788h
    mov rbp, 02233445566778899h
    mov rsi, 033445566778899AAh
    mov rdi, 0445566778899AABBh
    mov r12, 1234567890ABCDEFh
    mov r13, 066778899AABBCCDDh
    mov r8, 0778899AABBCCDDEEh
    mov r9, 08899AABBCCDDEEFFh
    mov r10, 099AABBCCDDEEFF00h
    mov r11, 0AABBCCDDEEFF0011h
    mov rax, 0BBCCDDEEFF001122h
    mov rdx, 0CCDDEEFF00112233h
    mov ecx, 30000000
AsyncRegisterLoop:
    inc qword ptr [r15 + r14 * 8]
    loop AsyncRegisterLoop

    mov qword ptr [rsp + 56], rax
    mov rax, 01122334455667788h
    cmp rbx, rax
    jne AsyncRegisterFailed
    mov rax, 02233445566778899h
    cmp rbp, rax
    jne AsyncRegisterFailed
    mov rax, 033445566778899AAh
    cmp rsi, rax
    jne AsyncRegisterFailed
    mov rax, 0445566778899AABBh
    cmp rdi, rax
    jne AsyncRegisterFailed
    mov rax, 1234567890ABCDEFh
    cmp r12, rax
    jne AsyncRegisterFailed
    mov rax, 066778899AABBCCDDh
    cmp r13, rax
    jne AsyncRegisterFailed
    mov rax, 0778899AABBCCDDEEh
    cmp r8, rax
    jne AsyncRegisterFailed
    mov rax, 08899AABBCCDDEEFFh
    cmp r9, rax
    jne AsyncRegisterFailed
    mov rax, 099AABBCCDDEEFF00h
    cmp r10, rax
    jne AsyncRegisterFailed
    mov rax, 0AABBCCDDEEFF0011h
    cmp r11, rax
    jne AsyncRegisterFailed
    mov rax, 0BBCCDDEEFF001122h
    cmp qword ptr [rsp + 56], rax
    jne AsyncRegisterFailed
    mov rax, 0CCDDEEFF00112233h
    cmp rdx, rax
    jne AsyncRegisterFailed
    cmp rcx, 0
    jne AsyncRegisterFailed
    cmp r15, qword ptr [rsp + 32]
    jne AsyncRegisterFailed
    cmp r14, qword ptr [rsp + 40]
    jne AsyncRegisterFailed
    cmp rsp, qword ptr [rsp + 48]
    jne AsyncRegisterFailed
    mov qword ptr [r15 + 64 + r14 * 8], 1
    mov eax, 1
    jmp AsyncRegisterStoreResult
AsyncRegisterFailed:
    xor eax, eax
AsyncRegisterStoreResult:
    mov qword ptr [r15 + 16 + r14 * 8], rax

    mov ecx, 30000000
    stc
    std
    pushfq
    pop rax
    mov qword ptr [rsp + 64], rax
AsyncFlagsLoop:
    pause
    loop AsyncFlagsLoop
    pushfq
    pop rax
    mov qword ptr [r15 + 32 + r14 * 8], rax
    cmp rax, qword ptr [rsp + 64]
    jne AsyncFlagsFailed
    mov qword ptr [r15 + 128 + r14 * 8], 1
    jmp AsyncFlagsChecked
AsyncFlagsFailed:
    mov qword ptr [r15 + 128 + r14 * 8], 0
AsyncFlagsChecked:
    cld
    mov rax, r14
    xor rax, 1
    mov rdx, qword ptr [r15 + rax * 8]
    mov qword ptr [r15 + 48 + r14 * 8], rdx

    add rsp, 72
    pop r15
    pop r14
    pop r13
    pop r12
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    ret
RunAsyncRegisterDiagnostic ENDP

PUBLIC RunInitialExtendedStateDiagnosticThread
RunInitialExtendedStateDiagnosticThread PROC
    push rsi
    push r12
    push r13
    mov rax, rsp
    and rsp, -64
    sub rsp, 1152
    mov qword ptr [rsp + 32], rax
    mov r12, qword ptr [rcx]
    mov r13, qword ptr [rcx + 8]
    mov dword ptr [rsp + 48], 0
    mov dword ptr [rsp + 56], 0
    test r13, r13
    jz InitialExtendedStateWaitComplete
    mov ecx, 30000000
InitialExtendedStateWaitForSeed:
    cmp qword ptr [r12], 1
    je InitialExtendedStateWaitComplete
    pause
    loop InitialExtendedStateWaitForSeed
    mov dword ptr [rsp + 56], 1
InitialExtendedStateWaitComplete:
    fxsave64 [rsp + 64]
    cmp dword ptr [rsp + 56], 0
    jne InitialExtendedStateSeed
    cmp word ptr [rsp + 64], 037Fh
    jne InitialExtendedStateFailed
    cmp word ptr [rsp + 66], 0
    jne InitialExtendedStateFailed
    cmp byte ptr [rsp + 68], 0
    jne InitialExtendedStateFailed
    cmp dword ptr [rsp + 88], 01F80h
    jne InitialExtendedStateFailed
    lea rsi, [rsp + 224]
    mov ecx, 32
InitialExtendedStateXmmCheck:
    cmp qword ptr [rsi], 0
    jne InitialExtendedStateFailed
    add rsi, 8
    loop InitialExtendedStateXmmCheck
    mov dword ptr [rsp + 48], 1
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz InitialExtendedStateSeed
    vmovdqu ymmword ptr [rsp + 576], ymm0
    vmovdqu ymmword ptr [rsp + 608], ymm1
    vmovdqu ymmword ptr [rsp + 640], ymm2
    vmovdqu ymmword ptr [rsp + 672], ymm3
    vmovdqu ymmword ptr [rsp + 704], ymm4
    vmovdqu ymmword ptr [rsp + 736], ymm5
    vmovdqu ymmword ptr [rsp + 768], ymm6
    vmovdqu ymmword ptr [rsp + 800], ymm7
    vmovdqu ymmword ptr [rsp + 832], ymm8
    vmovdqu ymmword ptr [rsp + 864], ymm9
    vmovdqu ymmword ptr [rsp + 896], ymm10
    vmovdqu ymmword ptr [rsp + 928], ymm11
    vmovdqu ymmword ptr [rsp + 960], ymm12
    vmovdqu ymmword ptr [rsp + 992], ymm13
    vmovdqu ymmword ptr [rsp + 1024], ymm14
    vmovdqu ymmword ptr [rsp + 1056], ymm15
    lea rsi, [rsp + 576]
    mov ecx, 64
InitialExtendedStateYmmCheck:
    cmp qword ptr [rsi], 0
    jne InitialExtendedStateFailed
    add rsi, 8
    loop InitialExtendedStateYmmCheck
    or dword ptr [rsp + 48], 2
InitialExtendedStateSeed:
    mov rax, r13
    shl rax, 2
    mov ecx, dword ptr [rsp + 48]
    mov dword ptr [r12 + 16 + rax], ecx
    fninit
    fld1
    mov dword ptr [rsp + 52], 01FBFh
    ldmxcsr dword ptr [rsp + 52]
    mov rax, 0A110000000000001h
    movq xmm0, rax
    punpcklqdq xmm0, xmm0
    mov rax, 0A110000000000002h
    movq xmm1, rax
    punpcklqdq xmm1, xmm1
    mov rax, 0A110000000000003h
    movq xmm2, rax
    punpcklqdq xmm2, xmm2
    mov rax, 0A110000000000004h
    movq xmm3, rax
    punpcklqdq xmm3, xmm3
    mov rax, 0A110000000000005h
    movq xmm4, rax
    punpcklqdq xmm4, xmm4
    mov rax, 0A110000000000006h
    movq xmm5, rax
    punpcklqdq xmm5, xmm5
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz InitialExtendedStateReturn
    vxorps ymm0, ymm0, ymm0
    vcmpps ymm0, ymm0, ymm0, 0
    vxorps ymm1, ymm1, ymm1
    vcmpps ymm1, ymm1, ymm1, 0
    vxorps ymm2, ymm2, ymm2
    vcmpps ymm2, ymm2, ymm2, 0
    vxorps ymm3, ymm3, ymm3
    vcmpps ymm3, ymm3, ymm3, 0
    vxorps ymm4, ymm4, ymm4
    vcmpps ymm4, ymm4, ymm4, 0
    vxorps ymm5, ymm5, ymm5
    vcmpps ymm5, ymm5, ymm5, 0
    vinsertf128 ymm6, ymm6, xmm0, 1
    vinsertf128 ymm7, ymm7, xmm0, 1
    vinsertf128 ymm8, ymm8, xmm0, 1
    vinsertf128 ymm9, ymm9, xmm0, 1
    vinsertf128 ymm10, ymm10, xmm0, 1
    vinsertf128 ymm11, ymm11, xmm0, 1
    vinsertf128 ymm12, ymm12, xmm0, 1
    vinsertf128 ymm13, ymm13, xmm0, 1
    vinsertf128 ymm14, ymm14, xmm0, 1
    vinsertf128 ymm15, ymm15, xmm0, 1
InitialExtendedStateReturn:
    test r13, r13
    jnz InitialExtendedStateChecked
    mov qword ptr [r12], 1
    mov ecx, 30000000
InitialExtendedStateWaitForCheck:
    cmp qword ptr [r12 + 8], 1
    je InitialExtendedStateWaitForCheckPassed
    pause
    loop InitialExtendedStateWaitForCheck
    mov dword ptr [r12 + 16], 0
    jmp InitialExtendedStateRestore
InitialExtendedStateWaitForCheckPassed:
    jmp InitialExtendedStateRestore
InitialExtendedStateChecked:
    mov qword ptr [r12 + 8], 1
InitialExtendedStateRestore:
    fldcw word ptr [rsp + 64]
    ldmxcsr dword ptr [rsp + 88]
    mov rsp, qword ptr [rsp + 32]
    pop r13
    pop r12
    pop rsi
    ret
InitialExtendedStateFailed:
    mov rax, r13
    shl rax, 2
    mov dword ptr [r12 + 16 + rax], 0
    jmp InitialExtendedStateSeed
RunInitialExtendedStateDiagnosticThread ENDP

PUBLIC RunAsyncExtendedStateDiagnostic
RunAsyncExtendedStateDiagnostic PROC
    push rbx
    push rbp
    push rsi
    push rdi
    push r12
    push r13
    push r14
    push r15
    mov rax, rsp
    and rsp, -64
    sub rsp, 2368
    mov qword ptr [rsp + 32], rax
    mov r12, rcx
    mov r13, rdx
    fxsave64 [rsp + 64]
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz AsyncExtendedStateCallerSaved
    vmovdqu ymmword ptr [rsp + 576], ymm0
    vmovdqu ymmword ptr [rsp + 608], ymm1
    vmovdqu ymmword ptr [rsp + 640], ymm2
    vmovdqu ymmword ptr [rsp + 672], ymm3
    vmovdqu ymmword ptr [rsp + 704], ymm4
    vmovdqu ymmword ptr [rsp + 736], ymm5
    vmovdqu ymmword ptr [rsp + 768], ymm6
    vmovdqu ymmword ptr [rsp + 800], ymm7
    vmovdqu ymmword ptr [rsp + 832], ymm8
    vmovdqu ymmword ptr [rsp + 864], ymm9
    vmovdqu ymmword ptr [rsp + 896], ymm10
    vmovdqu ymmword ptr [rsp + 928], ymm11
    vmovdqu ymmword ptr [rsp + 960], ymm12
    vmovdqu ymmword ptr [rsp + 992], ymm13
    vmovdqu ymmword ptr [rsp + 1024], ymm14
    vmovdqu ymmword ptr [rsp + 1056], ymm15
AsyncExtendedStateCallerSaved:
    mov qword ptr [r12 + 32 + r13 * 8], 1
    mov rax, r13
    xor rax, 1
    mov ecx, 30000000
AsyncExtendedStateBarrier:
    cmp qword ptr [r12 + 32 + rax * 8], 1
    je AsyncExtendedStateBarrierPassed
    pause
    loop AsyncExtendedStateBarrier
    jmp AsyncExtendedStateFailed
AsyncExtendedStateBarrierPassed:
    mov word ptr [rsp + 2176], 037Fh
    mov qword ptr [rsp + 2184], 100
    mov qword ptr [rsp + 2192], 101
    mov qword ptr [rsp + 2200], 102
    mov qword ptr [rsp + 2208], 103
    mov qword ptr [rsp + 2216], 104
    mov qword ptr [rsp + 2224], 105
    mov qword ptr [rsp + 2232], 106
    mov qword ptr [rsp + 2240], 107
    test r13, r13
    jz AsyncExtendedStateX87Setup
    mov word ptr [rsp + 2176], 077Fh
    mov qword ptr [rsp + 2184], 200
    mov qword ptr [rsp + 2192], 201
    mov qword ptr [rsp + 2200], 202
    mov qword ptr [rsp + 2208], 203
    mov qword ptr [rsp + 2216], 204
    mov qword ptr [rsp + 2224], 205
    mov qword ptr [rsp + 2232], 206
    mov qword ptr [rsp + 2240], 207
AsyncExtendedStateX87Setup:
    fninit
    fldcw word ptr [rsp + 2176]
    fild qword ptr [rsp + 2184]
    fild qword ptr [rsp + 2192]
    fild qword ptr [rsp + 2200]
    fild qword ptr [rsp + 2208]
    fild qword ptr [rsp + 2216]
    fild qword ptr [rsp + 2224]
    fild qword ptr [rsp + 2232]
    fild qword ptr [rsp + 2240]
    ftst
    fnstsw ax
    mov word ptr [rsp + 2178], ax
    mov eax, 01FBFh
    test r13, r13
    jz AsyncExtendedStateMxcsrSetup
    mov eax, 03FBFh
AsyncExtendedStateMxcsrSetup:
    mov dword ptr [rsp + 2180], eax
    ldmxcsr dword ptr [rsp + 2180]
    mov r14, 1122000000000000h
    test r13, r13
    jz AsyncExtendedStateVectorSetup
    mov r14, 2244000000000000h
AsyncExtendedStateVectorSetup:
    mov qword ptr [rsp + 1104], r14
    mov rax, r14
    movq xmm0, rax
    punpcklqdq xmm0, xmm0
    inc rax
    movq xmm1, rax
    punpcklqdq xmm1, xmm1
    inc rax
    movq xmm2, rax
    punpcklqdq xmm2, xmm2
    inc rax
    movq xmm3, rax
    punpcklqdq xmm3, xmm3
    inc rax
    movq xmm4, rax
    punpcklqdq xmm4, xmm4
    inc rax
    movq xmm5, rax
    punpcklqdq xmm5, xmm5
    inc rax
    movq xmm6, rax
    punpcklqdq xmm6, xmm6
    inc rax
    movq xmm7, rax
    punpcklqdq xmm7, xmm7
    inc rax
    movq xmm8, rax
    punpcklqdq xmm8, xmm8
    inc rax
    movq xmm9, rax
    punpcklqdq xmm9, xmm9
    inc rax
    movq xmm10, rax
    punpcklqdq xmm10, xmm10
    inc rax
    movq xmm11, rax
    punpcklqdq xmm11, xmm11
    inc rax
    movq xmm12, rax
    punpcklqdq xmm12, xmm12
    inc rax
    movq xmm13, rax
    punpcklqdq xmm13, xmm13
    inc rax
    movq xmm14, rax
    punpcklqdq xmm14, xmm14
    inc rax
    movq xmm15, rax
    punpcklqdq xmm15, xmm15
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz AsyncExtendedStateWorkload
    vinsertf128 ymm0, ymm0, xmm0, 1
    vinsertf128 ymm1, ymm1, xmm1, 1
    vinsertf128 ymm2, ymm2, xmm2, 1
    vinsertf128 ymm3, ymm3, xmm3, 1
    vinsertf128 ymm4, ymm4, xmm4, 1
    vinsertf128 ymm5, ymm5, xmm5, 1
    vinsertf128 ymm6, ymm6, xmm6, 1
    vinsertf128 ymm7, ymm7, xmm7, 1
    vinsertf128 ymm8, ymm8, xmm8, 1
    vinsertf128 ymm9, ymm9, xmm9, 1
    vinsertf128 ymm10, ymm10, xmm10, 1
    vinsertf128 ymm11, ymm11, xmm11, 1
    vinsertf128 ymm12, ymm12, xmm12, 1
    vinsertf128 ymm13, ymm13, xmm13, 1
    vinsertf128 ymm14, ymm14, xmm14, 1
    vinsertf128 ymm15, ymm15, xmm15, 1
AsyncExtendedStateWorkload:
    mov ecx, 30000000
AsyncExtendedStateLoop:
    inc qword ptr [r12 + r13 * 8]
    loop AsyncExtendedStateLoop
    mov qword ptr [r12 + 48 + r13 * 8], 1
    mov ecx, 30000000
AsyncExtendedStateFinishBarrier:
    mov rax, r13
    xor rax, 1
    cmp qword ptr [r12 + 48 + rax * 8], 1
    je AsyncExtendedStateFinishBarrierPassed
    pause
    loop AsyncExtendedStateFinishBarrier
    jmp AsyncExtendedStateFailed
AsyncExtendedStateFinishBarrierPassed:
    mov rax, r13
    xor rax, 1
    mov rdx, qword ptr [r12 + rax * 8]
    mov qword ptr [r12 + 16 + r13 * 8], rdx
    fxsave64 [rsp + 1152]
    mov dword ptr [rsp + 48], 0
    mov ax, word ptr [rsp + 1152]
    cmp ax, word ptr [rsp + 2176]
    jne AsyncExtendedStateCheckSse
    mov ax, word ptr [rsp + 1154]
    cmp ax, word ptr [rsp + 2178]
    jne AsyncExtendedStateCheckSse
    cmp byte ptr [rsp + 1156], 0FFh
    jne AsyncExtendedStateCheckSse
    fistp qword ptr [rsp + 2248]
    fistp qword ptr [rsp + 2256]
    fistp qword ptr [rsp + 2264]
    fistp qword ptr [rsp + 2272]
    fistp qword ptr [rsp + 2280]
    fistp qword ptr [rsp + 2288]
    fistp qword ptr [rsp + 2296]
    fistp qword ptr [rsp + 2304]
    test r13, r13
    jnz AsyncExtendedStateX87PatternTwo
    cmp qword ptr [rsp + 2248], 107
    jne AsyncExtendedStateCheckSse
    cmp qword ptr [rsp + 2256], 106
    jne AsyncExtendedStateCheckSse
    cmp qword ptr [rsp + 2264], 105
    jne AsyncExtendedStateCheckSse
    cmp qword ptr [rsp + 2272], 104
    jne AsyncExtendedStateCheckSse
    cmp qword ptr [rsp + 2280], 103
    jne AsyncExtendedStateCheckSse
    cmp qword ptr [rsp + 2288], 102
    jne AsyncExtendedStateCheckSse
    cmp qword ptr [rsp + 2296], 101
    jne AsyncExtendedStateCheckSse
    cmp qword ptr [rsp + 2304], 100
    jne AsyncExtendedStateCheckSse
    jmp AsyncExtendedStateX87Passed
AsyncExtendedStateX87PatternTwo:
    cmp qword ptr [rsp + 2248], 207
    jne AsyncExtendedStateCheckSse
    cmp qword ptr [rsp + 2256], 206
    jne AsyncExtendedStateCheckSse
    cmp qword ptr [rsp + 2264], 205
    jne AsyncExtendedStateCheckSse
    cmp qword ptr [rsp + 2272], 204
    jne AsyncExtendedStateCheckSse
    cmp qword ptr [rsp + 2280], 203
    jne AsyncExtendedStateCheckSse
    cmp qword ptr [rsp + 2288], 202
    jne AsyncExtendedStateCheckSse
    cmp qword ptr [rsp + 2296], 201
    jne AsyncExtendedStateCheckSse
    cmp qword ptr [rsp + 2304], 200
    jne AsyncExtendedStateCheckSse
AsyncExtendedStateX87Passed:
    or dword ptr [rsp + 48], 1
AsyncExtendedStateCheckSse:
    mov eax, dword ptr [rsp + 1176]
    cmp eax, dword ptr [rsp + 2180]
    jne AsyncExtendedStateCheckAvx
    mov rsi, rsp
    add rsi, 1312
    mov r14, qword ptr [rsp + 1104]
    mov r15d, 16
AsyncExtendedStateXmmCheck:
    mov rax, qword ptr [rsi]
    cmp rax, r14
    jne AsyncExtendedStateCheckAvx
    mov rax, qword ptr [rsi + 8]
    cmp rax, r14
    jne AsyncExtendedStateCheckAvx
    add rsi, 16
    inc r14
    dec r15d
    jnz AsyncExtendedStateXmmCheck
    or dword ptr [rsp + 48], 2
AsyncExtendedStateCheckAvx:
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz AsyncExtendedStateX87Check
    vmovdqu ymmword ptr [rsp + 1664], ymm0
    vmovdqu ymmword ptr [rsp + 1696], ymm1
    vmovdqu ymmword ptr [rsp + 1728], ymm2
    vmovdqu ymmword ptr [rsp + 1760], ymm3
    vmovdqu ymmword ptr [rsp + 1792], ymm4
    vmovdqu ymmword ptr [rsp + 1824], ymm5
    vmovdqu ymmword ptr [rsp + 1856], ymm6
    vmovdqu ymmword ptr [rsp + 1888], ymm7
    vmovdqu ymmword ptr [rsp + 1920], ymm8
    vmovdqu ymmword ptr [rsp + 1952], ymm9
    vmovdqu ymmword ptr [rsp + 1984], ymm10
    vmovdqu ymmword ptr [rsp + 2016], ymm11
    vmovdqu ymmword ptr [rsp + 2048], ymm12
    vmovdqu ymmword ptr [rsp + 2080], ymm13
    vmovdqu ymmword ptr [rsp + 2112], ymm14
    vmovdqu ymmword ptr [rsp + 2144], ymm15
    lea rsi, [rsp + 1680]
    mov r14, qword ptr [rsp + 1104]
    mov r15d, 16
AsyncExtendedStateYmmCheck:
    mov rax, qword ptr [rsi]
    cmp rax, r14
    jne AsyncExtendedStateX87Check
    mov rax, qword ptr [rsi + 8]
    cmp rax, r14
    jne AsyncExtendedStateX87Check
    add rsi, 32
    inc r14
    dec r15d
    jnz AsyncExtendedStateYmmCheck
    or dword ptr [rsp + 48], 4
AsyncExtendedStateX87Check:
    mov rax, r13
    shl rax, 2
    mov ecx, dword ptr [rsp + 48]
    mov dword ptr [r12 + 64 + rax], ecx
    jmp AsyncExtendedStateRestore
AsyncExtendedStateFailed:
    mov rax, r13
    shl rax, 2
    mov dword ptr [r12 + 64 + rax], 0
AsyncExtendedStateRestore:
    fxrstor64 [rsp + 64]
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz AsyncExtendedStateRestored
    vmovdqu ymm0, ymmword ptr [rsp + 576]
    vmovdqu ymm1, ymmword ptr [rsp + 608]
    vmovdqu ymm2, ymmword ptr [rsp + 640]
    vmovdqu ymm3, ymmword ptr [rsp + 672]
    vmovdqu ymm4, ymmword ptr [rsp + 704]
    vmovdqu ymm5, ymmword ptr [rsp + 736]
    vmovdqu ymm6, ymmword ptr [rsp + 768]
    vmovdqu ymm7, ymmword ptr [rsp + 800]
    vmovdqu ymm8, ymmword ptr [rsp + 832]
    vmovdqu ymm9, ymmword ptr [rsp + 864]
    vmovdqu ymm10, ymmword ptr [rsp + 896]
    vmovdqu ymm11, ymmword ptr [rsp + 928]
    vmovdqu ymm12, ymmword ptr [rsp + 960]
    vmovdqu ymm13, ymmword ptr [rsp + 992]
    vmovdqu ymm14, ymmword ptr [rsp + 1024]
    vmovdqu ymm15, ymmword ptr [rsp + 1056]
AsyncExtendedStateRestored:
    mov eax, dword ptr [r12 + 64 + r13 * 4]
    mov rsp, qword ptr [rsp + 32]
    pop r15
    pop r14
    pop r13
    pop r12
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    ret
RunAsyncExtendedStateDiagnostic ENDP

INCLUDE System\IO\KernelSerialX64.inc

END
