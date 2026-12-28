; Hooks for groupKeepsPace (docs/engine-symbols.md, "Snare and group movement"). Each is entered through a jmp
; written over the stock code and leaves through an explicit jmp to a verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcGroupKeepsPace PROTO STDCALL grp:DWORD
UhcGroupNearSlots PROTO STDCALL grp:DWORD
UhcGroupSoonAttacks PROTO STDCALL unit:DWORD
EXTERN g_groupAheadFactor:REAL4
EXTERN g_groupHold:REAL4

.data
waitNext    dd 004FAAB5h    ; mov ecx,esi / call 4FAADFh: the pace eases toward [group+80h]
aheadNext   dd 006A9DB5h    ; mov ebx,[0C66234h]
assignSlots dd 004FB634h    ; FUN_004FB634(ECX = group): hands every member a slot
holdNext    dd 009DF305h    ; push edi / lea ecx,[ebx+0B0h]: FUN_009DF2FD after its first four instructions
placedNext  dd 004F961Bh    ; the group's update goes on: are the slots to be handed out?
workNext    dd 00943E48h    ; push 6 / mov ecx,esi / call 4F8493h: a flag of the order, then the distance against [esp+20h]

.code

; Replaces 0x4FAAA5..0x4FAAB4 in FUN_004FAA5D: a member is behind its slot, so [group+80h] = [esp+4] * 0.8333. ESI =
; group; [group+80h] holds the full pace already (0x4FAA89). EAX, ECX, EDX and the flags are dead at 0x4FAAB5.
UhcGroupWaitPaceHook PROC
    TRACE_ONCE "groupKeepsPace (0x4FAAA5)"
    push esi
    call UhcGroupKeepsPace
    test al, al
    jne full
    fld dword ptr [esp+4]           ; stolen 0x4FAAA5
    fmul dword ptr ds:[0BA0BD4h]    ; stolen 0x4FAAA9: 0.8333
    fstp dword ptr [esi+80h]        ; stolen 0x4FAAAF
full:
    jmp waitNext
UhcGroupWaitPaceHook ENDP

; Replaces 0x6A9DAF..0x6A9DB4 (fmul [0C29E30h] = 0.6) in the member step FUN_004FA03B: ST0 = the group's pace, for a
; member that waits for its slot to reach it. ESI = group, EBP = member. EBX is loaded next; EAX, ECX, EDX are dead.
UhcGroupAheadPaceHook PROC
    TRACE_ONCE "groupKeepsPace (0x6A9DAF)"
    push esi
    call UhcGroupKeepsPace          ; leaves ST0 alone (integer code only)
    test al, al
    jne listed
    fmul dword ptr ds:[0C29E30h]    ; stolen 0x6A9DAF: 0.6
    jmp aheadNext
listed:
    fmul g_groupAheadFactor
    jmp aheadNext
UhcGroupAheadPaceHook ENDP

; Called at 0x4FB50F in the group's update (0x4F925A) instead of FUN_004FB634, its only call. ECX = ESI = group; the
; callee's result is not read, and EAX, ECX, EDX are loaded again after it.
UhcGroupAssignHook PROC
    call assignSlots
    TRACE_ONCE "groupKeepsPace (0x4FB50F)"
    push esi
    call UhcGroupNearSlots
    ret
UhcGroupAssignHook ENDP

; Replaces 0x4FBBED (jmp 4F961Bh), right after the slots were put in place for the group's new spot and direction.
; ESI = group; EAX, ECX, EDX and the flags are dead at 0x4F961B.
UhcGroupPlacedHook PROC
    TRACE_ONCE "groupKeepsPace (0x4FBBED)"
    push esi
    call UhcGroupNearSlots
    jmp placedNext
UhcGroupPlacedHook ENDP

; The head of FUN_009DF2FD(ECX = group, member ID, seconds), ret 8: a member stands still so another one passes. Its
; three callers all ask for 0.5 s.
UhcGroupHoldHook PROC
    push ecx
    push ecx
    call UhcGroupKeepsPace
    pop ecx
    TRACE_ONCE "groupKeepsPace (0x9DF2FD)"
    test al, al
    je go
    mov eax, dword ptr g_groupHold
    mov [esp+8], eax                ; the seconds
go: push ebx                        ; stolen 0x9DF2FD
    push edi                        ; stolen 0x9DF2FE
    mov edi, [esp+0Ch]              ; stolen 0x9DF2FF: the member's ID
    mov ebx, ecx                    ; stolen 0x9DF303
    jmp holdNext
UhcGroupHoldHook ENDP

; Replaces 0x943E3A..0x943E47 in the update of an order on a target (FUN_00943ACD): EDI = a member of AbstractArtillery that
; walks there with its group; [esp+20h] holds its range + 2.0, and stock puts its range - 0.1 there. EAX, ECX, EDX and the
; flags are dead at 0x943E48, and the FPU stack is empty.
UhcGroupStartsWorkHook PROC
    TRACE_ONCE "groupKeepsPace (0x943E3A)"
    push edi
    call UhcGroupSoonAttacks
    test al, al
    jne soon
    fld dword ptr [esp+18h]         ; stolen 0x943E3A: its range
    fsub dword ptr ds:[0B856C8h]    ; stolen 0x943E3E: 0.1
    fstp dword ptr [esp+20h]        ; stolen 0x943E44
soon:
    jmp workNext
UhcGroupStartsWorkHook ENDP

END
