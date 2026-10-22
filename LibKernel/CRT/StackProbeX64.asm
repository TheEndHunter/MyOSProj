public __chkstk
.code

__chkstk proc
    ; RAX contains the amount of bytes to allocate on the stack
    push rcx
    push rax
    
    mov rcx, rsp
    add rcx, 16         ; Adjust for the two pushes
    
    ; Loop and touch every page (4096 bytes) down to the target allocation limit
    ; This ensures pages are properly committed if you implement a paging system later
@page_loop:
    cmp rax, 4096
    jb @done
    sub rcx, 4096
    test [rcx], ecx     ; "Touch" the page
    sub rax, 4096
    jmp @page_loop

@done:
    sub rcx, rax
    test [rcx], ecx     ; Touch final partial page
    
    pop rax
    pop rcx
    ret
__chkstk endp

end