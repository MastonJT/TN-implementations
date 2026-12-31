; perfHomeCitySpeed (src/features/homecityspeed.cpp). Nothing is relocated: the hook runs the compare it replaced itself and
; leaves through an explicit jmp to the verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcHomeCityClock PROTO STDCALL now:DWORD

.data
clockBody       dd 00405F6Ch    ; mov edi,eax, then the je on the compare's flags

.code

; The clock update 0x405F17 at 0x405F65, just after its only timeGetTime: EAX = the time, ESI = the game, EBX = 0. ECX and EDX
; hold nothing the code reads again.
UhcHomeCityClockHook PROC
    TRACE_ONCE "perfHomeCitySpeed clock (0x405F65)"
    push eax
    call UhcHomeCityClock
    cmp byte ptr [esi + 184h], 1        ; the replaced instruction
    jmp clockBody
UhcHomeCityClockHook ENDP

END
