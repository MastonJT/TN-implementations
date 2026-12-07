; The civ a rollover is built for (src/rolloverciv.cpp): the calls of the three builders that take a home city (the
; card rollover, the card tree rollover, the home city tech rollover). Each call is pointed at a thunk that tells the
; DLL which home city the rollover is for, runs the stock builder with the caller's arguments where they are, and
; gives the DLL back its state before it returns to the caller. civSpecificTechText and perCivEffects read that civ.
.686
.model flat, c
option casemap :none

include common.inc

UhcRolloverCivEnter PROTO STDCALL returnAddress:DWORD, homeCity:DWORD
UhcRolloverCivLeave PROTO STDCALL

.data
cardRollover     dd 007103CEh   ; FUN_007103CE, cdecl(out, hc, tech, ...)
cardTreeRollover dd 00710991h   ; FUN_00710991, cdecl(out, hc, tech, a4, a5, list)
hcTechRollover   dd 00710239h   ; FUN_00710239, cdecl(out, hc, tech, list, a5, a6)

.code

; On entry [esp] is the caller's return address, [esp+4] the first argument, [esp+8] the home city. Enter keeps the
; return address on the DLL's own stack, which lets the thunk drop it: the builder then finds its arguments where the
; caller put them, below the thunk's own return address. The three builders are cdecl (the caller pops the
; arguments) and read neither ECX nor EDX on entry. Leave returns the saved return address in EAX; the builder's
; result goes back to EAX by the xchg, and ret goes to the caller. EBX, ESI, EDI and EBP are kept by the builder and
; by both calls.
ROLLOVERCIV_THUNK MACRO name:REQ, target:REQ, text:REQ
name PROC
    TRACE_ONCE text
    push dword ptr [esp+8]          ; the home city
    push dword ptr [esp+4]          ; the return address, [esp] + one push
    call UhcRolloverCivEnter
    add esp, 4                      ; drop the return address: the arguments are now at [esp]
    call target
    push eax                        ; the builder's result
    call UhcRolloverCivLeave        ; EAX = the caller's return address
    xchg eax, dword ptr [esp]       ; the result in EAX, the return address on the stack
    ret
name ENDP
ENDM

ROLLOVERCIV_THUNK UhcRolloverCivCard, cardRollover, "rollover civ: card rollover (0x7103CE)"
ROLLOVERCIV_THUNK UhcRolloverCivCardTree, cardTreeRollover, "rollover civ: card tree (0x710991)"
ROLLOVERCIV_THUNK UhcRolloverCivHcTech, hcTechRollover, "rollover civ: home city tech (0x710239)"

END
