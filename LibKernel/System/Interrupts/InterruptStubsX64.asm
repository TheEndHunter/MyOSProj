OPTION CASEMAP:NONE

EXTERN KernelInterruptDispatch:PROC
PUBLIC InterruptDefaultTrapStub
PUBLIC InterruptSpuriousStub
PUBLIC LoadInterruptDescriptorTable
PUBLIC ReadCurrentCodeSegment
PUBLIC MaskLegacyInterrupts
PUBLIC ReadModelSpecificRegister
PUBLIC WriteModelSpecificRegister
PUBLIC EnableCpuInterrupts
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

InterruptVectorStub MACRO symbolName, vectorNumber
PUBLIC symbolName
symbolName PROC
    push vectorNumber
    jmp InterruptCommonStub
symbolName ENDP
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
    and rsp, -16          ; Align stack to 16 bytes

    mov rcx, qword ptr [r12 + 120] ; Vector number pushed by stub
    mov rdx, r12                   ; Interrupt frame pointer
    call KernelInterruptDispatch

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
    add rsp, 8             ; Clean up pushed vector number
    iretq
InterruptCommonStub ENDP

LoadInterruptDescriptorTable PROC
    lidt fword ptr [rcx]
    ret
LoadInterruptDescriptorTable ENDP

ReadCurrentCodeSegment PROC
    xor eax, eax
    mov ax, cs
    ret
ReadCurrentCodeSegment ENDP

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
    mov rax, cr4
    or rax, 200h
    mov cr4, rax
    ret
EnableFxSaveSupport ENDP

MemoryFence PROC
    mfence
    ret
MemoryFence ENDP

PUBLIC CpuWaitForInterrupt
CpuWaitForInterrupt PROC
    hlt
    ret
CpuWaitForInterrupt ENDP

PUBLIC CpuHaltForever
CpuHaltForever PROC
    cli
cpu_halt_loop:
    hlt
    jmp cpu_halt_loop
CpuHaltForever ENDP

END
