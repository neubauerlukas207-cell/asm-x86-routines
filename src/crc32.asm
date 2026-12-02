; crc32.asm - CRC-32C a CRC-32 (IEEE) tabulkou, CRC-32C instrukcí crc32.
;
; Instrukce crc32 (SSE4.2) počítá CRC-32C s polynomem Castagnoli, ne CRC-32
; ze zlibu/ZIPu. Proto má CRC-32C obě implementace (tabulka i instrukce)
; a dají se porovnat, IEEE varianta má jen tabulku.

%include "macros.inc"

; Polynomy bitově obrácené. %define, ne equ: %assign v makru vidí jen preprocesor.
%define POLY_CRC32C 0x82F63B78
%define POLY_CRC32  0xEDB88320

; Tabulka 256 x dd vygenerovaná preprocesorem NASM při překladu:
; t[i] = i posunuté 8x doprava, s XOR polynomu, když vypadne jednička.
%macro CRC_TABLE 1
    %assign i 0
    %rep 256
        %assign c i
        %rep 8
            %if c & 1
                %assign c (c >> 1) ^ %1
            %else
                %assign c c >> 1
            %endif
        %endrep
        dd c
        %assign i i + 1
    %endrep
%endmacro

section .rodata
align 64
crc32c_table: CRC_TABLE POLY_CRC32C
align 64
crc32_table:  CRC_TABLE POLY_CRC32

section .text

; Jeden průchod tabulkou po bajtech. %1 = tabulka.
;   edi = crc, rsi = buf, rdx = n
%macro CRC_TABLE_LOOP 1
    mov     eax, edi
    not     eax
    lea     r8, [%1]
    test    rdx, rdx
    jz      %%done
%%loop:
    movzx   ecx, byte [rsi]
    xor     cl, al                  ; index = (crc ^ bajt) & 0xFF
    shr     eax, 8
    xor     eax, [r8 + rcx*4]
    inc     rsi
    dec     rdx
    jnz     %%loop
%%done:
    not     eax
    ret
%endmacro

; uint32_t asm_crc32c_table(uint32_t crc, const void *buf, size_t n)
FUNC asm_crc32c_table
    CRC_TABLE_LOOP crc32c_table
ENDFUNC asm_crc32c_table

; uint32_t asm_crc32_ieee_table(uint32_t crc, const void *buf, size_t n)
FUNC asm_crc32_ieee_table
    CRC_TABLE_LOOP crc32_table
ENDFUNC asm_crc32_ieee_table

; uint32_t asm_crc32c_hw(uint32_t crc, const void *buf, size_t n)
; Po 8 bajtech instrukcí crc32 r64, m64, zbytek po bajtech.
FUNC asm_crc32c_hw
    mov     eax, edi
    not     eax
    mov     rcx, rdx
    shr     rcx, 3
    jz      .bytes
.qwords:
    crc32   rax, qword [rsi]
    add     rsi, 8
    dec     rcx
    jnz     .qwords
.bytes:
    and     edx, 7
    jz      .done
.byte:
    crc32   eax, byte [rsi]
    inc     rsi
    dec     edx
    jnz     .byte
.done:
    not     eax
    ret
ENDFUNC asm_crc32c_hw
