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

PUBLIC KernelSerialX64Initialize
KernelSerialX64Initialize PROC
    mov dx, 03F9h
    xor al, al
    out dx, al
    mov dx, 03FBh
    mov al, 80h
    out dx, al
    mov dx, 03F8h
    mov al, 1
    out dx, al
    mov dx, 03F9h
    xor al, al
    out dx, al
    mov dx, 03FBh
    mov al, 3
    out dx, al
    mov dx, 03FAh
    mov al, 0C7h
    out dx, al
    mov dx, 03FCh
    mov al, 0Bh
    out dx, al
    ret
KernelSerialX64Initialize ENDP

PUBLIC KernelSerialX64WriteByte
KernelSerialX64WriteByte PROC
    mov r8b, cl
    mov r9d, 100000h
PanicSerialWait:
    mov dx, 03FDh
    in al, dx
    test al, 20h
    jnz PanicSerialReady
    dec r9d
    jnz PanicSerialWait
    xor eax, eax
    ret
PanicSerialReady:
    mov dx, 03F8h
    mov al, r8b
    out dx, al
    mov eax, 1
    ret
KernelSerialX64WriteByte ENDP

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
    int 0F1h

    xor eax, eax
    fstp qword ptr [rsp + 1088]
    movq rcx, xmm0
    mov rdx, 0123456789ABCDEFh
    cmp rcx, rdx
    jne ExtendedStateDiagnosticCheckAvx
    mov rdx, 03FF0000000000000h
    cmp qword ptr [rsp + 1088], rdx
    jne ExtendedStateDiagnosticCheckAvx
    or eax, 1
ExtendedStateDiagnosticCheckAvx:
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz ExtendedStateDiagnosticRestore
    vextractf128 xmm1, ymm0, 1
    movq rcx, xmm1
    mov rdx, 0FEDCBA987654321h
    cmp rcx, rdx
    jne ExtendedStateDiagnosticRestore
    or eax, 2
ExtendedStateDiagnosticRestore:
    mov dword ptr [rsp + 1096], eax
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
    pxor xmm0, xmm0
    fninit
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz ClobberKernelExtendedStateDone
    vzeroall
ClobberKernelExtendedStateDone:
    ret
ClobberKernelExtendedState ENDP

PUBLIC RunThreadExtendedStatePattern
RunThreadExtendedStatePattern PROC
    push r12
    push r13
    sub rsp, 632
    fxsave64 [rsp + 64]
    mov r12, rcx
    mov r13d, edx
    cmp r13d, 1
    jne ThreadStatePatternTwoSetup
    mov rax, 1122334455667788h
    mov rdx, 8877665544332211h
    jmp ThreadStateSetLower
ThreadStatePatternTwoSetup:
    mov rax, 0F1E2D3C4B5A6978h
    mov rdx, 8796A5B4C3D2E1F0h
ThreadStateSetLower:
    movq xmm0, rax
    movq xmm1, rdx
    punpcklqdq xmm0, xmm1
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz ThreadStateCallYield
    cmp r13d, 1
    jne ThreadStatePatternTwoUpperSetup
    mov rax, 0123456789ABCDEFh
    mov rdx, 0FEDCBA987654321h
    jmp ThreadStateSetUpper
ThreadStatePatternTwoUpperSetup:
    mov rax, 1029384756ABCDEFh
    mov rdx, 0EFCDAB5647382910h
ThreadStateSetUpper:
    movq xmm1, rax
    movq xmm2, rdx
    punpcklqdq xmm1, xmm2
    vinsertf128 ymm0, ymm0, xmm1, 1
ThreadStateCallYield:
    fninit
    fld1
    xor ecx, ecx
    call r12
    mov r10d, eax
    fstp qword ptr [rsp + 576]
    mov rax, 03FF0000000000000h
    cmp qword ptr [rsp + 576], rax
    jne ThreadStateVerificationFailed
    cmp r13d, 1
    jne ThreadStateVerifyPatternTwo
    mov rax, 1122334455667788h
    mov rdx, 8877665544332211h
    jmp ThreadStateVerifyLower
ThreadStateVerifyPatternTwo:
    mov rax, 0F1E2D3C4B5A6978h
    mov rdx, 8796A5B4C3D2E1F0h
ThreadStateVerifyLower:
    movq r8, xmm0
    cmp r8, rax
    jne ThreadStateVerificationFailed
    movhlps xmm1, xmm0
    movq r8, xmm1
    cmp r8, rdx
    jne ThreadStateVerificationFailed
    test dword ptr [InterruptXStateSaveFeatures], 2
    jz ThreadStateVerificationPassed
    vextractf128 xmm1, ymm0, 1
    cmp r13d, 1
    jne ThreadStateVerifyPatternTwoUpper
    mov rax, 0123456789ABCDEFh
    mov rdx, 0FEDCBA987654321h
    jmp ThreadStateVerifyUpper
ThreadStateVerifyPatternTwoUpper:
    mov rax, 1029384756ABCDEFh
    mov rdx, 0EFCDAB5647382910h
ThreadStateVerifyUpper:
    movq r8, xmm1
    cmp r8, rax
    jne ThreadStateVerificationFailed
    movhlps xmm2, xmm1
    movq r8, xmm2
    cmp r8, rdx
    jne ThreadStateVerificationFailed
ThreadStateVerificationPassed:
    test r10d, r10d
    jnz ThreadStateVerificationFailed
    mov eax, 1
    jmp ThreadStatePatternDone
ThreadStateVerificationFailed:
    xor eax, eax
ThreadStatePatternDone:
    fxrstor64 [rsp + 64]
    add rsp, 632
    pop r13
    pop r12
    ret
RunThreadExtendedStatePattern ENDP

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
AsyncFlagsLoop:
    pause
    loop AsyncFlagsLoop
    pushfq
    pop rax
    mov qword ptr [r15 + 32 + r14 * 8], rax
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

END
