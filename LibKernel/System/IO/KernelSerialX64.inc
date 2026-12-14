PUBLIC KernelSerialX64Initialize
KernelSerialX64Initialize PROC
    mov dx, 03FDh
    in al, dx
    cmp al, 0FFh
    je KernelSerialX64Unavailable

    mov dx, 03F9h
    xor al, al
    out dx, al
    mov dx, 03FBh
    mov al, 80h
    out dx, al
    mov dx, 03F8h
    mov al, 1
    out dx, al
    mov dx, 03F9h
    xor al, al
    out dx, al
    mov dx, 03FBh
    mov al, 3
    out dx, al
    mov dx, 03FAh
    mov al, 0C7h
    out dx, al
    mov dx, 03FCh
    mov al, 0Bh
    out dx, al
    mov eax, 1
    ret

KernelSerialX64Unavailable:
    xor eax, eax
    ret
KernelSerialX64Initialize ENDP

PUBLIC KernelSerialX64WriteByte
KernelSerialX64WriteByte PROC
    mov r8b, cl
    mov r9d, 100000h
KernelSerialWait:
    mov dx, 03FDh
    in al, dx
    test al, 20h
    jnz KernelSerialReady
    dec r9d
    jnz KernelSerialWait
    xor eax, eax
    ret
KernelSerialReady:
    mov dx, 03F8h
    mov al, r8b
    out dx, al
    mov eax, 1
    ret
KernelSerialX64WriteByte ENDP

PUBLIC KernelSerialX64TryReadByte
KernelSerialX64TryReadByte PROC
    mov r10, rcx
    mov r11, rdx
    mov byte ptr [r11], 0

    mov dx, 03FDh
    in al, dx
    mov r8b, al
    mov byte ptr [r11], r8b
    test r8b, 01h
    jz KernelSerialNoData
    mov dx, 03F8h
    in al, dx
    mov byte ptr [r10], al
    mov eax, 1
    ret

KernelSerialNoData:
    test r8b, 9Eh
    jz KernelSerialReceiveEmpty
    mov eax, 2
    ret
KernelSerialReceiveEmpty:
    xor eax, eax
    ret
KernelSerialX64TryReadByte ENDP