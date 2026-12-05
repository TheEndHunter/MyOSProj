.686p
.xmm
.model flat

EXTERN _KernelInterruptDispatch:PROC
PUBLIC _InterruptDefaultTrapStub
PUBLIC _InterruptSpuriousStub
PUBLIC _LoadInterruptDescriptorTable
PUBLIC _ReadCurrentCodeSegment
PUBLIC _MaskLegacyInterrupts
PUBLIC _ReadModelSpecificRegister
PUBLIC _WriteModelSpecificRegister
PUBLIC _EnableCpuInterrupts
PUBLIC _HasApicAndFxSaveSupport
PUBLIC _EnableFxSaveSupport
PUBLIC _MemoryFence

.code

_InterruptDefaultTrapStub PROC
    cli
DefaultTrapLoop:
    hlt
    jmp DefaultTrapLoop
_InterruptDefaultTrapStub ENDP

_InterruptSpuriousStub PROC
    iretd
_InterruptSpuriousStub ENDP

InterruptVectorStub MACRO symbolName, vectorNumber
PUBLIC _&symbolName
_&symbolName PROC
    push vectorNumber
    jmp InterruptCommonStub
_&symbolName ENDP
ENDM

InterruptVectorStub InterruptVector32, 32
InterruptVectorStub InterruptVector33, 33
InterruptVectorStub InterruptVector34, 34
InterruptVectorStub InterruptVector35, 35
InterruptVectorStub InterruptVector36, 36
InterruptVectorStub InterruptVector37, 37
InterruptVectorStub InterruptVector38, 38
InterruptVectorStub InterruptVector39, 39
InterruptVectorStub InterruptVector40, 40
InterruptVectorStub InterruptVector41, 41
InterruptVectorStub InterruptVector42, 42
InterruptVectorStub InterruptVector43, 43
InterruptVectorStub InterruptVector44, 44
InterruptVectorStub InterruptVector45, 45
InterruptVectorStub InterruptVector46, 46
InterruptVectorStub InterruptVector47, 47
InterruptVectorStub InterruptVector48, 48

InterruptCommonStub PROC
    pushad
    mov eax, esp
    and esp, -16
    sub esp, 560
    mov dword ptr [esp + 552], eax
    fxsave [esp + 16]
    mov esi, esp
    lea esp, [esp + 544]
    push eax
    push dword ptr [eax + 32]
    call _KernelInterruptDispatch
    add esp, 8
    mov esp, esi
    fxrstor [esp + 16]
    mov esp, dword ptr [esp + 552]
    popad
    add esp, 4
    iretd
InterruptCommonStub ENDP

_LoadInterruptDescriptorTable PROC
    mov eax, dword ptr [esp + 4]
    lidt fword ptr [eax]
    ret
_LoadInterruptDescriptorTable ENDP

_ReadCurrentCodeSegment PROC
    xor eax, eax
    mov ax, cs
    ret
_ReadCurrentCodeSegment ENDP

_MaskLegacyInterrupts PROC
    mov al, 0FFh
    out 0A1h, al
    out 21h, al
    ret
_MaskLegacyInterrupts ENDP

_ReadModelSpecificRegister PROC
    mov ecx, dword ptr [esp + 4]
    rdmsr
    ret
_ReadModelSpecificRegister ENDP

_WriteModelSpecificRegister PROC
    mov ecx, dword ptr [esp + 4]
    mov eax, dword ptr [esp + 8]
    mov edx, dword ptr [esp + 12]
    wrmsr
    ret
_WriteModelSpecificRegister ENDP

_EnableCpuInterrupts PROC
    sti
    ret
_EnableCpuInterrupts ENDP

_HasApicAndFxSaveSupport PROC
    push ebx
    mov eax, 1
    cpuid
    and edx, 05000200h
    cmp edx, 05000200h
    sete al
    movzx eax, al
    pop ebx
    ret
_HasApicAndFxSaveSupport ENDP

_EnableFxSaveSupport PROC
    mov eax, cr4
    or eax, 200h
    mov cr4, eax
    ret
_EnableFxSaveSupport ENDP

_MemoryFence PROC
    mfence
    ret
_MemoryFence ENDP

PUBLIC _SaveAndDisableCpuInterrupts
_SaveAndDisableCpuInterrupts PROC
    pushfd
    pop eax
    cli
    ret
_SaveAndDisableCpuInterrupts ENDP

PUBLIC _RestoreCpuInterrupts
_RestoreCpuInterrupts PROC
    mov eax, dword ptr [esp + 4]
    test eax, 200h
    jnz restore_interrupts_enabled
    cli
    ret
restore_interrupts_enabled:
    sti
    ret
_RestoreCpuInterrupts ENDP

PUBLIC _CpuWaitForInterrupt
_CpuWaitForInterrupt PROC
    hlt
    ret
_CpuWaitForInterrupt ENDP

PUBLIC _CpuEnableInterruptsAndWait
_CpuEnableInterruptsAndWait PROC
    sti
    hlt
    ret
_CpuEnableInterruptsAndWait ENDP

PUBLIC _CpuHaltForever
_CpuHaltForever PROC
    cli
cpu_halt_loop:
    hlt
    jmp cpu_halt_loop
_CpuHaltForever ENDP

END
