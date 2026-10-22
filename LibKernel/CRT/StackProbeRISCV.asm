.global __chkstk_portable
.text
.align 2

__chkstk_portable:
    # a0 = requested allocation size (argument 1)
    mv      t1, sp          

.Lloop_portable:
    li      t2, 4096
    blt     a0, t2, .Lfinal_portable
    addi    t1, t1, -4096   
    lw      x0, 0(t1)       
    addi    a0, a0, -4096   
    j       .Lloop_portable

.Lfinal_portable:
    sub     t1, t1, a0      
    lw      x0, 0(t1)       
    ret                     
