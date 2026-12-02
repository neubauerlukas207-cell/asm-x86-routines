; qsort.asm - quicksort pro int64.
;
;   - pivot = medián ze tří (první, prostřední, poslední prvek), ty se
;     zároveň seřadí a slouží jako zarážky pro vnitřní smyčky,
;   - Hoareovo dělení (méně výměn než Lomuto, dobře zvládá stejné hodnoty),
;   - rekurze jen do menší části, větší se zpracuje ve smyčce, takže hloubka
;     zásobníku je nejvýš log2(n),
;   - úseky do 16 prvků dořeší insertion sort.

%include "macros.inc"

SMALL equ 16

section .text

; void asm_qsort_i64(int64_t *a, size_t n)
;   rdi = a, rsi = n
FUNC asm_qsort_i64
    cmp     rsi, 2
    jb      .done
    lea     rsi, [rdi + rsi*8 - 8]  ; ukazatel na poslední prvek
    jmp     sort_range              ; koncové volání
.done:
    ret
ENDFUNC asm_qsort_i64

; sort_range(rdi = lo, rsi = hi) - seřadí [lo, hi] včetně obou mezí.
; Interní funkce, ale dodržuje ABI (zachovává RBX, R12, R13).
align 16
sort_range:
    push    rbx
    push    r12
    push    r13                     ; 3 pushe + návratová adresa = zásobník zarovnaný na 16
    mov     rbx, rdi                ; lo
    mov     r12, rsi                ; hi
.outer:
    mov     rax, r12
    sub     rax, rbx                ; (počet - 1) * 8
    cmp     rax, SMALL * 8
    jb      .insertion

    ; medián ze tří: seřadit a[lo] <= a[mid] <= a[hi], pivot = a[mid]
    shr     rax, 4
    lea     rcx, [rbx + rax*8]      ; mid
    mov     r8, [rbx]
    mov     r9, [rcx]
    mov     r10, [r12]
    cmp     r8, r9
    jle     .m1
    xchg    r8, r9
.m1:
    cmp     r9, r10
    jle     .m2
    xchg    r9, r10
    cmp     r8, r9
    jle     .m2
    xchg    r8, r9
.m2:
    mov     [rbx], r8
    mov     [rcx], r9
    mov     [r12], r10              ; r9 = pivot

    ; Hoareovo dělení
    lea     rdi, [rbx - 8]          ; i
    lea     rsi, [r12 + 8]          ; j
.scan_i:
    add     rdi, 8
    cmp     [rdi], r9
    jl      .scan_i
.scan_j:
    sub     rsi, 8
    cmp     [rsi], r9
    jg      .scan_j
    cmp     rdi, rsi
    jae     .split
    mov     rax, [rdi]
    mov     rdx, [rsi]
    mov     [rdi], rdx
    mov     [rsi], rax
    jmp     .scan_i

.split:                             ; levá část [lo, j], pravá [j + 8, hi]
    lea     rax, [rsi + 8]
    sub     rax, rbx                ; velikost levé části v bajtech
    mov     rdx, r12
    sub     rdx, rsi                ; velikost pravé části v bajtech
    cmp     rax, rdx
    jae     .right_smaller
    lea     r13, [rsi + 8]          ; levá je menší: rekurze vlevo, pak lo = j + 1
    mov     rdi, rbx
    call    sort_range
    mov     rbx, r13
    jmp     .outer
.right_smaller:
    mov     r13, rsi                ; pravá je menší: rekurze vpravo, pak hi = j
    lea     rdi, [rsi + 8]
    mov     rsi, r12
    call    sort_range
    mov     r12, r13
    jmp     .outer

.insertion:
    lea     rdi, [rbx + 8]          ; p = lo + 1
.ins_next:
    cmp     rdi, r12
    ja      .finish
    mov     rax, [rdi]              ; v = *p
    mov     rsi, rdi                ; q = p
.ins_shift:
    cmp     rsi, rbx
    jbe     .ins_place
    mov     rdx, [rsi - 8]
    cmp     rdx, rax
    jle     .ins_place
    mov     [rsi], rdx              ; posunout větší prvek doprava
    sub     rsi, 8
    jmp     .ins_shift
.ins_place:
    mov     [rsi], rax
    add     rdi, 8
    jmp     .ins_next
.finish:
    pop     r13
    pop     r12
    pop     rbx
    ret
