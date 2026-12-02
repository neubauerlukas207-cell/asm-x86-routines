; sum.asm - součet pole int32 do int64: skalárně, SSE2 a AVX2.
;
; Sčítá se v 64bitových mezisoučtech, takže přetečení int32 nevadí.
; SSE2 nemá znaménkové rozšíření int32 -> int64 (pmovsxdq je až v SSE4.1),
; proto se horní polovina dopočítá jako znaménková maska (psrad 31)
; a hodnoty se s ní proloží (punpckldq / punpckhdq).

%include "macros.inc"

section .text

; int64_t asm_sum_i32_scalar(const int32_t *a, size_t n)
;   rdi = a, rsi = n
FUNC asm_sum_i32_scalar
    xor     eax, eax
    test    rsi, rsi
    jz      .done
.loop:
    movsxd  rdx, dword [rdi]
    add     rax, rdx
    add     rdi, 4
    dec     rsi
    jnz     .loop
.done:
    ret
ENDFUNC asm_sum_i32_scalar

; int64_t asm_sum_i32_sse2(const int32_t *a, size_t n)
FUNC asm_sum_i32_sse2
    pxor    xmm0, xmm0              ; 2 x int64 mezisoučet
    pxor    xmm1, xmm1              ; druhý mezisoučet (nezávislý řetězec závislostí)
    mov     rcx, rsi
    shr     rcx, 2                  ; počet bloků po 4 prvcích
    jz      .reduce
.loop:
    movdqu  xmm2, [rdi]
    movdqa  xmm3, xmm2
    psrad   xmm3, 31                ; znaménkové masky
    movdqa  xmm4, xmm2
    punpckldq xmm2, xmm3            ; a0, a1 jako int64
    punpckhdq xmm4, xmm3            ; a2, a3 jako int64
    paddq   xmm0, xmm2
    paddq   xmm1, xmm4
    add     rdi, 16
    dec     rcx
    jnz     .loop
.reduce:
    paddq   xmm0, xmm1
    pshufd  xmm1, xmm0, 0x4E        ; prohodit 64bitové poloviny
    paddq   xmm0, xmm1
    movq    rax, xmm0
    and     esi, 3                  ; zbylé 0-3 prvky
    jz      .done
.tail:
    movsxd  rdx, dword [rdi]
    add     rax, rdx
    add     rdi, 4
    dec     esi
    jnz     .tail
.done:
    ret
ENDFUNC asm_sum_i32_sse2

; int64_t asm_sum_i32_avx2(const int32_t *a, size_t n)
; vpmovsxdq rozšíří 4 x int32 na 4 x int64 rovnou z paměti.
FUNC asm_sum_i32_avx2
    vpxor   ymm0, ymm0, ymm0
    vpxor   ymm1, ymm1, ymm1
    mov     rcx, rsi
    shr     rcx, 3                  ; bloky po 8 prvcích
    jz      .reduce
.loop:
    vpmovsxdq ymm2, [rdi]
    vpmovsxdq ymm3, [rdi + 16]
    vpaddq  ymm0, ymm0, ymm2
    vpaddq  ymm1, ymm1, ymm3
    add     rdi, 32
    dec     rcx
    jnz     .loop
.reduce:
    vpaddq  ymm0, ymm0, ymm1
    vextracti128 xmm1, ymm0, 1
    vpaddq  xmm0, xmm0, xmm1
    vpshufd xmm1, xmm0, 0x4E
    vpaddq  xmm0, xmm0, xmm1
    vmovq   rax, xmm0
    vzeroupper
    and     esi, 7
    jz      .done
.tail:
    movsxd  rdx, dword [rdi]
    add     rax, rdx
    add     rdi, 4
    dec     esi
    jnz     .tail
.done:
    ret
ENDFUNC asm_sum_i32_avx2
