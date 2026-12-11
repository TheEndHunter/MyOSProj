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
    xor r9d, r9d
    test r8b, 02h
    jz KernelSerialNoOverrun
    or r9b, 01h
KernelSerialNoOverrun:
    test r8b, 04h
    jz KernelSerialNoParity
    or r9b, 02h
KernelSerialNoParity:
    test r8b, 08h
    jz KernelSerialNoFraming
    or r9b, 04h
KernelSerialNoFraming:
    test r8b, 10h
    jz KernelSerialNoBreak
    or r9b, 08h
KernelSerialNoBreak:
    test r8b, 80h
    jz KernelSerialNoFifoError
    or r9b, 10h
KernelSerialNoFifoError:
    mov byte ptr [r11], r9b
    test r8b, 01h
    jz KernelSerialNoData
    mov dx, 03F8h
    in al, dx
    mov byte ptr [r10], al
    mov eax, 1
    ret

KernelSerialNoData:
    test r9b, 1Fh
    jz KernelSerialReceiveEmpty
    mov eax, 2
    ret
KernelSerialReceiveEmpty:
    xor eax, eax
    ret
KernelSerialX64TryReadByte ENDP