; matchPortraitFix (src/features/matchportrait.cpp). The chat line draws its picture at the texture's own size, read at
; 0x644B41 into [esp+10h] (height) and [esp+14h] (width). The avatars are 64 x 64; a civ's portrait may be larger. The
; hook replaces 0x644B6C `mov ecx,[esp+10h]` / `mov edx,[esp+14h]` (8 bytes, a jump target only at its first byte), caps
; both at 64 and goes on at 0x644B74, which reads neither EAX nor the flags before writing them.
.686
.model flat, c
option casemap :none

include common.inc

.data
chatPortraitBack dd 00644B74h

.code

UhcMatchPortraitSizeHook PROC
    TRACE_ONCE "matchPortraitFix chat picture size (0x644B6C)"
    mov ecx, [esp+10h]
    cmp ecx, 64
    jle heightOk
    mov ecx, 64
    mov [esp+10h], ecx
heightOk:
    mov edx, [esp+14h]
    cmp edx, 64
    jle widthOk
    mov edx, 64
    mov [esp+14h], edx
widthOk:
    jmp chatPortraitBack
UhcMatchPortraitSizeHook ENDP

END
