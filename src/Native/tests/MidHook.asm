IFNDEF RAX
.686
.model flat, C
ENDIF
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
END
