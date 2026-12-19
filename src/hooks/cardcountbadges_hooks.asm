; cardCountBadges (src/features/cardcountbadges.cpp). The three hooks stand where a card's "x2" picture is loaded into ECX and
; put there the picture of the card's own number.
;   0x9A5328, the in-game home city panel (FUN_009A5205): mov ecx,[ebx+404h]. EAX = the card, more than one send left.
;   0x9A1E8B, the card lists (FUN_009A1DC9): cmp eax,2 / jne 9A1F16h. EAX = the card's <maxcount>, not negative.
;   0x99FC72, the deck's rows in "Build a Deck": cmp eax,2 / jne 99FCFDh. EAX as in the card lists.
; EAX, ECX and EDX are free at the three: the stock code after them loads each before it reads it.
.686
.model flat, c
option casemap :none

include common.inc

UhcCardBadge PROTO STDCALL count:DWORD, stock:DWORD

.const
panelContinue DWORD 009A532Eh
listContinue  DWORD 009A1E9Ah
listNoBadge   DWORD 009A1F16h
deckContinue  DWORD 0099FC81h
deckNoBadge   DWORD 0099FCFDh

.code

UhcCardBadgePanelHook PROC
    TRACE_ONCE "cardCountBadges panel (0x9A5328)"
    mov ecx, [ebx+404h]          ; the x2 picture
    mov eax, [eax+20h]           ; the sends left
    push ecx
    push eax
    call UhcCardBadge
    mov ecx, eax
    jmp panelContinue
UhcCardBadgePanelHook ENDP

UhcCardBadgeListHook PROC
    TRACE_ONCE "cardCountBadges card list (0x9A1E8B)"
    cmp eax, 2
    jl noBadge
    mov ecx, [ebx+1E8h]          ; the x2 picture
    push ecx
    push eax
    call UhcCardBadge
    mov ecx, eax
    jmp listContinue
noBadge:
    jmp listNoBadge
UhcCardBadgeListHook ENDP

UhcCardBadgeDeckHook PROC
    TRACE_ONCE "cardCountBadges deck rows (0x99FC72)"
    cmp eax, 2
    jl noBadge
    mov ecx, [ebx+43Ch]          ; the x2 picture
    push ecx
    push eax
    call UhcCardBadge
    mov ecx, eax
    jmp deckContinue
noBadge:
    jmp deckNoBadge
UhcCardBadgeDeckHook ENDP

END
