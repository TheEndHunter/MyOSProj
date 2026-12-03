    .text
    .global __chkstk_portable
    .align 2
    .type __chkstk_portable, @function
__chkstk_portable:
    # Custom ABI: a0 = bytes. Preserve a0 and sp.
    mv      t0, a0
    mv      t1, sp
    li      t2, 4096
    beqz    t0, .Ldone
.Lloop:
    bltu    t0, t2, .Lfinal
    sub     t1, t1, t2
    lbu     zero, 0(t1)
    sub     t0, t0, t2
    bnez    t0, .Lloop
    j       .Ldone
.Lfinal:
    sub     t1, t1, t0
    lbu     zero, 0(t1)
.Ldone:
    ret
    .size __chkstk_portable, .-__chkstk_portable
