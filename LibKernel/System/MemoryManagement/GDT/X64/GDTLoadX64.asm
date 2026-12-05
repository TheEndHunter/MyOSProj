OPTION CASEMAP:NONE

.code
PUBLIC GDT_Load

GDT_Load PROC
    cli
    lgdt fword ptr [rcx]
    push 08h
    lea rax, reload_cs
    push rax
    retfq
reload_cs:
    mov ax, 10h
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov ax, 28h
    ltr ax
    ret
GDT_Load ENDP

END
