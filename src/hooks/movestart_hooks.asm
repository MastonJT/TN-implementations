.686
.model flat, c
option casemap :none

include common.inc

EXTERN g_uhcMoveStartQueue:DWORD

.data
queueNext dd 00568A22h

.code

; Network command submission: ECX = queue; command and two flags on the stack (ret 0Ch).
UhcMoveStartQueueHook PROC
    TRACE_ONCE "moveStartAnimation command queue (0x568A1A)"
    jmp dword ptr [g_uhcMoveStartQueue]
UhcMoveStartQueueHook ENDP

UhcMoveStartQueueStock PROC
    push ecx
    push ebp
    mov ebp, dword ptr [esp+0Ch]
    test ebp, ebp
    jmp queueNext
UhcMoveStartQueueStock ENDP

END
