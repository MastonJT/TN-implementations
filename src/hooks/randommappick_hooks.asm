; randomMapPick (src/features/randommappick.cpp). The draw of a map from a set, the call of 0x4228DF at 0x833BA6 (ECX =
; the generator, [esp] = stream, 0, count-1; EDI = the set's list of names, the mask of FUN_00833AC4 at [esp+30h] before
; the call), calls this hook instead. The helper makes the draw; the hook returns as the stock `ret 0Ch` does, with the
; place in EAX. The caller reloads ECX, EDX, EBX and EBP after the call.
.686
.model flat, c
option casemap :none

include common.inc

UhcRandomMapPick PROTO STDCALL rng:DWORD, stream:DWORD, names:DWORD, fits:DWORD, last:DWORD
UhcRandomMapHostLaunch PROTO STDCALL session:DWORD

.data
launchNext dd 00A2AF5Eh    ; mov [esi+0D0h],eax, then the message's constructor

.code

UhcRandomMapPickHook PROC
    TRACE_ONCE "randomMapPick map draw (0x833BA6)"
    mov eax, [esp+0Ch]           ; count - 1
    mov edx, [esp+34h]           ; the mask
    push eax
    push edx
    push edi
    mov eax, [esp+10h]           ; the stream, [esp+4] before the three pushes
    push eax
    push ecx
    call UhcRandomMapPick
    ret 0Ch
UhcRandomMapPickHook ENDP

; In 0xA2AEBF, the host's launch, once every test has passed and before it builds the message with all the settings
; (push 14h / lea ecx,[esp+30h], replaced here). ESI = the session; EAX is stored by the next instruction.
UhcRandomMapHostLaunchHook PROC
    TRACE_ONCE "randomMapPick host launch (0xA2AF58)"
    pushad
    push esi
    call UhcRandomMapHostLaunch
    popad
    push 14h
    lea ecx, [esp+30h]
    jmp launchNext
UhcRandomMapHostLaunchHook ENDP

END
