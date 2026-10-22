    EXPORT __chkstk
    AREA |.text|, CODE, READONLY, ALIGN=4

__chkstk
    ; X15 contains the requested stack allocation size
    mov     x16, sp             ; Copy current Stack Pointer
    
lw_loop
    cmp     x15, #4096
    blt     lw_done
    sub     x16, x16, #4096     ; Move down one page
    ldr     w17, [x16]          ; Probe / "Touch" the page
    sub     x15, x15, #4096     ; Decrement remaining allocation
    b       lw_loop

lw_done
    sub     x16, x16, x15
    ldr     w17, [x16]          ; Probe the last partial page
    ret

    END
