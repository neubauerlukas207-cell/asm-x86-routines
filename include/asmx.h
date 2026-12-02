/*
 * asmx.h - rutiny v x86-64 assembleru (NASM), volatelné z C.
 *
 * Všechny funkce dodržují System V AMD64 ABI (Linux): argumenty v RDI, RSI,
 * RDX, RCX, výsledek v RAX, RBX/RBP/R12-R15 zachovány, DF = 0. Verze _avx2
 * se smí volat jen když asm_cpu_features() hlásí ASMX_CPU_AVX2, asm_crc32c_hw
 * jen s ASMX_CPU_SSE42.
 */
#ifndef ASMX_H
#define ASMX_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- řetězce a paměť (sémantika jako libc) ---- */

/* Délka řetězce. SSE2, čte po zarovnaných 16 B, takže nikdy nepřekročí stránku. */
size_t asm_strlen(const char *s);

/* Kopie n bajtů, oblasti se nesmí překrývat. Vrací dst. */
void *asm_memcpy(void *dst, const void *src, size_t n);

/* Vyplní n bajtů hodnotou (unsigned char)c. Vrací dst. */
void *asm_memset(void *dst, int c, size_t n);

/* Porovnání řetězců jako unsigned char: <0, 0, >0. */
int asm_strcmp(const char *a, const char *b);

/* První výskyt bajtu (unsigned char)c v n bajtech, nebo NULL. */
void *asm_memchr_sse2(const void *s, int c, size_t n);
void *asm_memchr_avx2(const void *s, int c, size_t n);

/* ---- čísla ---- */

/* Součet pole int32 do int64 (bez přetečení pro n < 2^32). */
int64_t asm_sum_i32_scalar(const int32_t *a, size_t n);
int64_t asm_sum_i32_sse2(const int32_t *a, size_t n);
int64_t asm_sum_i32_avx2(const int32_t *a, size_t n);

/* Vzestupné řazení int64 (quicksort, medián ze tří, insertion sort pro malé úseky). */
void asm_qsort_i64(int64_t *a, size_t n);

/* Zápis čísla desítkově do buf (min. 21 B) včetně NUL, vrací délku bez NUL. */
size_t asm_i64toa(int64_t value, char *buf);

/*
 * Převod řetězce na int64 se stejnými pravidly jako strtoll(s, NULL, 10):
 * úvodní bílé znaky, volitelné znaménko, číslice; při přetečení saturuje.
 */
int64_t asm_atoi64(const char *s);

/* ---- CRC ---- */

/*
 * CRC-32C (Castagnoli) a CRC-32 (IEEE 802.3, jako zlib). Navazují:
 * crc = f(0, a, na); crc = f(crc, b, nb) dá totéž jako f(0, a+b, na+nb).
 * Tabulky se generují při překladu makry NASM.
 */
uint32_t asm_crc32c_table(uint32_t crc, const void *buf, size_t n);
uint32_t asm_crc32c_hw(uint32_t crc, const void *buf, size_t n); /* instrukce crc32 (SSE4.2) */
uint32_t asm_crc32_ieee_table(uint32_t crc, const void *buf, size_t n);

/* ---- CPU ---- */

#define ASMX_CPU_SSE42 1u
#define ASMX_CPU_AVX2  2u

/* CPUID + XGETBV: co procesor umí a operační systém povolil. */
unsigned asm_cpu_features(void);

#ifdef __cplusplus
}
#endif

#endif /* ASMX_H */
