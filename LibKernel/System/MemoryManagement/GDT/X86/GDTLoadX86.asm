.386p
.model flat
.code
PUBLIC _GDT_Load

_GDT_Load PROC
    mov eax, [esp + 4]
    lgdt fword ptr [eax]
    mov ax, 10h
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    push 08h
    push offset reload_cs
    retf
reload_cs:
    mov ax, 28h
    ltr ax
    ret
_GDT_Load ENDP

END
