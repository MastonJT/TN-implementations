; Hooks for ageUpTitles (src/features/ageuptitles.cpp): the texts of the title lines of the three age-up windows. Each
; one replaces the target of a stock call of 0x58EA52, thiscall(BString* out, string ID), ret 4, which makes `out` the
; string's text and returns it. ECX = out, [esp+4] = the string ID; the dialog is in EBX (European) or ESI (Asian,
; native). EAX, ECX and EDX are the stock call's own to change; the C++ side keeps the rest.
.686
.model flat, c
option casemap :none

include common.inc

UhcAgeUpTitle PROTO STDCALL textOut:DWORD, stringId:DWORD, dialog:DWORD, line:DWORD

.code

; 0x81A3B6 in FUN_0081A2B8, the European window: the title of an age-up or of a revolution ([dialog+144h]).
UhcAgeUpTitleEuropeanHook PROC
    TRACE_ONCE "ageUpTitles European window (0x81A3B6)"
    mov eax, [esp+4]
    invoke UhcAgeUpTitle, ecx, eax, ebx, 0
    ret 4
UhcAgeUpTitleEuropeanHook ENDP

; 0x818171 in FUN_0081807A, the Asian window: the first line.
UhcAgeUpTitleAsianHook PROC
    TRACE_ONCE "ageUpTitles Asian window (0x818171)"
    mov eax, [esp+4]
    invoke UhcAgeUpTitle, ecx, eax, esi, 1
    ret 4
UhcAgeUpTitleAsianHook ENDP

; 0x81ACE6 in FUN_0081ABFC, the native window: the first line.
UhcAgeUpTitleNativeHook PROC
    TRACE_ONCE "ageUpTitles native window (0x81ACE6)"
    mov eax, [esp+4]
    invoke UhcAgeUpTitle, ecx, eax, esi, 1
    ret 4
UhcAgeUpTitleNativeHook ENDP

; 0x8181BE (Asian window) and 0x81AD33 (native window): the second line.
UhcAgeUpTitleSecondHook PROC
    TRACE_ONCE "ageUpTitles second line (0x8181BE, 0x81AD33)"
    mov eax, [esp+4]
    invoke UhcAgeUpTitle, ecx, eax, esi, 2
    ret 4
UhcAgeUpTitleSecondHook ENDP

END
