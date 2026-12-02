; cpu.asm - detekce rozšíření instrukční sady.

%include "macros.inc"

section .text

; unsigned asm_cpu_features(void)
;   bit 0 = SSE4.2 (instrukce crc32)
;   bit 1 = AVX2, a zároveň OS ukládá registry YMM při přepnutí kontextu
FUNC asm_cpu_features
    push    rbx                     ; CPUID přepisuje RBX, který je callee-saved
    xor     r8d, r8d
    xor     eax, eax
    cpuid
    mov     r9d, eax                ; nejvyšší podporovaný leaf
    mov     eax, 1
    cpuid
    bt      ecx, 20                 ; SSE4.2
    jnc     .no_sse42
    or      r8d, 1
.no_sse42:
    bt      ecx, 27                 ; OSXSAVE - smíme volat XGETBV
    jnc     .done
    bt      ecx, 28                 ; AVX
    jnc     .done
    xor     ecx, ecx
    xgetbv                          ; XCR0
    and     eax, 6                  ; stav XMM (bit 1) a YMM (bit 2)
    cmp     eax, 6
    jne     .done
    cmp     r9d, 7
    jb      .done
    mov     eax, 7
    xor     ecx, ecx
    cpuid
    bt      ebx, 5                  ; AVX2
    jnc     .done
    or      r8d, 2
.done:
    mov     eax, r8d
    pop     rbx
    ret
ENDFUNC asm_cpu_features
