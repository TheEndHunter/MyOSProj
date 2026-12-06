.486
.model flat
.code

PUBLIC _PreemptionAtomicLoad32
PUBLIC _PreemptionAtomicCompareExchange32
PUBLIC _PreemptionAtomicExchange32
PUBLIC _PreemptionAtomicStore32
PUBLIC _PreemptionCpuRelax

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
