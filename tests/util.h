/* util.h - náhodná čísla a paměť obklopená nepřístupnými stránkami. */
#ifndef UTIL_H
#define UTIL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void rng_seed(uint64_t seed);
uint64_t rng_u64(void);
uint64_t rng_below(uint64_t n); /* 0..n-1 */
void rng_fill(void *buf, size_t n);
void rng_fill_nonzero(void *buf, size_t n);

/*
 * Jedna stránka pro čtení i zápis mezi dvěma stránkami PROT_NONE.
 * Jakékoli čtení byť o bajt před ní nebo za ní skončí SIGSEGV.
 */
typedef struct {
    unsigned char *page; /* začátek přístupné stránky */
    size_t size;         /* velikost stránky */
    void *mapping;
    size_t mapping_len;
} guarded_t;

guarded_t guarded_alloc(void);
void guarded_free(guarded_t *g);

bool have_avx2(void);
bool have_sse42(void);

#endif
