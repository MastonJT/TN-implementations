; Hook for trainTimeIncrease: the end of the Maintain cycle start (FUN_009E2829), where its three paths join after
; [esi+6Ch] holds the cycle's points (count x TrainPoints, or the base proto's with flag 9Eh). It re-executes the
; stock instructions it replaces and leaves through an explicit jmp to the verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcTtiMaintainCycleStart PROTO STDCALL action:DWORD

.data
cycleStartNext  dd 009E2A47h    ; mov [esi+74h],edx

.code

; Replaces xor edx,edx / mov [esi+70h],edx (5 bytes) at 0x9E2A42. ESI = the Maintain action; the x87 stack is empty
; (the fstp at 0x9E2A13 popped it). UhcTtiMaintainCycleStart may rewrite [esi+6Ch]. pushad / popad keep every
; register; the stolen instructions run after it, so EDX = 0 and the flags are those of the xor, as in stock.
UhcTtiMaintainCycleStartHook PROC
    TRACE_ONCE "trainTimeIncrease Maintain cycle start (0x9E2A42)"
    pushad
    push esi
    call UhcTtiMaintainCycleStart
    popad
    xor edx, edx                    ; stolen 0x9E2A42
    mov dword ptr [esi+70h], edx    ; stolen 0x9E2A44
    jmp cycleStartNext
UhcTtiMaintainCycleStartHook ENDP

END
