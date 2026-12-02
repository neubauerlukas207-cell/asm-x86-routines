; abi.asm - kontrola, že funkce dodržuje System V ABI.
;
; uint32_t abi_call(void *fn, uint64_t a, uint64_t b, uint64_t c, uint64_t *ret)
;   Nastaví callee-saved registry (RBX, RBP, R12-R15) na známé hodnoty,
;   zavolá fn(a, b, c) a vrátí bitovou masku registrů, které fn nevrátila
;   do původního stavu (0 = v pořádku). Bit 6 = funkce nechala nastavený
;   direction flag. Návratovou hodnotu fn uloží do *ret.
;
; abi_bad_clobber_rbx - záměrně vadná funkce pro ověření, že kontrola funguje.

%include "macros.inc"

%define C_RBX 0x1111111111111111
%define C_RBP 0x2222222222222222
%define C_R12 0x3333333333333333
%define C_R13 0x4444444444444444
%define C_R14 0x5555555555555555
%define C_R15 0x6666666666666666

section .text

%macro CHECK_REG 3                  ; registr, kanárek, číslo bitu
    mov     r11, %2
    cmp     %1, r11
    setne   dl
    movzx   edx, dl
    shl     edx, %3
    or      ecx, edx
%endmacro

FUNC abi_call
    push    rbx
    push    rbp
    push    r12
    push    r13
    push    r14
    push    r15
    push    r8                      ; ukazatel na výsledek; 7 pushů = zarovnání 16 B
    mov     rax, rdi
    mov     rdi, rsi
    mov     rsi, rdx
    mov     rdx, rcx
    mov     rbx, C_RBX
    mov     rbp, C_RBP
    mov     r12, C_R12
    mov     r13, C_R13
    mov     r14, C_R14
    mov     r15, C_R15
    call    rax
    xor     ecx, ecx
    CHECK_REG rbx, C_RBX, 0
    CHECK_REG rbp, C_RBP, 1
    CHECK_REG r12, C_R12, 2
    CHECK_REG r13, C_R13, 3
    CHECK_REG r14, C_R14, 4
    CHECK_REG r15, C_R15, 5
    pushfq
    pop     rdx
    shr     edx, 10                 ; DF = bit 10 v RFLAGS
    and     edx, 1
    shl     edx, 6
    or      ecx, edx
    cld
    pop     r8
    mov     [r8], rax
    mov     eax, ecx
    pop     r15
    pop     r14
    pop     r13
    pop     r12
    pop     rbp
    pop     rbx
    ret
ENDFUNC abi_call

FUNC abi_bad_clobber_rbx
    xor     ebx, ebx
    mov     eax, 42
    ret
ENDFUNC abi_bad_clobber_rbx
