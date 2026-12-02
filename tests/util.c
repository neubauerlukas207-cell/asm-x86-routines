/* util.c - pomocné funkce pro testy. */
#define _DEFAULT_SOURCE
#include "util.h"

#include "asmx.h"

#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

static uint64_t rng_state = 1;

void rng_seed(uint64_t seed) {
    rng_state = seed ? seed : 1;
}

/* xorshift64* */
uint64_t rng_u64(void) {
    rng_state ^= rng_state >> 12;
    rng_state ^= rng_state << 25;
    rng_state ^= rng_state >> 27;
    return rng_state * 0x2545F4914F6CDD1Dull;
}

uint64_t rng_below(uint64_t n) {
    return n ? rng_u64() % n : 0;
}

void rng_fill(void *buf, size_t n) {
    unsigned char *p = buf;
    for (size_t k = 0; k < n; k++) {
        p[k] = (unsigned char)(rng_u64() >> 56);
    }
}

void rng_fill_nonzero(void *buf, size_t n) {
    unsigned char *p = buf;
    for (size_t k = 0; k < n; k++) {
        p[k] = (unsigned char)(1 + rng_below(255));
    }
}

guarded_t guarded_alloc(void) {
    guarded_t g;
    g.size = (size_t)sysconf(_SC_PAGESIZE);
    g.mapping_len = 3 * g.size;
    g.mapping = mmap(NULL, g.mapping_len, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (g.mapping == MAP_FAILED) {
        perror("mmap");
        exit(2);
    }
    g.page = (unsigned char *)g.mapping + g.size;
    if (mprotect(g.page, g.size, PROT_READ | PROT_WRITE) != 0) {
        perror("mprotect");
        exit(2);
    }
    return g;
}

void guarded_free(guarded_t *g) {
    munmap(g->mapping, g->mapping_len);
    g->mapping = NULL;
    g->page = NULL;
}

bool have_avx2(void) {
    return (asm_cpu_features() & ASMX_CPU_AVX2) != 0;
}

bool have_sse42(void) {
    return (asm_cpu_features() & ASMX_CPU_SSE42) != 0;
}
