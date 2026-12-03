    EXPORT __chkstk
    AREA |.text|, CODE, READONLY, ALIGN=4

__chkstk
    ; Microsoft ARM64 ABI: X15 = bytes / 16. Preserve X15 and SP.
    lsl     x16, x15, #4
    mov     x17, sp
    cbz     x16, probe_done
probe_loop
    cmp     x16, #4096
    blo     probe_final
    sub     x17, x17, #4096
    ldr     xzr, [x17]
    sub     x16, x16, #4096
    cbnz    x16, probe_loop
    b       probe_done
probe_final
    sub     x17, x17, x16
    ldr     xzr, [x17]
probe_done
    ret
    END
