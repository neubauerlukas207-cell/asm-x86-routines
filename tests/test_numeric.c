/* test_numeric.c - součty, řazení, převody čísel. */
#include "asmx.h"
#include "ref.h"
#include "test.h"
#include "util.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- součet ------------------------------------------------------------------ */

typedef int64_t (*sum_fn)(const int32_t *, size_t);

static size_t sum_variants(sum_fn out[3]) {
    size_t n = 0;
    out[n++] = asm_sum_i32_scalar;
    out[n++] = asm_sum_i32_sse2;
    if (have_avx2()) {
        out[n++] = asm_sum_i32_avx2;
    }
    return n;
}

TEST(sum_random_all_lengths_and_alignments) {
    sum_fn fns[3];
    const size_t nf = sum_variants(fns);
    static int32_t buf[8 + 300];
    for (size_t off = 0; off < 8; off++) { /* posun o 4 B = nezarovnané načítání */
        for (size_t n = 0; n <= 300; n++) {
            rng_fill(buf, sizeof buf);
            const int64_t expect = ref_sum_i32(buf + off, n);
            for (size_t f = 0; f < nf; f++) {
                CHECK_EQ(fns[f](buf + off, n), expect);
            }
        }
    }
}

TEST(sum_extremes_do_not_overflow) {
    sum_fn fns[3];
    const size_t nf = sum_variants(fns);
    static int32_t buf[1003];
    for (size_t k = 0; k < 1003; k++) {
        buf[k] = INT32_MAX;
    }
    for (size_t f = 0; f < nf; f++) {
        CHECK_EQ(fns[f](buf, 1003), (int64_t)INT32_MAX * 1003);
    }
    for (size_t k = 0; k < 1003; k++) {
        buf[k] = INT32_MIN;
    }
    for (size_t f = 0; f < nf; f++) {
        CHECK_EQ(fns[f](buf, 1003), (int64_t)INT32_MIN * 1003);
    }
    for (size_t k = 0; k < 1003; k++) {
        buf[k] = (k % 2) ? INT32_MIN : INT32_MAX;
    }
    for (size_t f = 0; f < nf; f++) {
        CHECK_EQ(fns[f](buf, 1003), (int64_t)INT32_MAX * 502 + (int64_t)INT32_MIN * 501);
        CHECK_EQ(fns[f](buf, 0), 0);
    }
}

TEST(sum_large_array) {
    sum_fn fns[3];
    const size_t nf = sum_variants(fns);
    const size_t n = 1000003;
    int32_t *a = malloc(n * sizeof *a);
    rng_fill(a, n * sizeof *a);
    const int64_t expect = ref_sum_i32(a, n);
    for (size_t f = 0; f < nf; f++) {
        CHECK_EQ(fns[f](a, n), expect);
    }
    free(a);
}

/* ---- quicksort --------------------------------------------------------------- */

