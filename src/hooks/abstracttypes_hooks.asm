; Hook for customAbstractTypes (abstracttypes.cpp): the names of the types in the file. Entered through
; a jmp written over the stock code; leaves with the stock function's own return or through an explicit
; jmp to a verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcAbstractTypeName PROTO STDCALL :DWORD, :DWORD

.data
noNameRest    dd 0070494Dh    ; call 0x447719 / xor al,al / pop esi / ret 8

.code

; Replaces push 4EE2h at 0x704948, where FUN_0070420C (bool thiscall(game, int type, BString* out)) gives up:
; the type is on none of its compares. EAX = the type, ECX = ESI = out (emptied at the function's head).
; Named: returns 1 as the stock branches do. Not named: the stock end, which returns 0.
UhcAbstractTypeNameHook PROC
    TRACE_ONCE "customAbstractTypes names (0x704948)"
    push esi
    push eax
    call UhcAbstractTypeName
    test al, al
    jz notNamed
    mov al, 1
    pop esi
    ret 8
notNamed:
    mov ecx, esi
    push 4EE2h
    jmp noNameRest
UhcAbstractTypeNameHook ENDP

END
