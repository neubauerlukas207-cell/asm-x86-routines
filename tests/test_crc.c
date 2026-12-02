/* test_crc.c - CRC-32C (tabulka i instrukce) a CRC-32 IEEE. */
#include "asmx.h"
#include "ref.h"
#include "test.h"
#include "util.h"

#include <string.h>

typedef uint32_t (*crc_fn)(uint32_t, const void *, size_t);

/* Implementace CRC-32C, které tento procesor umí spustit. */
static size_t crc32c_variants(crc_fn out[2]) {
    size_t n = 0;
    out[n++] = asm_crc32c_table;
    if (have_sse42()) {
        out[n++] = asm_crc32c_hw;
    }
    return n;
}

TEST(crc_check_values) {
    /* standardní kontrolní hodnoty pro "123456789" */
    const char *s = "123456789";
    crc_fn fns[2];
    const size_t nf = crc32c_variants(fns);
    for (size_t f = 0; f < nf; f++) {
        CHECK_EQ(fns[f](0, s, 9), 0xE3069283u);
    }
    CHECK_EQ(asm_crc32_ieee_table(0, s, 9), 0xCBF43926u);
    CHECK_EQ(ref_crc32c(0, s, 9), 0xE3069283u);
    CHECK_EQ(ref_crc32_ieee(0, s, 9), 0xCBF43926u);
    CHECK_EQ(ref_crc32c_table(0, s, 9), 0xE3069283u);
}

TEST(crc_all_lengths_and_alignments) {
    crc_fn fns[2];
    const size_t nf = crc32c_variants(fns);
    static unsigned char buf[16 + 300];
    for (size_t off = 0; off < 16; off++) {
        for (size_t n = 0; n <= 300; n++) {
            rng_fill(buf, sizeof buf);
            const uint32_t seed = (uint32_t)rng_u64();
            const uint32_t want = ref_crc32c(seed, buf + off, n);
            for (size_t f = 0; f < nf; f++) {
                CHECK_EQ(fns[f](seed, buf + off, n), want);
            }
            CHECK_EQ(asm_crc32_ieee_table(seed, buf + off, n), ref_crc32_ieee(seed, buf + off, n));
        }
    }
}

TEST(crc_incremental_equals_one_shot) {
    crc_fn fns[3];
    size_t nf = crc32c_variants(fns);
    fns[nf++] = asm_crc32_ieee_table;
    unsigned char buf[1000];
    rng_fill(buf, sizeof buf);
    for (size_t f = 0; f < nf; f++) {
        const uint32_t whole = fns[f](0, buf, sizeof buf);
        for (size_t split = 0; split <= sizeof buf; split += 37) {
            const uint32_t part = fns[f](0, buf, split);
            CHECK_EQ(fns[f](part, buf + split, sizeof buf - split), whole);
        }
    }
}

TEST(crc_empty_buffer_returns_input) {
    crc_fn fns[3];
    size_t nf = crc32c_variants(fns);
    fns[nf++] = asm_crc32_ieee_table;
    for (size_t f = 0; f < nf; f++) {
        CHECK_EQ(fns[f](0, NULL, 0), 0);
        CHECK_EQ(fns[f](0xDEADBEEF, NULL, 0), 0xDEADBEEF);
    }
}

TEST(crc_at_page_edges) {
    crc_fn fns[2];
    const size_t nf = crc32c_variants(fns);
    guarded_t g = guarded_alloc();
    rng_fill(g.page, g.size);
    for (size_t f = 0; f < nf; f++) {
        for (size_t n = 0; n <= 64; n++) {
            const unsigned char *tail = g.page + g.size - n;
            CHECK_EQ(fns[f](0, tail, n), ref_crc32c(0, tail, n));
        }
        CHECK_EQ(fns[f](0, g.page, g.size), ref_crc32c(0, g.page, g.size));
    }
    guarded_free(&g);
}

void suite_crc(void);
void suite_crc(void) {
    RUN(crc_check_values);
    RUN(crc_all_lengths_and_alignments);
    RUN(crc_incremental_equals_one_shot);
    RUN(crc_empty_buffer_returns_input);
    RUN(crc_at_page_edges);
}
