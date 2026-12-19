; attackTargetLock (features/targetlock.cpp): two decisions of the attack update FUN_0048A330. Entered through a jmp
; written over the stock code, left through an explicit jmp to a verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcTargetLockRange PROTO STDCALL :DWORD, :DWORD
UhcTargetLockKeepAttack PROTO STDCALL :DWORD, :DWORD

EXTERNDEF g_uhcTargetLockOn:DWORD   ; above 0 while some action carries <TargetLock>

.data
attackGoesOn    dd 0048A58Dh    ; cmp edi,ebx: the update goes on with this attack
otherAttack     dd 004E5346h    ; the stock jne target: the order for the other attack
afterRange      dd 0048A5D3h    ; jbe 48A5E7h, on the flags of the compare the hook re-executes
dropAttack      dd 0048BFC7h    ; setState(0), then the update's epilogue

.code

; Replaces cmp eax,[ecx] / jne 4E5346h (8 bytes) at 0x48A585, in the attack update (vtable 0xB96278 +3Ch). EAX = the
; name index of the attack the tactic would use on the target now (0 or more), ECX = the action under way [esi+4],
; ESI = the unit action, EDI = the target unit, EBX = 0. The same attack goes on at 0x48A58D. For another one,
; UhcTargetLockKeepAttack decides (EAX, ECX and EDX saved): 1 = go on with the attack under way, else the stock order.
UhcTargetLockAttackHook PROC
    TRACE_ONCE "attackTargetLock (0x48A585)"
    cmp eax, dword ptr [ecx]
    je same
    cmp g_uhcTargetLockOn, 0
    je stock
    push eax
    push ecx
    push edx
    push edi
    push esi
    call UhcTargetLockKeepAttack        ; EAX = 1: keep the attack
    test eax, eax
    pop edx
    pop ecx
    pop eax
    jne same
stock:
    jmp otherAttack
same:
    jmp attackGoesOn
UhcTargetLockAttackHook ENDP

; Replaces cmp dword ptr [esi+34h],1 / mov bl,al (6 bytes) at 0x48A5CD, after the range question (vtable +CCh of the
; unit, with the attack's range [esi+24h]); the jmp at 0x48A7C7 lands on its head. AL = in range, ESI = the unit
; action, EDI = the target unit or 0. The update keeps the answer in BL and goes on at 0x48A5D3, which reads nothing
; but the flags of the compare; EAX, ECX and EDX are loaded again before they are read (0x48A5D5..0x48A5E7). For a "no",
; UhcTargetLockRange decides: 1 = BL says in range, 2 = the attack ends through the stock setState(0) at 0x48BFC7,
; which leaves with the update's own frame, as at its other uses; else stock.
UhcTargetLockRangeHook PROC
    TRACE_ONCE "attackTargetLock (0x48A5CD)"
    mov bl, al
    test al, al
    jne stock
    cmp g_uhcTargetLockOn, 0
    je stock
    push edi
    push esi
    call UhcTargetLockRange             ; EAX = 0, 1 or 2
    cmp eax, 2
    je drop
    mov bl, al
stock:
    cmp dword ptr [esi+34h], 1
    jmp afterRange
drop:
    jmp dropAttack
UhcTargetLockRangeHook ENDP

END
