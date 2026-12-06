.486
.model flat
.code

PUBLIC __allshl
PUBLIC __aullshr
PUBLIC __allmul
PUBLIC __aulldiv
PUBLIC __aullrem
PUBLIC _PreemptionAtomicLoad32
PUBLIC _PreemptionAtomicCompareExchange32
PUBLIC _PreemptionAtomicExchange32
PUBLIC _PreemptionAtomicStore32
PUBLIC _PreemptionCpuRelax

__allshl PROC
    cmp cl, 64
    jae allshl_zero
    cmp cl, 32
    jae allshl_high
    shld edx, eax, cl
    shl eax, cl
    ret
allshl_high:
    sub cl, 32
    mov edx, eax
    xor eax, eax
    shl edx, cl
    ret
allshl_zero:
    xor eax, eax
    xor edx, edx
    ret
__allshl ENDP

__aullshr PROC
    cmp cl, 64
    jae aullshr_zero
    cmp cl, 32
    jae aullshr_high
    shrd eax, edx, cl
    shr edx, cl
    ret
aullshr_high:
    sub cl, 32
    mov eax, edx
    xor edx, edx
    shr eax, cl
    ret
aullshr_zero:
    xor eax, eax
    xor edx, edx
    ret
__aullshr ENDP

__allmul PROC
    mov ecx, dword ptr [esp + 12]
    mov eax, dword ptr [esp + 4]
    mul ecx
    mov ecx, dword ptr [esp + 8]
    imul ecx, dword ptr [esp + 12]
    add edx, ecx
    mov ecx, dword ptr [esp + 4]
    imul ecx, dword ptr [esp + 16]
    add edx, ecx
    ret 16
__allmul ENDP

__aulldiv PROC
    push ebx
    push esi
    push edi
    push ebp
    sub esp, 8
    mov eax, dword ptr [esp + 28]
    mov edx, dword ptr [esp + 32]
    mov ebx, dword ptr [esp + 36]
    mov ebp, dword ptr [esp + 40]
    ; Raise the processor's normal divide-error exception for zero divisor.
    mov ecx, ebx
    or ecx, ebp
    jnz divide_nonzero
    div ecx
divide_nonzero:
    xor esi, esi
    xor edi, edi
    mov ecx, 64

divide_loop:
    mov dword ptr [esp + 4], 0
    shl eax, 1
    rcl edx, 1
    setc byte ptr [esp + 4]
    shl esi, 1
    rcl edi, 1
    setc byte ptr [esp]
    or esi, dword ptr [esp + 4]
    cmp byte ptr [esp], 0
    jne divide_subtract
    cmp edi, ebp
    ja divide_subtract
    jb divide_next
    cmp esi, ebx
    jb divide_next

divide_subtract:
    sub esi, ebx
    sbb edi, ebp
    or eax, 1

divide_next:
    dec ecx
    jnz divide_loop

    add esp, 8
    pop ebp
    pop edi
    pop esi
    pop ebx
    ret 16
__aulldiv ENDP

__aullrem PROC
    push ebx
    push esi
    push edi
    push ebp
    sub esp, 8
    mov eax, dword ptr [esp + 28]
    mov edx, dword ptr [esp + 32]
    mov ebx, dword ptr [esp + 36]
    mov ebp, dword ptr [esp + 40]
    ; Raise the processor's normal divide-error exception for zero divisor.
    mov ecx, ebx
    or ecx, ebp
    jnz remainder_nonzero
    div ecx
remainder_nonzero:
    xor esi, esi
    xor edi, edi
    mov ecx, 64

remainder_loop:
    mov dword ptr [esp + 4], 0
    shl eax, 1
    rcl edx, 1
    setc byte ptr [esp + 4]
    shl esi, 1
    rcl edi, 1
    setc byte ptr [esp]
    or esi, dword ptr [esp + 4]
    cmp byte ptr [esp], 0
    jne remainder_subtract
    cmp edi, ebp
    ja remainder_subtract
    jb remainder_next
    cmp esi, ebx
    jb remainder_next

remainder_subtract:
    sub esi, ebx
    sbb edi, ebp
    or eax, 1

remainder_next:
    dec ecx
    jnz remainder_loop

    mov eax, esi
    mov edx, edi
    add esp, 8
    pop ebp
    pop edi
    pop esi
    pop ebx
    ret 16
__aullrem ENDP

_PreemptionAtomicLoad32 PROC
    mov ecx, dword ptr [esp + 4]
    mov eax, dword ptr [ecx]
    ret
_PreemptionAtomicLoad32 ENDP

_PreemptionAtomicCompareExchange32 PROC
    mov ecx, dword ptr [esp + 4]
    mov edx, dword ptr [esp + 8]
    mov eax, dword ptr [esp + 12]
    lock cmpxchg dword ptr [ecx], edx
    ret
_PreemptionAtomicCompareExchange32 ENDP

_PreemptionAtomicExchange32 PROC
    mov ecx, dword ptr [esp + 4]
    mov eax, dword ptr [esp + 8]
    xchg dword ptr [ecx], eax
    ret
_PreemptionAtomicExchange32 ENDP

_PreemptionAtomicStore32 PROC
    mov ecx, dword ptr [esp + 4]
    mov eax, dword ptr [esp + 8]
    xchg dword ptr [ecx], eax
    ret
_PreemptionAtomicStore32 ENDP

_PreemptionCpuRelax PROC
    pause
    ret
_PreemptionCpuRelax ENDP

END
