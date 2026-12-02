/* test_memory.c - memcpy a memset: všechny délky, zarovnání, okraje stránek. */
#include "asmx.h"
#include "ref.h"
#include "test.h"
#include "util.h"

#include <stdlib.h>
#include <string.h>

#define CANARY 0xA5
#define PAD    64

/* Délky, na kterých se mění cesta v kódu: 0-16, kolem 16 B bloků a prahu rep movsb. */
static const size_t BIG_SIZES[] = {255, 256, 257, 1023, 2047, 2048, 2049, 4095, 4096, 10000, 65539};

static bool untouched(const unsigned char *p, size_t n) {
    for (size_t k = 0; k < n; k++) {
        if (p[k] != CANARY) {
            return false;
        }
    }
    return true;
}

static void check_memcpy(size_t n, size_t src_off, size_t dst_off) {
    unsigned char *src = malloc(n + PAD);
    unsigned char *dst = malloc(n + 2 * PAD);
    rng_fill(src, n + PAD);
    memset(dst, CANARY, n + 2 * PAD);
    void *ret = asm_memcpy(dst + PAD + dst_off, src + src_off, n);
    CHECK(ret == dst + PAD + dst_off);
    CHECK(memcmp(dst + PAD + dst_off, src + src_off, n) == 0);
    CHECK(untouched(dst, PAD + dst_off));                     /* nic před cílem */
    CHECK(untouched(dst + PAD + dst_off + n, PAD - dst_off)); /* nic za cílem */
    free(src);
    free(dst);
}

TEST(memcpy_small_sizes_all_alignments) {
    for (size_t n = 0; n <= 300; n++) {
        for (size_t so = 0; so < 16; so++) {
            for (size_t d = 0; d < 16; d++) {
                check_memcpy(n, so, d);
            }
        }
    }
}

TEST(memcpy_large_sizes) {
    for (size_t k = 0; k < sizeof BIG_SIZES / sizeof BIG_SIZES[0]; k++) {
        for (size_t off = 0; off < 16; off += 5) {
            check_memcpy(BIG_SIZES[k], off, 15 - off);
        }
    }
    check_memcpy(1u << 20, 3, 7);
}

TEST(memcpy_at_page_edges) {
    guarded_t gs = guarded_alloc(), gd = guarded_alloc();
    rng_fill(gs.page, gs.size);
    for (size_t n = 0; n <= 80; n++) {
        /* zdroj i cíl končí na konci stránky */
        unsigned char *src = gs.page + gs.size - n;
        unsigned char *dst = gd.page + gd.size - n;
        asm_memcpy(dst, src, n);
        CHECK(memcmp(dst, src, n) == 0);
        /* zdroj i cíl začínají na začátku stránky */
        asm_memcpy(gd.page, gs.page, n);
        CHECK(memcmp(gd.page, gs.page, n) == 0);
    }
    asm_memcpy(gd.page, gs.page, gs.size); /* celá stránka (cesta rep movsb) */
    CHECK(memcmp(gd.page, gs.page, gs.size) == 0);
    guarded_free(&gs);
    guarded_free(&gd);
}

static void check_memset(size_t n, size_t off, int c) {
    unsigned char *buf = malloc(n + 2 * PAD);
    memset(buf, CANARY, n + 2 * PAD);
    unsigned char *expect = malloc(n + 1);
    ref_memset(expect, c, n);
    void *ret = asm_memset(buf + PAD + off, c, n);
    CHECK(ret == buf + PAD + off);
    CHECK(memcmp(buf + PAD + off, expect, n) == 0);
    CHECK(untouched(buf, PAD + off));
    CHECK(untouched(buf + PAD + off + n, PAD - off));
    free(buf);
    free(expect);
}

TEST(memset_small_sizes_all_alignments) {
    static const int values[] = {0x00, 0xFF, 0x5A, -1, 0x1A5}; /* -1 a 0x1A5: jen spodní bajt */
    for (size_t v = 0; v < sizeof values / sizeof values[0]; v++) {
        for (size_t n = 0; n <= 300; n++) {
            for (size_t off = 0; off < 16; off++) {
                check_memset(n, off, values[v]);
            }
        }
    }
}

TEST(memset_large_sizes) {
    for (size_t k = 0; k < sizeof BIG_SIZES / sizeof BIG_SIZES[0]; k++) {
        check_memset(BIG_SIZES[k], k % 16, (int)k + 1);
    }
    check_memset(1u << 20, 9, 0x3C);
}

TEST(memset_at_page_edges) {
    guarded_t g = guarded_alloc();
    for (size_t n = 0; n <= 80; n++) {
        memset(g.page, 0, g.size);
        asm_memset(g.page + g.size - n, 0x77, n);
        asm_memset(g.page, 0x66, n);
        for (size_t k = 0; k < n; k++) {
            CHECK_EQ(g.page[g.size - 1 - k], 0x77);
            CHECK_EQ(g.page[k], 0x66);
        }
        CHECK_EQ(g.page[n], 0);
        CHECK_EQ(g.page[g.size - 1 - n], 0);
    }
    asm_memset(g.page, 0x11, g.size);
    CHECK_EQ(g.page[0], 0x11);
    CHECK_EQ(g.page[g.size - 1], 0x11);
    guarded_free(&g);
}

void suite_memory(void);
void suite_memory(void) {
    RUN(memcpy_small_sizes_all_alignments);
    RUN(memcpy_large_sizes);
    RUN(memcpy_at_page_edges);
    RUN(memset_small_sizes_all_alignments);
    RUN(memset_large_sizes);
    RUN(memset_at_page_edges);
}
