; Both original getters only modify RAX and flags. Optimized game callers
; retain values in volatile registers across these calls.
EXTERN ReadSlotWidth:PROC
EXTERN ReadSlotHeight:PROC
.code
SlotGetter MACRO entryName, getter
entryName PROC FRAME
    sub rsp, 0B8h
    .allocstack 0B8h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    mov [rsp+40h], r10
    mov [rsp+48h], r11
    movaps [rsp+50h], xmm0
    movaps [rsp+60h], xmm1
    movaps [rsp+70h], xmm2
    movaps [rsp+80h], xmm3
    movaps [rsp+90h], xmm4
    movaps [rsp+0A0h], xmm5
    call getter
    movaps xmm5, [rsp+0A0h]
    movaps xmm4, [rsp+90h]
    movaps xmm3, [rsp+80h]
    movaps xmm2, [rsp+70h]
    movaps xmm1, [rsp+60h]
    movaps xmm0, [rsp+50h]
    mov r11, [rsp+48h]
    mov r10, [rsp+40h]
    mov r9, [rsp+38h]
    mov r8, [rsp+30h]
    mov rdx, [rsp+28h]
    mov rcx, [rsp+20h]
    add rsp, 0B8h
    ret
entryName ENDP
ENDM
SlotGetter SlotWidthHook, ReadSlotWidth
SlotGetter SlotHeightHook, ReadSlotHeight
END
