OPTION CASEMAP:NONE

public __chkstk
public PreemptionAtomicLoad32
public PreemptionAtomicCompareExchange32
public PreemptionAtomicExchange32
public PreemptionAtomicStore32
public PreemptionCpuRelax
public PreemptionReadGsQwordZero
.code

__chkstk proc
    ; RAX = bytes. Preserve RAX and all registers except R10/R11.
    ; Leaf routine: RSP never changes, no saved registers to unwind.
    lea r10, [rsp + 8]   ; Caller RSP before CALL
    mov r11, rax
    test r11, r11
    jz probe_done
probe_loop:
    cmp r11, 4096
    jb probe_final
    sub r10, 4096
    test byte ptr [r10], 0
    sub r11, 4096
    jnz probe_loop
    jmp probe_done
probe_final:
    sub r10, r11
    test byte ptr [r10], 0
probe_done:
    ret
__chkstk endp

PreemptionAtomicLoad32 PROC
    mov eax, dword ptr [rcx]
    ret
PreemptionAtomicLoad32 ENDP

PreemptionAtomicCompareExchange32 PROC
    mov eax, r8d
    lock cmpxchg dword ptr [rcx], edx
    ret
PreemptionAtomicCompareExchange32 ENDP

PreemptionAtomicExchange32 PROC
    xchg dword ptr [rcx], edx
    mov eax, edx
    ret
PreemptionAtomicExchange32 ENDP

PreemptionAtomicStore32 PROC
    xchg dword ptr [rcx], edx
    ret
PreemptionAtomicStore32 ENDP

PreemptionCpuRelax PROC
    pause
    ret
PreemptionCpuRelax ENDP

PreemptionReadGsQwordZero PROC
    mov rax, qword ptr gs:[0]
    ret
PreemptionReadGsQwordZero ENDP

end
