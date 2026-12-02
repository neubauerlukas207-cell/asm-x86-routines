/* test_string.c - strlen, strcmp, memchr proti referenci v C. */
#include "asmx.h"
#include "ref.h"
#include "test.h"
#include "util.h"

#include <stdint.h>
#include <string.h>

static int sign(int x) {
    return (x > 0) - (x < 0);
}

/* ---- strlen ---------------------------------------------------------------- */

TEST(strlen_all_lengths_and_alignments) {
    static char buf[64 + 320];
    for (size_t off = 0; off < 64; off++) {
        for (size_t len = 0; len <= 300; len++) {
            rng_fill_nonzero(buf, sizeof buf);
            buf[off + len] = '\0';
            CHECK_EQ(asm_strlen(buf + off), len);
        }
    }
}

TEST(strlen_high_bytes_are_not_terminators) {
    char s[300];
    for (int k = 0; k < 299; k++) {
        s[k] = (char)(0x80 + k % 128); /* 0x80..0xFF - záporné char */
    }
    s[299] = '\0';
    CHECK_EQ(asm_strlen(s), 299);
    CHECK_EQ(asm_strlen(""), 0);
}

TEST(strlen_at_page_edges) {
    guarded_t g = guarded_alloc();
    memset(g.page, 'a', g.size);
    for (size_t len = 0; len < 100; len++) {
        /* řetězec končí NUL na posledním bajtu stránky */
        char *s = (char *)g.page + g.size - 1 - len;
        s[len] = '\0';
        CHECK_EQ(asm_strlen(s), len);
        s[len] = 'a';
        /* řetězec začíná na začátku stránky (před ní je nepřístupná stránka) */
        g.page[len] = '\0';
        CHECK_EQ(asm_strlen((char *)g.page), len);
        g.page[len] = 'a';
    }
    guarded_free(&g);
}

/* ---- strcmp ---------------------------------------------------------------- */

TEST(strcmp_random_vs_reference) {
    static char a[400], b[400];
    for (int iter = 0; iter < 20000; iter++) {
        const size_t oa = rng_below(32), ob = rng_below(32);
        const size_t prefix = rng_below(300);
        rng_fill_nonzero(a + oa, prefix);
        memcpy(b + ob, a + oa, prefix);
        /* za společným prefixem: konec, nebo náhodný rozdíl */
        a[oa + prefix] = (char)(rng_below(4) == 0 ? 0 : 1 + rng_below(255));
        b[ob + prefix] = (char)(rng_below(4) == 0 ? 0 : 1 + rng_below(255));
        a[oa + prefix + 1] = '\0';
        b[ob + prefix + 1] = '\0';
        CHECK_EQ(sign(asm_strcmp(a + oa, b + ob)), sign(ref_strcmp(a + oa, b + ob)));
    }
}

TEST(strcmp_equal_prefix_and_empty) {
    CHECK_EQ(asm_strcmp("", ""), 0);
    CHECK_EQ(asm_strcmp("hello", "hello"), 0);
    CHECK(asm_strcmp("abc", "abcd") < 0);
    CHECK(asm_strcmp("abcd", "abc") > 0);
    CHECK(asm_strcmp("", "a") < 0);
    CHECK(asm_strcmp("b", "a") > 0);
    CHECK(asm_strcmp("0123456789abcdefX", "0123456789abcdefY") < 0); /* rozdíl ve 2. bloku */
}

TEST(strcmp_compares_unsigned_bytes) {
    CHECK(asm_strcmp("\x80", "\x7f") > 0); /* jako unsigned char, ne signed */
    CHECK(asm_strcmp("a\xff", "a\x01") > 0);
    CHECK_EQ(asm_strcmp("\xff", "\x01"), 0xFF - 0x01);
}

TEST(strcmp_difference_at_every_position) {
    static char a[128], b[128];
    for (size_t off = 0; off < 16; off++) {
        for (size_t pos = 0; pos < 64; pos++) {
            memset(a, 'x', sizeof a);
            memset(b + off, 'x', 70);
            a[64] = '\0';
            b[off + 64] = '\0';
            b[off + pos] = 'y';
            CHECK(asm_strcmp(a, b + off) < 0);
            CHECK(asm_strcmp(b + off, a) > 0);
        }
    }
}

TEST(strcmp_at_page_edges) {
    guarded_t ga = guarded_alloc(), gb = guarded_alloc();
    for (size_t len = 0; len < 80; len++) {
        char *a = (char *)ga.page + ga.size - 1 - len;
        char *b = (char *)gb.page + gb.size - 1 - len;
        memset(a, 'q', len);
        memset(b, 'q', len);
        a[len] = b[len] = '\0';
        CHECK_EQ(asm_strcmp(a, b), 0);
        if (len > 0) {
            b[len - 1] = 'r';
            CHECK(asm_strcmp(a, b) < 0);
        }
        /* jen jeden z řetězců u konce stránky */
        char mid[100];
        memset(mid, 'q', len);
        mid[len] = '\0';
        CHECK_EQ(sign(asm_strcmp(a, mid)), sign(ref_strcmp(a, mid)));
        CHECK_EQ(sign(asm_strcmp(mid, b)), sign(ref_strcmp(mid, b)));
    }
    guarded_free(&ga);
    guarded_free(&gb);
}

