public __chkstk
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
end
