; memory.asm - memcpy a memset.
;
; Malé délky řeší bez smyčky dvojicí překrývajících se přístupů (např. pro
; n = 5..8 zapíše 4 B od začátku a 4 B končící na konci). Střední délky jdou
; po 16 B přes SSE2 a poslední blok se opět zapíše překrývajícím se
; přístupem. Velké délky předá `rep movsb/stosb`, které je na procesorech
; s ERMSB nejrychlejší.

%include "macros.inc"

REP_THRESHOLD equ 2048

section .text

; void *asm_memcpy(void *dst, const void *src, size_t n)
;   rdi = dst, rsi = src, rdx = n
FUNC asm_memcpy
    mov     rax, rdi                ; návratová hodnota
    cmp     rdx, 16
    jb      .small
    cmp     rdx, REP_THRESHOLD
    jae     .rep
    movdqu  xmm1, [rsi + rdx - 16]  ; posledních 16 B načíst předem
    lea     r8, [rdi + rdx - 16]
.loop16:
    movdqu  xmm0, [rsi]
    movdqu  [rdi], xmm0
    add     rsi, 16
    add     rdi, 16
    sub     rdx, 16
    cmp     rdx, 16
    ja      .loop16
    movdqu  [r8], xmm1              ; konec (může překrýt už zapsané bajty)
    ret
.rep:
    mov     rcx, rdx
    rep     movsb
    ret
.small:                             ; 0..15
    cmp     edx, 8
    jb      .lt8
    mov     rcx, [rsi]
    mov     r8, [rsi + rdx - 8]
    mov     [rdi], rcx
    mov     [rdi + rdx - 8], r8
    ret
.lt8:
    cmp     edx, 4
    jb      .lt4
    mov     ecx, [rsi]
    mov     r8d, [rsi + rdx - 4]
    mov     [rdi], ecx
    mov     [rdi + rdx - 4], r8d
    ret
.lt4:
    test    edx, edx
    jz      .done
    movzx   ecx, byte [rsi]
    mov     [rdi], cl
    cmp     edx, 2
    jb      .done
    movzx   ecx, word [rsi + rdx - 2]   ; n = 2 nebo 3: poslední dva bajty
    mov     [rdi + rdx - 2], cx
.done:
    ret
ENDFUNC asm_memcpy

; void *asm_memset(void *dst, int c, size_t n)
;   rdi = dst, esi = c, rdx = n
FUNC asm_memset
    mov     r9, rdi                 ; návratová hodnota
    movzx   eax, sil
    mov     r8, 0x0101010101010101
    imul    rax, r8                 ; bajt zopakovaný 8x
    cmp     rdx, 16
    jb      .small
    cmp     rdx, REP_THRESHOLD
    jae     .rep
    movq    xmm0, rax
    punpcklqdq xmm0, xmm0           ; 16x bajt
    movdqu  [rdi + rdx - 16], xmm0  ; konec
.loop16:
    movdqu  [rdi], xmm0
    add     rdi, 16
    sub     rdx, 16
    cmp     rdx, 16
    ja      .loop16
    mov     rax, r9
    ret
.rep:
    mov     rcx, rdx
    rep     stosb                   ; ukládá AL
    mov     rax, r9
    ret
.small:
    cmp     edx, 8
    jb      .lt8
    mov     [rdi], rax
    mov     [rdi + rdx - 8], rax
    mov     rax, r9
    ret
.lt8:
    cmp     edx, 4
    jb      .lt4
    mov     [rdi], eax
    mov     [rdi + rdx - 4], eax
    mov     rax, r9
    ret
.lt4:
    test    edx, edx
    jz      .done
    mov     [rdi], al
    cmp     edx, 2
    jb      .done
    mov     [rdi + rdx - 2], ax
.done:
    mov     rax, r9
    ret
ENDFUNC asm_memset
