; Hooks for researchInAllSelected (src/features/researchinallselected.cpp): the two handlers behind the panel's
; buttons, researchByID and commandResearch.
.686
.model flat, c
option casemap :none

include common.inc

UhcResearchInAll PROTO STDCALL tech:DWORD, unit:DWORD, player:DWORD, caller:DWORD
UhcCommandInAll  PROTO STDCALL command:DWORD, unit:DWORD
UhcResearchInParallel PROTO STDCALL status:DWORD

.data
researchNext dd 007DF3FEh   ; test eax,eax
commandNext  dd 007DB938h   ; test ecx,ecx
markNext     dd 0094C4AAh   ; jbe 94C4BAh, on the flags of the compare
progressNext dd 0094C28Dh   ; jbe 94C2A5h, the same

.code

; The stock researchByID: cdecl(tech, unit, player, sound). Re-executes the replaced mov eax,[0C66234h].
UhcResearchByIdStock PROC
    mov eax, dword ptr ds:[0C66234h]
    jmp researchNext
UhcResearchByIdStock ENDP

commandStock PROC
    mov ecx, dword ptr ds:[0C66234h]
    jmp commandNext
commandStock ENDP

; Replaces the head of 0x7DF3F9 (5 bytes). The stock code may change its own copy of the arguments, so it gets one.
UhcResearchByIdHook PROC
    TRACE_ONCE "researchInAllSelected tech order (0x7DF3F9)"
    push [esp+10h]              ; sound
    push [esp+10h]              ; player
    push [esp+10h]              ; unit
    push [esp+10h]              ; tech
    call UhcResearchByIdStock
    add esp, 10h
    mov eax, [esp]              ; the caller
    mov ecx, [esp+4]
    mov edx, [esp+8]
    push eax
    push [esp+10h]              ; player
    push edx
    push ecx
    call UhcResearchInAll
    ret
UhcResearchByIdHook ENDP

; Replaces the head of 0x7DB932 (6 bytes): cdecl(command, unit).
UhcCommandResearchHook PROC
    TRACE_ONCE "researchInAllSelected command order (0x7DB932)"
    push [esp+8]                ; unit
    push [esp+8]                ; command
    call commandStock
    add esp, 8
    mov eax, [esp+4]
    mov edx, [esp+8]
    invoke UhcCommandInAll, eax, edx
    ret
UhcCommandResearchHook ENDP

; Replaces push ecx / cmp dword ptr [ecx+8],0Dh (5 bytes) at 0x94C4A5: thiscall(tech status, byte on), ret 4.
UhcResearchingMarkHook PROC
    TRACE_ONCE "researchInAllSelected researching mark (0x94C4A5)"
    cmp byte ptr [esp+4], 0     ; clearing is stock's
    je stock
    push ecx
    invoke UhcResearchInParallel, ecx
    pop ecx
    test al, al
    je stock
    ret 4
stock:
    push ecx
    cmp dword ptr [ecx+8], 0Dh
    jmp markNext
UhcResearchingMarkHook ENDP

; Replaces push ecx / push esi / mov esi,ecx / cmp dword ptr [esi+8],0Dh (8 bytes) at 0x94C285: thiscall(tech
; status, float progress), ret 4; false when nothing was set. Runs at every update of a research.
UhcResearchProgressHook PROC
    cmp dword ptr [esp+4], 0    ; 0.0 clears it: stock's
    je stock
    push ecx
    invoke UhcResearchInParallel, ecx
    pop ecx
    test al, al
    je stock
    mov byte ptr [ecx+20h], 0   ; also drops the progress a game saved without the key holds
    xor al, al
    ret 4
stock:
    push ecx
    push esi
    mov esi, ecx
    cmp dword ptr [esi+8], 0Dh
    jmp progressNext
UhcResearchProgressHook ENDP

END