/* ---- memchr ---------------------------------------------------------------- */

typedef void *(*memchr_fn)(const void *, int, size_t);

static size_t memchr_variants(memchr_fn out[2]) {
    size_t n = 0;
    out[n++] = asm_memchr_sse2;
    if (have_avx2()) {
        out[n++] = asm_memchr_avx2;
    }
    return n;
}

TEST(memchr_all_lengths_and_alignments) {
    memchr_fn fns[2];
    const size_t nf = memchr_variants(fns);
    static unsigned char buf[64 + 320];
    for (size_t f = 0; f < nf; f++) {
        for (size_t off = 0; off < 64; off++) {
            for (size_t len = 0; len <= 300; len += 1 + len / 32) {
                rng_fill(buf, sizeof buf);
                const int c = (int)rng_below(256);
                if (len > 0 && rng_below(2)) {
                    buf[off + rng_below(len)] = (unsigned char)c; /* zaručená shoda */
                }
                CHECK(fns[f](buf + off, c, len) == ref_memchr(buf + off, c, len));
            }
        }
    }
}

TEST(memchr_finds_first_and_ignores_bytes_outside) {
    memchr_fn fns[2];
    const size_t nf = memchr_variants(fns);
    static unsigned char buf[256];
    for (size_t f = 0; f < nf; f++) {
        for (size_t off = 1; off < 40; off++) {
            for (size_t n = 0; n < 100; n++) {
                memset(buf, 'z', sizeof buf);
                buf[off - 1] = 'k'; /* těsně před oblastí */
                buf[off + n] = 'k'; /* těsně za oblastí */
                CHECK(fns[f](buf + off, 'k', n) == NULL);
                if (n >= 3) {
                    buf[off + n - 1] = 'k';
                    buf[off + n / 2] = 'k';
                    CHECK(fns[f](buf + off, 'k', n) == buf + off + n / 2);
                }
            }
        }
    }
}

TEST(memchr_uses_low_byte_of_c) {
    memchr_fn fns[2];
    const size_t nf = memchr_variants(fns);
    const unsigned char data[] = "....A....\xff...";
    for (size_t f = 0; f < nf; f++) {
        CHECK(fns[f](data, 0x141, sizeof data) == data + 4);
        CHECK(fns[f](data, -1, sizeof data) == data + 9);
        CHECK(fns[f](data, 0, sizeof data) == data + sizeof data - 1);
        CHECK(fns[f](data, 'A', 0) == NULL);
    }
}

TEST(memchr_at_page_edges) {
    memchr_fn fns[2];
    const size_t nf = memchr_variants(fns);
    guarded_t g = guarded_alloc();
    memset(g.page, 7, g.size);
    for (size_t f = 0; f < nf; f++) {
        for (size_t n = 0; n < 130; n++) {
            unsigned char *tail = g.page + g.size - n; /* oblast končí na konci stránky */
            CHECK(fns[f](tail, 9, n) == NULL);
            CHECK(fns[f](g.page, 9, n) == NULL); /* oblast začíná na začátku stránky */
            if (n > 0) {
                tail[n - 1] = 9;
                CHECK(fns[f](tail, 9, n) == tail + n - 1);
                tail[n - 1] = 7;
            }
        }
        CHECK(fns[f](g.page, 7, g.size) == g.page);
    }
    guarded_free(&g);
}

TEST(memchr_huge_n_does_not_overflow) {
    memchr_fn fns[2];
    const size_t nf = memchr_variants(fns);
    char text[] = "find the X here";
    for (size_t f = 0; f < nf; f++) {
        for (size_t off = 0; off < 8; off++) {
            CHECK(fns[f](text + off, 'X', SIZE_MAX) == strchr(text, 'X'));
            CHECK(fns[f](text + off, 'X', SIZE_MAX - 5) == strchr(text, 'X'));
        }
    }
}

void suite_string(void);
void suite_string(void) {
    RUN(strlen_all_lengths_and_alignments);
    RUN(strlen_high_bytes_are_not_terminators);
    RUN(strlen_at_page_edges);
    RUN(strcmp_random_vs_reference);
    RUN(strcmp_equal_prefix_and_empty);
    RUN(strcmp_compares_unsigned_bytes);
    RUN(strcmp_difference_at_every_position);
    RUN(strcmp_at_page_edges);
    RUN(memchr_all_lengths_and_alignments);
    RUN(memchr_finds_first_and_ignores_bytes_outside);
    RUN(memchr_uses_low_byte_of_c);
    RUN(memchr_at_page_edges);
    RUN(memchr_huge_n_does_not_overflow);
}
