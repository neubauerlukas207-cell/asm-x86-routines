; string.asm - strlen, strcmp, memchr (SSE2 a AVX2).
;
; Rutiny čtou paměť po celých blocích. Aby nikdy nesáhly na nenamapovanou
; stránku, buď čtou ZAROVNANÉ bloky (zarovnaný blok 16/32 B nikdy nepřekročí
; hranici 4 KiB stránky), nebo před nezarovnaným čtením kontrolují, jestli
; blok nepřesahuje konec stránky.

%include "macros.inc"

section .text

; size_t asm_strlen(const char *s)
;   rdi = s
FUNC asm_strlen
    mov     rax, rdi
    mov     ecx, edi
    and     ecx, 15                 ; posun s od zarovnání
    and     rax, -16                ; zarovnaný začátek bloku (může být před s)
    pxor    xmm0, xmm0
    movdqa  xmm1, [rax]
    pcmpeqb xmm1, xmm0              ; 0xFF tam, kde je bajt 0
    pmovmskb edx, xmm1
    shr     edx, cl                 ; zahodit bajty před s
    test    edx, edx
    jz      .loop
    bsf     eax, edx                ; nula už v prvním bloku
    ret
.loop:
    add     rax, 16
    movdqa  xmm1, [rax]
    pcmpeqb xmm1, xmm0
    pmovmskb edx, xmm1
    test    edx, edx
    jz      .loop
    bsf     edx, edx
    add     rax, rdx
    sub     rax, rdi
    ret
ENDFUNC asm_strlen

; int asm_strcmp(const char *a, const char *b)
;   rdi = a, rsi = b
; Porovnává po 16 B nezarovnaně; když by blok u kteréhokoli řetězce přesáhl
; konec stránky, posune se jen o jeden bajt.
FUNC asm_strcmp
    pxor    xmm2, xmm2
.loop:
    mov     eax, edi
    and     eax, 4095
    cmp     eax, 4096 - 16
    ja      .byte
    mov     eax, esi
    and     eax, 4095
    cmp     eax, 4096 - 16
    ja      .byte
    movdqu  xmm0, [rdi]
    movdqu  xmm1, [rsi]
    pcmpeqb xmm1, xmm0              ; 0xFF = bajty se shodují
    pcmpeqb xmm0, xmm2              ; 0xFF = konec řetězce a
    pmovmskb ecx, xmm1
    pmovmskb edx, xmm0
    xor     ecx, 0xFFFF             ; rozdílné bajty
    or      ecx, edx                ; ... nebo konec řetězce
    jnz     .found
    add     rdi, 16
    add     rsi, 16
    jmp     .loop
.found:
    bsf     ecx, ecx
    movzx   eax, byte [rdi + rcx]
    movzx   edx, byte [rsi + rcx]
    sub     eax, edx
    ret
.byte:
    movzx   eax, byte [rdi]
    movzx   edx, byte [rsi]
    sub     eax, edx
    jnz     .done                   ; rozdíl
    test    edx, edx
    jz      .done                   ; oba skončily, eax = 0
    inc     rdi
    inc     rsi
    jmp     .loop
.done:
    ret
ENDFUNC asm_strcmp

; void *asm_memchr_sse2(const void *s, int c, size_t n)
;   rdi = s, esi = c, rdx = n
FUNC asm_memchr_sse2
    test    rdx, rdx
    jz      .notfound
    movd    xmm0, esi
    punpcklbw xmm0, xmm0
    punpcklwd xmm0, xmm0
    pshufd  xmm0, xmm0, 0           ; bajt c ve všech 16 pozicích
    mov     ecx, edi
    and     ecx, 15
    mov     rax, rdi
    and     rax, -16
    add     rdx, rcx                ; rdx = bajtů od začátku bloku do konce oblasti
    jnc     .first
    mov     rdx, -1                 ; n blízko SIZE_MAX: hledej "neomezeně"
.first:
    movdqa  xmm1, [rax]
    pcmpeqb xmm1, xmm0
    pmovmskb r8d, xmm1
    shr     r8d, cl                 ; zahodit shody před s ...
    shl     r8d, cl                 ; ... a vrátit pozice relativně k bloku
    jmp     .check
.loop:
    add     rax, 16
    movdqa  xmm1, [rax]
    pcmpeqb xmm1, xmm0
    pmovmskb r8d, xmm1
.check:
    test    r8d, r8d
    jnz     .found
    sub     rdx, 16
    ja      .loop                   ; zbývá ještě něco za tímto blokem
.notfound:
    xor     eax, eax
    ret
.found:
    bsf     r8d, r8d
    cmp     r8, rdx                 ; shoda za koncem oblasti se nepočítá
    jae     .notfound
    add     rax, r8
    ret
ENDFUNC asm_memchr_sse2

; void *asm_memchr_avx2(const void *s, int c, size_t n)
; Stejný algoritmus po 32 B.
FUNC asm_memchr_avx2
    test    rdx, rdx
    jz      .notfound
    vmovd   xmm0, esi
    vpbroadcastb ymm0, xmm0
    mov     ecx, edi
    and     ecx, 31
    mov     rax, rdi
    and     rax, -32
    add     rdx, rcx
    jnc     .first
    mov     rdx, -1
.first:
    vpcmpeqb ymm1, ymm0, [rax]
    vpmovmskb r8d, ymm1
    shr     r8d, cl
    shl     r8d, cl
    jmp     .check
.loop:
    add     rax, 32
    vpcmpeqb ymm1, ymm0, [rax]
    vpmovmskb r8d, ymm1
.check:
    test    r8d, r8d
    jnz     .found
    sub     rdx, 32
    ja      .loop
.notfound:
    xor     eax, eax
    vzeroupper                      ; bez toho by zpomalil následující SSE kód
    ret
.found:
    bsf     r8d, r8d
    cmp     r8, rdx
    jae     .notfound
    add     rax, r8
    vzeroupper
    ret
ENDFUNC asm_memchr_avx2
