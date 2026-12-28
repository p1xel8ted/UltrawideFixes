; Win64 mock UCanvasPanelSlot::SetAnchors(slot, anchors).
; The owner reads the displacement of the store at byte 31.
.code
MockSetter PROC
    movups xmm0, [rdx]
    db 25 dup (90h)
    movups [rcx+48h], xmm0
    inc dword ptr [rcx+58h]
    mov rax, [rcx+68h]
    test rax, rax
    jz done
    movups [rax+80h], xmm0
done:
    ret
MockSetter ENDP
END
