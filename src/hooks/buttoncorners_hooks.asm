; Button corner texts (buttoncorners.h: showButtonHotkeys, researchLimit): the three command panels' per-button
; points (each right after the button's click command is set on it, EDI the button gadget) and nothing else.
; Each hook re-executes the instruction it replaces and leaves through an explicit jmp to the verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcCornerButton PROTO STDCALL gadget:DWORD, click:DWORD, id:DWORD

.data
cmdNext    dd 004625DAh    ; push edx / mov ecx,edi / call 4C555Dh (the shift-click command)
nativeNext dd 009AE084h    ; push ecx / mov ecx,edi / call 4C555Dh
routeNext  dd 009B7EC6h    ; push eax / mov ecx,edi / call 4C555Dh

.code

; 0x4625D3 in the command panel refresh FUN_0046188E (normal and minimised UI): lea edx,[esp+3C0h] (7 B). The click
; command is at [esp+1C0h], EDI the button; [esp+2Ch] the button's ID (a tech button's: its tech ID | 20000000h,
; written at 0x46230D after its rollover, enabled or not).
UhcCornerCmdHook PROC
    TRACE_ONCE "button corners command panel (0x4625D3)"
    pushad
    push dword ptr [esp+20h+2Ch]
    lea eax, [esp+20h+4+1C0h]
    push eax
    push edi
    call UhcCornerButton
    popad
    lea edx, [esp+3C0h]
    jmp cmdNext
UhcCornerCmdHook ENDP

; 0x9AE07D in the native command panel FUN_009ACAF4 (a trading post on a native socket): lea ecx,[esp+348h] (7 B).
; The click command is at [esp+148h], EDI the button.
UhcCornerNativeHook PROC
    TRACE_ONCE "button corners native panel (0x9AE07D)"
    pushad
    push 0
    lea eax, [esp+20h+4+148h]
    push eax
    push edi
    call UhcCornerButton
    popad
    lea ecx, [esp+348h]
    jmp nativeNext
UhcCornerNativeHook ENDP

; 0x9B7EBF in the trade route panel FUN_009B687E (a trading post on a trade route): lea eax,[esp+330h] (7 B). The
; click command is at [esp+130h], EDI the button.
UhcCornerRouteHook PROC
    TRACE_ONCE "button corners trade route panel (0x9B7EBF)"
    pushad
    push 0
    lea eax, [esp+20h+4+130h]
    push eax
    push edi
    call UhcCornerButton
    popad
    lea eax, [esp+330h]
    jmp routeNext
UhcCornerRouteHook ENDP

END
