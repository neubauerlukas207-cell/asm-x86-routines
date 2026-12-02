; macros.inc - společná makra pro všechny moduly.
;
; FUNC jmeno     začátek exportované funkce: zarovnání na 16 B a symbol typu
;                function s velikostí (hezčí výpis v gdb, perf a objdump)
; ENDFUNC jmeno  konec funkce

%ifndef ASMX_MACROS_INC
%define ASMX_MACROS_INC

default rel                     ; adresy relativně k RIP - kód je PIC (PIE binárky)

%macro FUNC 1
    global %1:function (%1.func_end - %1)
    align 16
%1:
%endmacro

%macro ENDFUNC 1
%1.func_end:
%endmacro

; Zásobník nemá být spustitelný - bez této sekce by linker varoval.
section .note.GNU-stack noalloc noexec nowrite progbits

%endif
