; Hook for noCorpseDopples. Entered through a jmp written over the stock code; leaves through an
; explicit jmp to a verified continuation (docs/engine-symbols.md, "Dopples").
.686
.model flat, c
option casemap :none

include common.inc

EXTERNDEF g_uhcNoCorpseDoppleType:SDWORD   ; marker unittype ID, set on each database load; -1 before
EXTERNDEF g_uhcNoCorpseDoppleLog:SDWORD    ; 1 with "noCorpseDopples ... log"

UhcNoCorpseDoppleLog PROTO STDCALL unit:DWORD, player:DWORD
UhcNoCorpseFogHidden PROTO STDCALL unit:DWORD
UhcNoCorpseFogMarked PROTO STDCALL protoPtr:DWORD

.data
protoIsType     dd 0044D7FAh    ; bool thiscall(proto, int unitTypeId): proto IDs and abstract types
doppleCreate    dd 00495355h    ; mov edx,[esi+10h] / push eax / ... / call 4DB3D0h (create the dopples)
noDopple        dd 00486A30h    ; the stock exit when no dopple is made: on to the next player
fogRules        dd 0055F5BBh    ; mov edi,1 / shl edi,cl / mov ebx,eax / ...: the fog rules
fogFalse        dd 0055F6DDh    ; pop edi / pop esi / xor al,al / pop ebx / ret 4
flagsFogTest    dd 00486B57h    ; mov ecx,[edi+50h] / mov dl,[ecx+1] / and edx,1 / ...
flagsDoppleTest dd 00486B6Ah    ; push 55h / ...: the DoppleOnlyWhenDead test
flagsKeepNone   dd 00486BF6h    ; mov byte ptr [esp+38h],0: not kept under the fog

.code

; Replaces 0x49534D..0x495354 (mov eax,[esp+2Ch] / mov ecx,[esp+54h]) in FUN_0048679A, the unit
; visibility update, where unit ESI has left the view of player EBX (EBP = 1 << EBX, EDI = that
; player) and has passed the stock dopple tests. The frame is the stock one: [esp+2Ch] is the new
; visibility mask and [esp+54h] the forced argument, both passed on to 0x4DB3D0. EAX, ECX, EDX
; and the flags are dead here and at 0x486A30. A unit whose proto is of the marker type and that
; is not alive skips the creation; any other unit, and gaia (for whom 0x4DB3D0 makes nothing),
; runs the stock code.
UhcNoCorpseDoppleHook PROC
    TRACE_ONCE "noCorpseDopples (0x49534D)"
    cmp g_uhcNoCorpseDoppleType, 0
    jl stock
    test ebx, ebx                   ; player 0 (gaia)
    je stock
    mov ecx, dword ptr [esi+5Ch]    ; proto
    test ecx, ecx
    je stock
    push g_uhcNoCorpseDoppleType
    call protoIsType
    test al, al
    je stock
    mov eax, dword ptr [esi]        ; unit vtable
    mov ecx, esi
    call dword ptr [eax+0A4h]       ; isAlive, called as the stock code does at 0x4868FA
    test al, al
    jne stock
    cmp g_uhcNoCorpseDoppleLog, 0
    je skip
    pushad
    push ebx
    push esi
    call UhcNoCorpseDoppleLog
    popad
skip:
    jmp noDopple
stock:
    mov eax, dword ptr [esp+2Ch]    ; stolen 0x49534D
    mov ecx, dword ptr [esp+54h]    ; stolen 0x495351
    jmp doppleCreate
UhcNoCorpseDoppleHook ENDP

; Replaces 0x55F5B2..0x55F5BA (cmp ecx,20h / jge 55F6DDh), the entry of the fog rules of
; FUN_0048A9EF (bool thiscall(unit, player), "visible or remembered under fog"). It is entered
; only from 0x48AA1C, when unit ESI is not in player ECX's view right now (ECX in 0..31, checked
; at 0x48AA00, so the stolen cmp/jge never jumps). EAX = the unit's visibility record [unit+B4h],
; EDX = 1 << player; the rules read EAX, ECX and ESI. A unit whose proto is of the marker type and
; that is not alive returns false at once, through the stock exit 0x55F6DD (pop edi/esi, al = 0,
; pop ebx, ret 4): the VisibleUnderFog, VisibleUnderFogIfGaia, VisibleUnderFogOnlyAfterSeen and
; Doppled rules do not keep it under the fog. Any other unit runs the stock rules.
UhcNoCorpseFogHook PROC
    TRACE_ONCE "noCorpseDopples fog (0x55F5B2)"
    cmp g_uhcNoCorpseDoppleType, 0
    jl fogStock
    push eax
    push ecx
    push edx
    push esi
    call UhcNoCorpseFogHidden       ; stdcall(unit): nonzero for a dead unit of the marker type
    test eax, eax
    pop edx
    pop ecx
    pop eax
    jne fogHidden
fogStock:
    jmp fogRules
fogHidden:
    jmp fogFalse
UhcNoCorpseFogHook ENDP

; Replaces 0x486B51..0x486B56 (cmp dword [edi+54h],8 / jbe 486B6Ah) in FUN_00486B1A, the
; visibility computation (thiscall(proto, ...), ret 38h; EDI = the proto). Its unit caller, the
; visibility update FUN_0048679A (return address 0x48691E), passes the stock isAlive result as
; argument 3, the byte [esp+38h] here, and the unit's "seen by" mask &[[unit+B4h]+B4h] as argument
; 8, [esp+4Ch] here. From here to 0x486BF6 the stock code turns argument 3 into "kept under the
; fog": 1 for VisibleUnderFog, a live gaia DoppleOnlyWhenDead unit or a gaia VisibleUnderFogIfGaia
; unit, else 0 (0x486BF6). Later each VisibleUnderFogOnlyAfterSeen test (0x486D59, 0x486DBC,
; 0x49329C) keeps the unit for a player whose bit is in that mask, and reads no mask when the
; argument is 0 (0x493345, 0x4933AC, 0x67DAB9), as for the dopples' caller 0x4A9D7F. For a dead
; unit whose proto is of the marker type the hook zeroes argument 8 and goes to 0x486BF6: the unit
; is kept by no flag and is seen only where a player sees it. Dopples and every other unit run the
; stock tests. EAX, ECX and EDX are kept.
UhcNoCorpseFogFlagsHook PROC
    TRACE_ONCE "noCorpseDopples fog flags (0x486B51)"
    cmp g_uhcNoCorpseDoppleType, 0
    jl flagsStock
    cmp dword ptr [esp+2Ch], 0048691Eh  ; called by the unit visibility update
    jne flagsStock
    cmp byte ptr [esp+38h], 0       ; alive
    jne flagsStock
    push eax
    push ecx
    push edx
    push edi
    call UhcNoCorpseFogMarked       ; stdcall(proto): nonzero for a proto of the marker type
    test eax, eax
    pop edx
    pop ecx
    pop eax
    je flagsStock
    mov dword ptr [esp+4Ch], 0      ; no "seen by" mask: VisibleUnderFogOnlyAfterSeen keeps nothing
    jmp flagsKeepNone               ; 0x486BF6: mov byte [esp+38h],0
flagsStock:
    cmp dword ptr [edi+54h], 8      ; stolen 0x486B51
    jbe flagsNoFog
    jmp flagsFogTest                ; 0x486B57: the VisibleUnderFog bit
flagsNoFog:
    jmp flagsDoppleTest             ; 0x486B6A: DoppleOnlyWhenDead
UhcNoCorpseFogFlagsHook ENDP

END
