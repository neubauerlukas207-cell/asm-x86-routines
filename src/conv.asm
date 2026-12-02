; conv.asm - převody int64 <-> desítkový řetězec.

%include "macros.inc"

section .text

; size_t asm_i64toa(int64_t value, char *buf)
;   rdi = value, rsi = buf
; Dělení deseti bez instrukce div: n / 10 = (n * 0xCCCCCCCCCCCCCCCD) >> 67,
; tj. horní polovina 128bitového součinu posunutá o 3. Číslice se píšou
; pozpátku do red zone (128 B pod RSP, listová funkce ji smí použít).
FUNC asm_i64toa
    mov     r8, rsi                 ; kam zapisovat
    mov     rax, rdi
    test    rax, rax
    jns     .positive
    mov     byte [r8], '-'
    inc     r8
    neg     rax                     ; |value| bez znaménka, INT64_MIN -> 2^63
.positive:
    lea     r9, [rsp - 1]           ; poslední (nejnižší) číslice
    mov     rcx, r9
    mov     r10, 0xCCCCCCCCCCCCCCCD
.digit:
    mov     r11, rax                ; n
    mul     r10
    shr     rdx, 3                  ; q = n / 10
    lea     rax, [rdx + rdx*4]
    add     rax, rax                ; q * 10
    sub     r11, rax                ; zbytek 0..9
    add     r11b, '0'
    mov     [rcx], r11b
    dec     rcx
    mov     rax, rdx
    test    rax, rax
    jnz     .digit
.copy:                              ; číslice jsou v [rcx + 1, r9]
    inc     rcx
    mov     dl, [rcx]
    mov     [r8], dl
    inc     r8
    cmp     rcx, r9
    jne     .copy
    mov     byte [r8], 0
    mov     rax, r8
    sub     rax, rsi                ; délka bez NUL
    ret
ENDFUNC asm_i64toa

; int64_t asm_atoi64(const char *s)
;   rdi = s
; Pravidla jako strtoll(s, NULL, 10): bílé znaky (' ', \t \n \v \f \r),
; znaménko, číslice až do prvního jiného znaku. Přetečení saturuje
; na INT64_MAX / INT64_MIN.
FUNC asm_atoi64
.skip_ws:
    movzx   eax, byte [rdi]
    cmp     al, ' '
    je      .ws
    sub     al, 9                   ; '\t'..'\r' = 9..13
    cmp     al, 4
    ja      .sign
.ws:
    inc     rdi
    jmp     .skip_ws
.sign:
    xor     r8d, r8d                ; 1 = záporné
    movzx   eax, byte [rdi]
    cmp     al, '-'
    jne     .plus
    mov     r8d, 1
    inc     rdi
    jmp     .digits
.plus:
    cmp     al, '+'
    jne     .digits
    inc     rdi
.digits:
    mov     r9, 0x7FFFFFFFFFFFFFFF
    add     r9, r8                  ; limit absolutní hodnoty: 2^63 - 1, nebo 2^63
    mov     r10d, 10
    xor     eax, eax
.loop:
    movzx   ecx, byte [rdi]
    sub     ecx, '0'
    cmp     ecx, 9
    ja      .end                    ; není číslice (i znaky pod '0' - podtečou)
    mul     r10                     ; rdx:rax = rax * 10, CF = přetečení 64 bitů
    jc      .overflow
    add     rax, rcx
    jc      .overflow
    cmp     rax, r9
    ja      .overflow
    inc     rdi
    jmp     .loop
.overflow:
    mov     rax, r9
.end:
    test    r8d, r8d
    jz      .done
    neg     rax                     ; 2^63 -> INT64_MIN
.done:
    ret
ENDFUNC asm_atoi64
