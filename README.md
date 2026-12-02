# asm-x86-routines

[![CI](https://github.com/neubauerlukas207-cell/asm-x86-routines/actions/workflows/ci.yml/badge.svg)](https://github.com/neubauerlukas207-cell/asm-x86-routines/actions/workflows/ci.yml)

Knihovna rutin napsaných ručně v **x86-64 assembleru (NASM)** podle **System V ABI**, volaných z C: `strlen`, `memcpy`, `memset`, `strcmp`, hledání bajtu a součet pole v **SSE2 i AVX2**, **quicksort** pro int64, převody čísel a **CRC32** tabulkou i instrukcí `crc32`. Testy v C porovnávají každou rutinu s referenční implementací na náhodných vstupech včetně zarovnání, nulových délek a **konců stránek**.

```c
#include "asmx.h"

size_t n = asm_strlen("hello");                      // 5
int64_t s = asm_sum_i32_avx2(values, count);         // jen když asm_cpu_features() & ASMX_CPU_AVX2
uint32_t c = asm_crc32c_hw(0, data, len);            // instrukce crc32 (SSE4.2)
asm_qsort_i64(array, len);
```

## Výsledky benchmarku z CI

Běh `make bench` v GitHub Actions (AMD EPYC 7763, gcc 13.3, AVX2). Každé číslo je nejlepší z 5 měření po ~20 ms; aktuální běh je v souhrnu posledního CI.

| Rutina | Velikost | C | asm | asm AVX2 / HW | glibc | asm vs C |
|---|---|---:|---:|---:|---:|---:|
| strlen | 64 B | 2.67 GB/s | 13.69 GB/s | – | 13.72 GB/s | **5.1×** |
| strlen | 16 KiB | 3.21 GB/s | 27.29 GB/s | – | 161.85 GB/s | **8.5×** |
| strcmp | 64 B | 1.31 GB/s | 7.33 GB/s | – | 12.08 GB/s | **5.6×** |
| strcmp | 16 KiB | 1.61 GB/s | 13.16 GB/s | – | 61.86 GB/s | **8.2×** |
| memcpy | 64 B | 1.47 GB/s | 15.83 GB/s | – | 15.83 GB/s | **10.8×** |
| memcpy | 16 KiB | 1.61 GB/s | 65.93 GB/s | – | 66.37 GB/s | **41.0×** |
| memset | 64 B | 4.68 GB/s | 14.69 GB/s | – | 17.15 GB/s | **3.1×** |
| memset | 16 KiB | 6.42 GB/s | 90.04 GB/s | – | 89.98 GB/s | **14.0×** |
| memchr | 64 B | 1.32 GB/s | 10.83 GB/s | 12.86 GB/s | 12.75 GB/s | **9.7×** |
| memchr | 16 KiB | 1.61 GB/s | 25.32 GB/s | 51.59 GB/s | 180.18 GB/s | **32.1×** |
| součet int32 | 16 KiB | 12.77 GB/s | 25.35 GB/s | 49.86 GB/s | – | **3.9×** |
| quicksort int64 | 100 000 prvků | 5.75 ms | 5.75 ms | – | 10.85 ms | **1.0×** |
| itoa (int64 → text) | 1 číslo | 19.1 ns | 21.3 ns | – | 59.0 ns | **0.9×** |
| atoi (text → int64) | 1 číslo | 14.3 ns | 10.7 ns | – | 24.1 ns | **1.3×** |
| CRC-32C | 16 KiB | 0.40 GB/s | 0.46 GB/s | 8.62 GB/s | – | **21.4×** |

*C* = přímočará referenční smyčka v `ref/ref.c` (gcc -O2, bez náhrady voláním libc), *asm AVX2 / HW* = AVX2 varianta, u CRC instrukce `crc32`.

Co z toho plyne:

- **SIMD se vyplatí hlavně u delších dat.** Proti smyčce po bajtech je asm 5–40× rychlejší a `memcpy`/`memset` se na 16 KiB vyrovná glibc.
- **glibc je u `strlen`, `strcmp` a `memchr` na 16 KiB ještě 3–6× rychlejší** – používá AVX2/EVEX, rozbalené smyčky po 128 B a výběr varianty podle CPU (`ifunc`). AVX2 verze `memchr` tady zdvojnásobí výkon SSE2 verze.
- **Quicksort a `itoa` jsou stejně rychlé jako C** – je to stejný algoritmus a gcc z něj vygeneruje prakticky stejný kód (u `itoa` i stejné násobení magickou konstantou). Rozdíl proti glibc `qsort` dělá volání porovnávací funkce přes ukazatel, ne assembler.
- **Instrukce `crc32` je 20× rychlejší než tabulka**, kterou brzdí závislost každého kroku na předchozím; tabulka v asm je proti C jen o kousek lepší.

## Rutiny

| Rutina | Soubor | Technika |
|---|---|---|
| `asm_strlen` | `src/string.asm` | SSE2 `pcmpeqb` + `pmovmskb` po zarovnaných 16 B, bajty před začátkem řetězce se odmaskují posunem |
| `asm_strcmp` | `src/string.asm` | nezarovnané bloky po 16 B; když by blok přesáhl konec stránky, krok po jednom bajtu |
| `asm_memchr_sse2/_avx2` | `src/string.asm` | zarovnané bloky 16/32 B, maska shod ořezaná na začátku i na konci oblasti |
| `asm_memcpy`, `asm_memset` | `src/memory.asm` | 0–15 B bez smyčky překrývajícími se přístupy, do 2 KiB SSE2 smyčka, větší `rep movsb/stosb` (ERMSB) |
| `asm_sum_i32_*` | `src/sum.asm` | skalárně, SSE2 (znaménkové rozšíření přes `psrad` + `punpck*dq`), AVX2 (`vpmovsxdq`), dva nezávislé mezisoučty |
| `asm_qsort_i64` | `src/qsort.asm` | medián ze tří, Hoareovo dělení, rekurze jen do menší části (zásobník ≤ log₂ n), insertion sort do 16 prvků |
| `asm_i64toa` | `src/conv.asm` | dělení deseti násobením magickou konstantou `0xCCCCCCCCCCCCCCCD`, číslice v red zone |
| `asm_atoi64` | `src/conv.asm` | stejná pravidla jako `strtoll(s, NULL, 10)` včetně saturace při přetečení (`mul` + příznak CF) |
| `asm_crc32c_table`, `asm_crc32_ieee_table` | `src/crc32.asm` | tabulka 256 × 32 bitů **vygenerovaná preprocesorem NASM** při překladu |
| `asm_crc32c_hw` | `src/crc32.asm` | instrukce `crc32` po 8 bajtech (počítá CRC-32C/Castagnoli, ne CRC-32 ze zlibu) |
| `asm_cpu_features` | `src/cpu.asm` | `cpuid` + `xgetbv` – AVX2 jen když ho povolil i operační systém |

### Proč čtení „za konec“ nespadne

SIMD rutiny čtou po celých blocích, takže často sáhnou i za konec řetězce. To je bezpečné, jen pokud blok nepřekročí hranici stránky – další stránka už nemusí být namapovaná. `strlen` a `memchr` proto čtou jen **zarovnané** bloky (zarovnaný 16/32B blok se do 4KiB stránky vejde vždy celý) a bajty mimo oblast odmaskují. `strcmp` porovnává dva řetězce s různým zarovnáním, takže před každým nezarovnaným čtením kontroluje, jestli `adresa & 4095 <= 4080`. Testy to ověřují na stránce obklopené stránkami `PROT_NONE` – jakékoli přečtení o bajt vedle skončí `SIGSEGV`.

## Volací konvence (System V AMD64 ABI)

Takhle se volá každá funkce z knihovny a tohle musí dodržet:

| | Registry |
|---|---|
| celočíselné argumenty a ukazatele | `RDI`, `RSI`, `RDX`, `RCX`, `R8`, `R9` (další na zásobníku) |
| návratová hodnota | `RAX` (32bitové typy v `EAX`; zápis do `EAX` vynuluje horní polovinu `RAX`) |
| smí se přepsat (caller-saved) | `RAX`, `RCX`, `RDX`, `RSI`, `RDI`, `R8`–`R11`, všechny `XMM`/`YMM` |
| musí se zachovat (callee-saved) | `RBX`, `RBP`, `R12`–`R15`, `RSP` |

Další pravidla, na která se v kódu narazí:

- **Zarovnání zásobníku:** před instrukcí `call` musí být `RSP` dělitelné 16. Po vstupu do funkce je tedy `RSP ≡ 8 (mod 16)` – proto `sort_range` v `qsort.asm` ukládá právě tři registry (3 × 8 + návratová adresa = 32).
- **Red zone:** 128 B pod `RSP` smí listová funkce používat bez úpravy `RSP`; `asm_i64toa` tam skládá číslice.
- **Direction flag** je při volání i návratu vynulovaný, proto `rep movsb` kopíruje dopředu bez `cld`.
- **`vzeroupper`** před návratem z AVX2 funkce – jinak by následující SSE kód (třeba v glibc) platil penalizaci za přechod stavu horních polovin YMM.
- `cpuid` přepisuje `RBX`, takže `asm_cpu_features` ho musí uložit.
- Kód je **position-independent** (`default rel`, adresy tabulek relativně k `RIP`), takže jde slinkovat do PIE binárky i sdílené knihovny.
- Každá funkce má v ELF typ `function` a velikost (`global f:function (f.func_end - f)`) a soubory obsahují `.note.GNU-stack`, aby linker nedělal zásobník spustitelný.

ABI se nekontroluje jen očima: `tests/abi.asm` obsahuje `abi_call`, který nastaví callee-saved registry na známé hodnoty, zavolá funkci a vrátí masku registrů, které nevrátila zpět (a jestli nechala nastavený direction flag). Test projede všechny rutiny a jako kontrolu samotné kontroly i záměrně vadnou funkci, která přepíše `RBX`.

## Spuštění

Potřeba je Linux na x86-64, `nasm` (2.15+) a gcc nebo clang.

```bash
sudo apt install nasm
make                       # build/libasmx.a
make test                  # testy
make SANITIZE=1 test       # C část pod AddressSanitizerem a UBSan
make bench                 # benchmark, vypíše Markdown tabulku
ASMX_SEED=42 ./build/test_runner     # jiné náhodné vstupy
ASMX_SEED=42 ./build/test_runner memchr   # jen testy obsahující "memchr"
```

Použití ve vlastním programu: `gcc -Iinclude program.c build/libasmx.a`.

## Testy

**40 testů** s milióny porovnání, v CI pod ASan + UBSan, s pevným semínkem i se semínkem z čísla běhu:

- **Proti referenci v C** (`ref/ref.c`, záměrně přímočaré smyčky) a kde to jde i proti **glibc** (`qsort`, `snprintf`, `strtoll`).
- **Všechny délky a zarovnání:** délky 0–300 × posuny 0–63 B, velké délky kolem prahů (16 B, 2 KiB pro `rep movsb`, 4 KiB, 1 MiB).
- **Konce stránek:** data končící posledním bajtem stránky a začínající prvním bajtem, za/před kterými je stránka `PROT_NONE`.
- **Okraje:** délka 0, `memchr` se shodou těsně před a za oblastí, `n = SIZE_MAX`, `c` mimo rozsah bajtu, bajty ≥ 0x80 ve `strcmp`, `INT64_MIN` v `itoa`/`atoi`, přetečení v `atoi`, prázdné řetězce, `+-5`, `0x1F`.
- **Quicksort:** náhodná data, hodně duplicit, seřazené, obrácené, všechny stejné, „varhany“, jen `INT64_MIN`/`INT64_MAX`; kontrola, že se nezměnily prvky před a za polem.
- **CRC:** standardní kontrolní hodnoty pro `"123456789"`, shoda tabulky a instrukce, navazování po částech.
- **ABI:** všechny rutiny zachovávají callee-saved registry a direction flag; detekce CPU odpovídá `__builtin_cpu_supports`.
- **Mutační test** (`tests/mutation.py`): do kopie zdrojáků zanese 19 typických chyb – `ja` místo `jae`, zapomenutý posun masky, čtení přes konec stránky, logický místo aritmetického posunu, porušení ABI, špatný polynom – a každou musí testy odhalit (selháním, nebo pádem na hlídací stránce).

## Omezení a další kroky

Jen Linux/x86-64 (Windows má jinou volací konvenci – argumenty v `RCX`, `RDX`, `R8`, `R9` a shadow space). Výběr SSE2/AVX2 varianty je na volajícím; dalším krokem by byl automatický dispatch přes `ifunc` jako v glibc, AVX2 verze `strlen`/`memcpy` a CRC-32C přes tři paralelní proudy instrukce `crc32` (latence 3 takty, propustnost 1/takt).
