public _chkstk
public __chkstk
.model flat
.code

_chkstk proc
__chkstk label near
    push    ecx             ; Save ECX
    lea     ecx, [esp + 8]  ; Get original ESP before the call
    
@page_loop:
    cmp     eax, 4096
    jb      @done
    sub     ecx, 4096       ; Move down one page
    test    [ecx], eax      ; Touch the page
    sub     eax, 4096       ; Decrease remaining size
    jmp     @page_loop

@done:
    sub     ecx, eax
    test    [ecx], eax      ; Touch final partial page
    
    mov     eax, esp        ; Save current stack pointer
    mov     esp, ecx        ; Set new stack pointer (allocation complete)
    mov     ecx, [eax]      ; Restore original ECX
    mov     eax, [eax + 4]  ; Fetch return address
    jmp     eax             ; Jump back to caller
_chkstk endp
end
