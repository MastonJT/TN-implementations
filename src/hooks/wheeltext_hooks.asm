; wheelScrollsText (src/features/wheeltext.cpp). 0x6D0C3E, the UI's case for a wheel step (reached only from 0x43AAED):
; mov ecx,[0C66244h], re-executed here. EDI = the event; EBX, ESI, EBP and EDI stay as they are, and EAX, ECX and EDX are free
; (the stock code loads each before it reads it). When the step moved a text, the hook leaves through 0x6D0C61, the stock exit
; of a step that had a reader (pop edi / esi / ebp, mov al,1, pop ebx, add esp,34h, ret 8).
.686
.model flat, c
option casemap :none

include common.inc

UhcWheelScrollsText PROTO STDCALL event:DWORD

.const
wheelContinue DWORD 006D0C44h
wheelHandled  DWORD 006D0C61h
uiGlobal      DWORD 00C66244h

.code

UhcWheelTextHook PROC
    TRACE_ONCE "wheelScrollsText (0x6D0C3E)"
    push edi
    call UhcWheelScrollsText
    test al, al
    jne handled
    mov ecx, uiGlobal
    mov ecx, [ecx]
    jmp wheelContinue
handled:
    jmp wheelHandled
UhcWheelTextHook ENDP

END
