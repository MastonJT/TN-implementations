; Hook for healHitpointBars. Entered through a jmp written over the stock code; leaves through an
; explicit jmp to a verified continuation (docs/engine-symbols.md, "Unit types and healing").
.686
.model flat, c
option casemap :none

include common.inc

UhcHealBar PROTO STDCALL target:DWORD, action:DWORD, amount:DWORD

.data
healTotalNext   dd 009E0CF5h    ; pop edi / fstp [esi+68h]: the action's healed total

.code

; Replaces fld dword ptr [esp+10h] / fadd dword ptr [esi+68h] (7 bytes at 0x9E0CEE) in the heal tick
; FUN_009E0B53, right after its add-HP call (0x9E0CE9, which overhealSources hooks and which
; continues here). EDI = target, ESI = the heal action, [esp+10h] = the HP of this tick. EAX, ECX,
; EDX and the flags are free (a call just returned) and the x87 stack is empty; the stolen
; instructions run last and leave the total in ST0 for the fstp.
UhcHealBarHook PROC
    TRACE_ONCE "healHitpointBars (0x9E0CEE)"
    push dword ptr [esp+10h]        ; amount
    push esi                        ; the heal action
    push edi                        ; target
    call UhcHealBar
    fld dword ptr [esp+10h]         ; stolen 0x9E0CEE
    fadd dword ptr [esi+68h]        ; stolen 0x9E0CF2
    jmp healTotalNext
UhcHealBarHook ENDP

END
