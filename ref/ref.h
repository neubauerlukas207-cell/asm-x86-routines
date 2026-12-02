/*
 * ref.h - referenční implementace v čistém C.
 *
 * Záměrně přímočaré, aby byla správnost zřejmá. Testy s nimi porovnávají
 * asm rutiny a benchmark je používá jako „C“ sloupec. Překládají se
 * s -fno-builtin -fno-tree-loop-distribute-patterns, jinak by překladač
 * smyčky nahradil voláním libc.
 */
#ifndef REF_H
#define REF_H

#include <stddef.h>
#include <stdint.h>

size_t ref_strlen(const char *s);
void *ref_memcpy(void *dst, const void *src, size_t n);
void *ref_memset(void *dst, int c, size_t n);
int ref_strcmp(const char *a, const char *b);
void *ref_memchr(const void *s, int c, size_t n);
int64_t ref_sum_i32(const int32_t *a, size_t n);
void ref_qsort_i64(int64_t *a, size_t n);
size_t ref_i64toa(int64_t value, char *buf);
int64_t ref_atoi64(const char *s);
uint32_t ref_crc32c(uint32_t crc, const void *buf, size_t n); /* po bitech */
uint32_t ref_crc32_ieee(uint32_t crc, const void *buf, size_t n);
uint32_t ref_crc32c_table(uint32_t crc, const void *buf, size_t n); /* rychlejší, pro benchmark */

#endif
