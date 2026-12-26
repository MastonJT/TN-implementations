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
noRoomToast     dd 0            ; this refusal is the population's: shown as a toast
buildSendChat   dd 007D7DBAh    ; push eax: the stock message, a chat line to the player
buildTextShown  dd 007D7DC2h    ; the sound, after the stock message's call (its 4 arguments still on the stack)
gameObject      dd 00C66234h
toastStyle      equ 00C6657Ch   ; what the train's "no population room" passes (0x9EB0FB)
toastFormat     dw '%', 's', 0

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
    mov noRoomToast, 1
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

; Replaces mov ecx,[0C66234h] (6 bytes at 0x7D7DB4) before the refusal's message. EAX = the text, ESI = the player's
; ID, EBX = the game's vtable. The population's refusal shows the text for 2 s on the player's own screen, with
; the call of the "not enough resources" message, vtable +68h: cdecl(game, ms, style, format, ...).
UhcPopCapBuildToastHook PROC
    mov ecx, gameObject
    mov ecx, [ecx]
    cmp noRoomToast, 0
    jne toast
    jmp buildSendChat
toast:
    mov noRoomToast, 0
    cmp esi, [ecx+3C0h]             ; the local player
    jne shown
    TRACE_ONCE "popCapBuildMessage toast (0x7D7DB4)"
    push eax
    push OFFSET toastFormat
    push toastStyle
    push 2000
    push ecx
    call dword ptr [ebx+68h]
    add esp, 14h
shown:
    sub esp, 10h                    ; 0x7D7DCE takes the stock call's arguments off
    jmp buildTextShown
UhcPopCapBuildToastHook ENDP

END
