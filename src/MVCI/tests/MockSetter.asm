; Win64 mock UCanvasPanelSlot::SetAnchors(slot, anchors).
; The owner reads the displacement of the store at byte 31.
.code
MockSetter PROC
    movups xmm0, [rdx]
    db 25 dup (90h)
    movups [rcx+40h], xmm0
    inc dword ptr [rcx+50h]
    ret
MockSetter ENDP
END
