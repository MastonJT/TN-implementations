; sliderArt (src/features/sliderart.cpp). The head of the slider family's attribute reader 0x5CDFCD, thiscall(slider, XML
; node), ret 4: push esi / push edi / mov edi,[esp+0Ch], re-executed here. On entry ECX = the slider and [esp+4] = the node;
; EAX and EDX are free (the stock code loads each before it reads it) and no flag is live.
.686
.model flat, c
option casemap :none

include common.inc

UhcSliderArt PROTO STDCALL slider:DWORD, node:DWORD

.const
sliderContinue DWORD 005CDFD3h

.code

UhcSliderArtHook PROC
    TRACE_ONCE "sliderArt (0x5CDFCD)"
    push ecx
    push DWORD PTR [esp+8]       ; the node
    push ecx
    call UhcSliderArt
    pop ecx
    push esi
    push edi
    mov edi, [esp+0Ch]
    jmp sliderContinue
UhcSliderArtHook ENDP

END
