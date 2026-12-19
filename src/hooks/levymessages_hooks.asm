; Hooks for levyMessages (src/features/levymessages.cpp): the TextOutput effect, the "has been researched" test of a
; tech's activation, and the end of a called levy.
.686
.model flat, c
option casemap :none

include common.inc

UhcLevyTextMuted       PROTO STDCALL player:DWORD, tech:DWORD
UhcLevyResearchedMuted PROTO STDCALL status:DWORD
UhcLevyDone            PROTO STDCALL player:DWORD, command:DWORD, unit:DWORD

.data
textNext dd 007FBC92h    ; sub esp,8

.code

; Replaces mov eax,[0C66234h] (5 bytes) at 0x7FBC8D, the head of the TextOutput effect's apply: thiscall(effect,
; player, tech ID, a, b), ret 10h.
UhcLevyTextHook PROC
    TRACE_ONCE "levyMessages text effect (0x7FBC8D)"
    push ecx
    mov eax, [esp+8]            ; the player
    mov edx, [esp+0Ch]          ; the tech ID
    invoke UhcLevyTextMuted, eax, edx
    pop ecx
    test al, al
    jne muted
    mov eax, dword ptr ds:[0C66234h]
    jmp textNext
muted:
    ret 10h
UhcLevyTextHook ENDP

; Replaces the target of the call at 0x94D120 (0x44D863: thiscall(tech status, flag 37h), ret 4).
UhcLevyResearchedHook PROC
    TRACE_ONCE "levyMessages researched line (0x94D120)"
    invoke UhcLevyResearchedMuted, ecx
    ret 4
UhcLevyResearchedHook ENDP

; Replaces the target of the call at 0x9D5743 (0x8D281F: thiscall(player, command, unit), ret 8).
UhcLevyDoneHook PROC
    TRACE_ONCE "levyMessages called levy (0x9D5743)"
    mov eax, [esp+4]            ; the command's index
    mov edx, [esp+8]            ; the building
    invoke UhcLevyDone, ecx, eax, edx
    ret 8
UhcLevyDoneHook ENDP

END