static int cmp_i64(const void *a, const void *b) {
    const int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

/* Seřadí kopii přes asm i přes qsort z libc a porovná; okolí pole se nesmí změnit. */
static void check_sort(const int64_t *data, size_t n) {
    int64_t *a = malloc((n + 2) * sizeof *a);
    int64_t *b = malloc((n + 1) * sizeof *b);
    a[0] = 0x0BADC0DE;
    a[n + 1] = 0x0BADC0DE;
    memcpy(a + 1, data, n * sizeof *a);
    memcpy(b, data, n * sizeof *b);
    asm_qsort_i64(a + 1, n);
    qsort(b, n, sizeof *b, cmp_i64);
    CHECK(memcmp(a + 1, b, n * sizeof *a) == 0);
    CHECK_EQ(a[0], 0x0BADC0DE);
    CHECK_EQ(a[n + 1], 0x0BADC0DE);
    free(a);
    free(b);
}

TEST(qsort_random_small_sizes) {
    int64_t data[300] = {0};
    for (size_t n = 0; n <= 300; n++) {
        for (size_t k = 0; k < n; k++) {
            data[k] = (int64_t)rng_u64();
        }
        check_sort(data, n);
        for (size_t k = 0; k < n; k++) {
            data[k] = (int64_t)rng_below(5) - 2; /* hodně duplicit */
        }
        check_sort(data, n);
    }
}

TEST(qsort_adversarial_patterns) {
    const size_t sizes[] = {17, 1000, 10007};
    for (size_t s = 0; s < 3; s++) {
        const size_t n = sizes[s];
        int64_t *d = malloc(n * sizeof *d);
        for (size_t k = 0; k < n; k++) {
            d[k] = (int64_t)k; /* seřazené */
        }
        check_sort(d, n);
        for (size_t k = 0; k < n; k++) {
            d[k] = (int64_t)(n - k); /* obrácené */
        }
        check_sort(d, n);
        for (size_t k = 0; k < n; k++) {
            d[k] = 42; /* vše stejné */
        }
        check_sort(d, n);
        for (size_t k = 0; k < n; k++) {
            d[k] = (int64_t)(k < n / 2 ? k : n - k); /* "varhany" */
        }
        check_sort(d, n);
        for (size_t k = 0; k < n; k++) {
            d[k] = (k % 3 == 0) ? INT64_MIN : (k % 3 == 1) ? INT64_MAX : 0; /* krajní hodnoty */
        }
        check_sort(d, n);
        free(d);
    }
}

TEST(qsort_large_random) {
    const size_t n = 200000;
    int64_t *d = malloc(n * sizeof *d);
    for (size_t k = 0; k < n; k++) {
        d[k] = (int64_t)rng_u64();
    }
    check_sort(d, n);
    free(d);
}

TEST(qsort_matches_c_reference) {
    int64_t a[500], b[500];
    for (size_t k = 0; k < 500; k++) {
        a[k] = b[k] = (int64_t)rng_below(1000);
    }
    asm_qsort_i64(a, 500);
    ref_qsort_i64(b, 500);
    CHECK(memcmp(a, b, sizeof a) == 0);
}

/* ---- itoa ------------------------------------------------------------------- */

/* Náhodné číslo s rovnoměrně rozloženým počtem číslic, obě znaménka. */
static int64_t random_i64(void) {
    const uint64_t u = rng_u64() >> rng_below(64);
    return rng_below(2) ? (int64_t)u : (int64_t)(0 - u);
}

static void check_itoa(int64_t v) {
    char got[32], want[32];
    memset(got, 'Z', sizeof got);
    const size_t len = asm_i64toa(v, got);
    snprintf(want, sizeof want, "%" PRId64, v);
    CHECK_STR(got, want);
    CHECK_EQ(len, strlen(want));
    CHECK_EQ(got[len + 1], 'Z'); /* nic za koncovou nulou */
}

TEST(itoa_known_values) {
    static const int64_t values[] = {
        0,          1,          -1, 9, 10, -10, 99, 100, INT64_MAX, INT64_MIN, INT64_MIN + 1,
        4294967295, -4294967296};
    for (size_t k = 0; k < sizeof values / sizeof values[0]; k++) {
        check_itoa(values[k]);
    }
    int64_t p = 1;
    for (int e = 0; e <= 18; e++) { /* mocniny deseti a sousedé */
        check_itoa(p);
        check_itoa(p - 1);
        check_itoa(p + 1);
        check_itoa(-p);
        if (e < 18) {
            p *= 10;
        }
    }
}

TEST(itoa_random) {
    for (int k = 0; k < 100000; k++) {
        check_itoa(random_i64());
    }
    char buf[32];
    CHECK_EQ(asm_i64toa(-123, buf), 4);
    CHECK_STR(buf, "-123");
}

/* ---- atoi ------------------------------------------------------------------- */

static int64_t libc_strtoll(const char *s) {
    errno = 0;
    return (int64_t)strtoll(s, NULL, 10);
}

TEST(atoi_matches_strtoll_on_edge_cases) {
    static const char *const cases[] = {
        "0",
        "42",
        "-42",
        "+42",
        "   \t\n\v\f\r 17",
        "12abc",
        "abc",
        "",
        "-",
        "+",
        "+-5",
        "--5",
        " - 5",
        "0x1F",
        "007",
        "-0",
        "9223372036854775807",
        "9223372036854775808",
        "-9223372036854775808",
        "-9223372036854775809",
        "99999999999999999999999999",
        "-99999999999999999999999999",
        "18446744073709551616",
        "1844674407370955161",
        "  +000000000000000000000000000000123",
        "\x80"
        "5",
    };
    for (size_t k = 0; k < sizeof cases / sizeof cases[0]; k++) {
        const int64_t want = libc_strtoll(cases[k]);
        const int64_t got = asm_atoi64(cases[k]);
        if (got != want) {
            fprintf(stderr, "    input \"%s\"\n", cases[k]);
        }
        CHECK_EQ(got, want);
        CHECK_EQ(ref_atoi64(cases[k]), want);
    }
}

TEST(atoi_roundtrip_with_itoa) {
    char buf[64];
    for (int k = 0; k < 100000; k++) {
        const int64_t v = random_i64();
        asm_i64toa(v, buf);
        CHECK_EQ(asm_atoi64(buf), v);
    }
}

TEST(atoi_random_strings_vs_strtoll) {
    static const char alphabet[] = " \t+-0123456789912345x";
    char s[40];
    for (int k = 0; k < 200000; k++) {
        const size_t len = rng_below(sizeof s - 1);
        for (size_t i = 0; i < len; i++) {
            s[i] = alphabet[rng_below(sizeof alphabet - 1)];
        }
        s[len] = '\0';
        CHECK_EQ(asm_atoi64(s), libc_strtoll(s));
    }
}

void suite_numeric(void);
void suite_numeric(void) {
    RUN(sum_random_all_lengths_and_alignments);
    RUN(sum_extremes_do_not_overflow);
    RUN(sum_large_array);
    RUN(qsort_random_small_sizes);
    RUN(qsort_adversarial_patterns);
    RUN(qsort_large_random);
    RUN(qsort_matches_c_reference);
    RUN(itoa_known_values);
    RUN(itoa_random);
    RUN(atoi_matches_strtoll_on_edge_cases);
    RUN(atoi_roundtrip_with_itoa);
    RUN(atoi_random_strings_vs_strtoll);
}
