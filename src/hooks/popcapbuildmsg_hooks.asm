; Hooks for popCapBuildMessage. Entered through jmps written over the stock code; leave through explicit
; jmps to verified continuations (docs/engine-symbols.md, "Build executor, the refusals").
.686
.model flat, c
option casemap :none

include common.inc

EXTERN g_uhcPopCapBuildString:DWORD     ; the string ID the key gives

.data
buildRefused    dd 007D7D50h    ; the refusal "You cannot build another %s."
buildPopFits    dd 007D7E8Fh    ; the placement check
buildTextPushed dd 007D7D77h    ; call 447719h: loads the string
refusalString   dd 4642h        ; 17986 cStringCannotBuildMore, the build limit's

.code

; Replaces jg 7D7D50h (6 bytes at 0x7D7E89) in the build command's executor FUN_007D79D6, after
; cmp esi,eax: ESI = population used plus the building's, EAX = the cap. No register changes.
UhcPopCapBuildTestHook PROC
    jg noRoom
    jmp buildPopFits
noRoom:
    TRACE_ONCE "popCapBuildMessage no room (0x7D7E89)"
    push eax
    mov eax, g_uhcPopCapBuildString
    mov refusalString, eax
    pop eax
    jmp buildRefused
UhcPopCapBuildTestHook ENDP

; Replaces push 4642h (5 bytes at 0x7D7D72) in that refusal, which the build limit reaches too: pushes the
; string of this refusal and goes back to the build limit's for the next one. ECX is live.
UhcPopCapBuildStringHook PROC
    push refusalString
    mov refusalString, 4642h
    jmp buildTextPushed
UhcPopCapBuildStringHook ENDP

END
