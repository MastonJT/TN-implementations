; homeCityRename (src/features/homecityrename.cpp). Nothing is relocated: each hook runs the bytes it replaced itself and
; leaves through an explicit jmp to the verified continuation, or returns as the stock function does.
.686
.model flat, c
option casemap :none

include common.inc

UhcHcRenameMessage PROTO STDCALL dlg:DWORD, msgType:DWORD, gadget:DWORD, msgArg:DWORD
UhcHcRenameKey PROTO STDCALL dlg:DWORD, msgType:DWORD, keyEvent:DWORD
UhcHcRenameEnable PROTO STDCALL dlg:DWORD, enabled:DWORD

.data
messageBody     dd 009B50D7h    ; the message handler after sub esp,14h / push esi / mov esi,ecx
keyBody         dd 009B5B9Dh    ; the key handler after mov eax,[0C66244h]
enableBody      dd 009B550Dh    ; the enable after push ecx / push ebx / push ebp / push esi / mov ebp,ecx

.code

; UISkirmHCOptionsDlg's message handler 0x9B50D1, bool thiscall(ECX = the dialog, [esp+4] type, [esp+8] gadget,
; [esp+0Ch] arg), ret 0Ch. The helper's result goes back to the caller; -1 runs the stock handler unchanged.
UhcHcRenameMessageHook PROC
    TRACE_ONCE "homeCityRename options message (0x9B50D1)"
    push ecx
    push dword ptr [esp + 10h]  ; arg
    push dword ptr [esp + 10h]  ; gadget
    push dword ptr [esp + 10h]  ; type
    push ecx
    call UhcHcRenameMessage
    pop ecx
    cmp eax, -1
    jne handled
    sub esp, 14h                ; the replaced head
    push esi
    mov esi, ecx
    jmp messageBody
handled:
    ret 0Ch
UhcHcRenameMessageHook ENDP

; Its key handler 0x9B5B98, bool thiscall(ECX = the dialog, [esp+4] type, [esp+8] event), ret 8. As above.
UhcHcRenameKeyHook PROC
    TRACE_ONCE "homeCityRename options key (0x9B5B98)"
    push ecx
    push dword ptr [esp + 0Ch]  ; event
    push dword ptr [esp + 0Ch]  ; type
    push ecx
    call UhcHcRenameKey
    pop ecx
    cmp eax, -1
    jne handled
    mov eax, dword ptr ds:[0C66244h]    ; the replaced head
    jmp keyBody
handled:
    ret 8
UhcHcRenameKeyHook ENDP

; Its enable 0x9B5507, thiscall(ECX = the dialog, [esp+4] bool), ret 4: the stock enable runs first, unchanged (it shows or
; hides Customize); then the helper loads the gadgets the first time, enables the Rename button as stock does Play, and
; sets the buttons out.
UhcHcRenameEnableHook PROC
    TRACE_ONCE "homeCityRename options enable (0x9B5507)"
    push ecx
    push dword ptr [esp + 8]    ; the bool
    call stockEnable            ; ret 4
    pop ecx
    pushad
    push dword ptr [esp + 24h]  ; the bool, above pushad and the return address
    push ecx
    call UhcHcRenameEnable
    popad
    ret 4
stockEnable:
    push ecx                    ; the replaced head
    push ebx
    push ebp
    push esi
    mov ebp, ecx
    jmp enableBody
UhcHcRenameEnableHook ENDP

END
