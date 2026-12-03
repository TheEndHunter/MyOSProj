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
    test    byte ptr [ecx], 0 ; Touch the page
    sub     eax, 4096       ; Decrease remaining size
    jmp     @page_loop

@done:
    test    eax, eax
    jz      @allocate
    sub     ecx, eax
    test    byte ptr [ecx], 0 ; Touch final partial page
    
@allocate:
    mov     eax, esp        ; Save current stack pointer
    mov     esp, ecx        ; Set new stack pointer (allocation complete)
    mov     ecx, [eax]      ; Restore original ECX
    mov     eax, [eax + 4]  ; Fetch return address
    jmp     eax             ; Jump back to caller
_chkstk endp
end
