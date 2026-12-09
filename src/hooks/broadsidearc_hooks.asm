; The hooks of broadsideArc and broadsideBothSides (features/broadsidearc.cpp), in FUN_004C1290, the broadside fire
; step. Each is entered through a jmp written over stock code and leaves through an explicit jmp to a verified
; continuation. The frame is the side loop's (EBP pushed at 0x4C1360): ESI = the unit action, EDI = the slot,
; EBX = the target unit, [esp+13h] = the "every slot of the side fired" byte.
.686
.model flat, c
option casemap :none

include common.inc

UhcBroadsideArcAllows PROTO STDCALL :DWORD, :DWORD, :DWORD, :DWORD
UhcBroadsideOtherSide PROTO STDCALL :DWORD, :DWORD
UhcBroadsideVolleyTimed PROTO STDCALL :DWORD

.data
arcFire         dd 004CE9EBh    ; lea ecx,[esp+24h]: the shot's effect, then the launch
arcNextSlot     dd 004C138Dh    ; mov ebp,1 / add edi,ebp: the next slot (the stock target of the je)
arcHoldSlot     dd 004C1388h    ; mov byte ptr [esp+13h],0: the slot is not fired, the next volley waits
bothVolley      dd 004CEF3Dh    ; every slot fired: the next volley is timed (the stock target of the je)
bothReturn      dd 004C13A6h    ; pop edi / pop ebx / pop esi / add esp,38h / ret

.code

; Replaces test al,al / je 4C138Dh (8 bytes) at 0x4CE9E3, the result of the muzzle lookup 0x4A98C2 of slot EDI, whose
; world position it wrote at [esp+18h]. A failed lookup goes to the next slot as stock does; otherwise
; UhcBroadsideArcAllows decides: fire (0x4CE9EB, which reloads ECX, EDX and EAX before it reads them) or hold (0x4C1388:
; the slot stays due and the side's next volley waits for it). No x87 value is live here.
UhcBroadsideArcHook PROC
    TRACE_ONCE "broadsideArc (0x4CE9E3)"
    test al, al
    jz arcLookupFailed
    lea eax, [esp+18h]
    push eax                            ; the muzzle's world position
    push ebx                            ; the target
    push edi                            ; the slot
    push esi                            ; the unit action
    call UhcBroadsideArcAllows          ; EAX = 1 fire, 0 hold; EBX, ESI, EDI, EBP kept
    test eax, eax
    jz arcHold
    jmp arcFire
arcHold:
    jmp arcHoldSlot
arcLookupFailed:
    jmp arcNextSlot
UhcBroadsideArcHook ENDP

; Replaces cmp byte ptr [esp+13h],1 / pop ebp / je 4CEF3Dh (12 bytes) at 0x4C139A, the end of the side's loop (also
; reached from 0x4DBA31 when no launch object could be made). UhcBroadsideOtherSide fires the other side's due slots;
; then the byte is tested and EBP popped as stock. When every slot fired, UhcBroadsideVolleyTimed times the next volley
; itself if both sides fired (0x4CEE48, then each delay stretched) and the step is left as 0x4CEF66 leaves it; otherwise
; the stock timing runs (0x4CEF3D, which also handles an ability's volley).
UhcBroadsideBothHook PROC
    TRACE_ONCE "broadsideBothSides (0x4C139A)"
    push ebx                            ; the main target
    push esi                            ; the unit action
    call UhcBroadsideOtherSide          ; EBX, ESI, EDI, EBP kept
    cmp byte ptr [esp+13h], 1
    pop ebp
    jne bothLeave
    push esi                            ; the unit action
    call UhcBroadsideVolleyTimed        ; EAX = 1 timed here, 0 stock; EBX, ESI, EDI, EBP kept
    test eax, eax
    jnz bothLeave
    jmp bothVolley
bothLeave:
    jmp bothReturn
UhcBroadsideBothHook ENDP

END
