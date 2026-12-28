IFNDEF RAX
.686
.xmm
.model flat, C
ENDIF
EXTERN XmmResult:QWORD
.code
Viewport PROC
    mov eax, 12345678h
    add eax, 11223344h
    ret
Viewport ENDP

TestWidth PROC
    mov eax, 10293847h
    ret
TestWidth ENDP

TestXmm PROC
    mov eax, 3F800000h       ; 1.0
    movd xmm0, eax
    mov eax, 42280000h       ; 42.0
    movd xmm1, eax
    unpcklps xmm0, xmm1
    movlps XmmResult, xmm0   ; hook here, then store both lanes
    ret
TestXmm ENDP
END
