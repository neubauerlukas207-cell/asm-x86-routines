/*
 * bench.c - srovnání asm rutin s referencí v C a s glibc.
 *
 * Každé měření se nejdřív zkalibruje na ~20 ms, pak se spustí 5x a bere se
 * nejlepší čas (nejméně ovlivněný šumem). Výstup je Markdown tabulka, CI ji
 * zapisuje do souhrnu běhu.
 */
#define _POSIX_C_SOURCE 200809L

#include "asmx.h"
#include "ref.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef union {
    size_t (*strlen_fn)(const char *);
    void *(*memcpy_fn)(void *, const void *, size_t);
    void *(*memset_fn)(void *, int, size_t);
    int (*strcmp_fn)(const char *, const char *);
    void *(*memchr_fn)(const void *, int, size_t);
    int64_t (*sum_fn)(const int32_t *, size_t);
    void (*sort_fn)(int64_t *, size_t);
    size_t (*itoa_fn)(int64_t, char *);
    int64_t (*atoi_fn)(const char *);
    uint32_t (*crc_fn)(uint32_t, const void *, size_t);
} fnptr_t;

typedef struct {
    fnptr_t f;
    void *a;
    void *b;
    size_t n;
} job_t;

typedef void (*body_t)(const job_t *);

static volatile uint64_t sink;

static double now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

/* Vrací nejlepší čas jednoho volání v nanosekundách. */
static double measure(body_t body, const job_t *job) {
    size_t iters = 1;
    for (;;) {
        const double t0 = now();
        for (size_t k = 0; k < iters; k++) {
            body(job);
        }
        if (now() - t0 > 0.02) {
            break;
        }
        iters *= 2;
    }
    double best = 1e30;
    for (int s = 0; s < 5; s++) {
        const double t0 = now();
        for (size_t k = 0; k < iters; k++) {
            body(job);
        }
        const double t = (now() - t0) / (double)iters;
        best = t < best ? t : best;
    }
    return best * 1e9;
}

/* ---- těla měření --------------------------------------------------------- */

#define NOINLINE __attribute__((noinline))

static NOINLINE void run_strlen(const job_t *j) {
    sink += j->f.strlen_fn(j->a);
}
static NOINLINE void run_memcpy(const job_t *j) {
    sink += (uintptr_t)j->f.memcpy_fn(j->a, j->b, j->n);
}
static NOINLINE void run_memset(const job_t *j) {
    sink += (uintptr_t)j->f.memset_fn(j->a, 0x5A, j->n);
}
static NOINLINE void run_strcmp(const job_t *j) {
    sink += (uint64_t)j->f.strcmp_fn(j->a, j->b);
}
static NOINLINE void run_memchr(const job_t *j) {
    sink += (uintptr_t)j->f.memchr_fn(j->a, 0xEE, j->n);
}
static NOINLINE void run_sum(const job_t *j) {
    sink += (uint64_t)j->f.sum_fn(j->a, j->n);
}
static NOINLINE void run_sort(const job_t *j) {
    memcpy(j->a, j->b, j->n * sizeof(int64_t)); /* pokaždé stejná neseřazená data */
    j->f.sort_fn(j->a, j->n);
    sink += (uint64_t)((int64_t *)j->a)[j->n / 2];
}
static NOINLINE void run_itoa(const job_t *j) {
    const int64_t *values = j->b;
    char buf[32];
    for (size_t k = 0; k < j->n; k++) {
        sink += j->f.itoa_fn(values[k], buf);
    }
}
static NOINLINE void run_atoi(const job_t *j) {
    char *const *strings = j->b;
    for (size_t k = 0; k < j->n; k++) {
        sink += (uint64_t)j->f.atoi_fn(strings[k]);
    }
}
static NOINLINE void run_crc(const job_t *j) {
    sink += j->f.crc_fn(0, j->a, j->n);
}

/* ---- obaly pro libc se stejnou signaturou ------------------------------------- */

static int cmp_i64(const void *a, const void *b) {
    const int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}
static void libc_sort(int64_t *a, size_t n) {
    qsort(a, n, sizeof *a, cmp_i64);
}
static size_t libc_itoa(int64_t v, char *buf) {
    return (size_t)snprintf(buf, 32, "%" PRId64, v);
}
static int64_t libc_atoi(const char *s) {
    return (int64_t)strtoll(s, NULL, 10);
}

/* ---- výstup -------------------------------------------------------------- */

typedef enum { UNIT_GBPS, UNIT_NS, UNIT_MS } unit_t;

/* Výsledek jedné buňky: ns na volání (0 = nepoužito). */
static void cell(double ns, double bytes, size_t per_call, unit_t unit) {
    if (ns <= 0) {
        printf(" – |");
    } else if (unit == UNIT_GBPS) {
        printf(" %.2f GB/s |", bytes / ns);
    } else if (unit == UNIT_NS) {
        printf(" %.1f ns |", ns / (double)per_call);
    } else {
        printf(" %.2f ms |", ns / 1e6);
    }
}

static void row(const char *name, const char *size, unit_t unit, double bytes, size_t per_call,
                double c, double as, double as2, double libc) {
    printf("| %s | %s |", name, size);
    cell(c, bytes, per_call, unit);
    cell(as, bytes, per_call, unit);
    cell(as2, bytes, per_call, unit);
    cell(libc, bytes, per_call, unit);
    const double best_asm = as2 > 0 && as2 < as ? as2 : as;
    printf(" **%.1f×** |\n", c / best_asm);
}

static double run(body_t body, job_t job) {
    return measure(body, &job);
}

static void print_cpu(void) {
    FILE *f = fopen("/proc/cpuinfo", "r");
    char line[256];
    while (f && fgets(line, sizeof line, f)) {
        if (strncmp(line, "model name", 10) == 0) {
            const char *colon = strchr(line, ':');
            line[strcspn(line, "\n")] = '\0';
            printf("CPU: %s, ", colon ? colon + 2 : line);
            break;
        }
    }
    if (f) {
        fclose(f);
    }
    printf("překladač: %s, AVX2: %s\n\n", __VERSION__,
           (asm_cpu_features() & ASMX_CPU_AVX2) ? "ano" : "ne");
}

int main(void) {
    const bool avx2 = (asm_cpu_features() & ASMX_CPU_AVX2) != 0;
    const bool sse42 = (asm_cpu_features() & ASMX_CPU_SSE42) != 0;
    print_cpu();
    printf("| Rutina | Velikost | C | asm | asm AVX2 / HW | glibc | asm vs C |\n");
    printf("|---|---|---:|---:|---:|---:|---:|\n");

    enum { BIG = 16 * 1024 };
    char *s1 = malloc(BIG + 64), *s2 = malloc(BIG + 64);
    memset(s1, 'a', BIG + 64);
    memset(s2, 'a', BIG + 64);
    const size_t sizes[] = {64, BIG};
    const char *size_names[] = {"64 B", "16 KiB"};

    for (int k = 0; k < 2; k++) {
        const size_t n = sizes[k];
        s1[n] = s2[n] = '\0';
        job_t j = {.a = s1, .b = s2, .n = n};
        fnptr_t c = {.strlen_fn = ref_strlen}, a = {.strlen_fn = asm_strlen},
                l = {.strlen_fn = strlen};
        j.f = c;
        const double tc = run(run_strlen, j);
        j.f = a;
        const double ta = run(run_strlen, j);
        j.f = l;
        const double tl = run(run_strlen, j);
        row("strlen", size_names[k], UNIT_GBPS, (double)n, 1, tc, ta, 0, tl);

        j.f.strcmp_fn = ref_strcmp;
        const double sc = run(run_strcmp, j);
        j.f.strcmp_fn = asm_strcmp;
        const double sa = run(run_strcmp, j);
        j.f.strcmp_fn = strcmp;
        const double sl = run(run_strcmp, j);
        row("strcmp", size_names[k], UNIT_GBPS, (double)n, 1, sc, sa, 0, sl);
        s1[n] = s2[n] = 'a';
    }

    for (int k = 0; k < 2; k++) {
        const size_t n = sizes[k];
        job_t j = {.a = s1, .b = s2, .n = n};
        j.f.memcpy_fn = ref_memcpy;
        const double cc = run(run_memcpy, j);
        j.f.memcpy_fn = asm_memcpy;
        const double ca = run(run_memcpy, j);
        j.f.memcpy_fn = memcpy;
        const double cl = run(run_memcpy, j);
        row("memcpy", size_names[k], UNIT_GBPS, (double)n, 1, cc, ca, 0, cl);

        j.f.memset_fn = ref_memset;
        const double mc = run(run_memset, j);
        j.f.memset_fn = asm_memset;
        const double ma = run(run_memset, j);
        j.f.memset_fn = memset;
        const double ml = run(run_memset, j);
        row("memset", size_names[k], UNIT_GBPS, (double)n, 1, mc, ma, 0, ml);

        memset(s1, 'a', BIG + 64); /* hledaný bajt 0xEE v datech není */
        j.f.memchr_fn = ref_memchr;
        const double hc = run(run_memchr, j);
        j.f.memchr_fn = asm_memchr_sse2;
        const double ha = run(run_memchr, j);
        double h2 = 0;
        if (avx2) {
            j.f.memchr_fn = asm_memchr_avx2;
            h2 = run(run_memchr, j);
        }
        j.f.memchr_fn = memchr;
        const double hl = run(run_memchr, j);
        row("memchr", size_names[k], UNIT_GBPS, (double)n, 1, hc, ha, h2, hl);
    }

    {
        const size_t n = BIG / 4;
        int32_t *nums = malloc(n * sizeof *nums);
        for (size_t k = 0; k < n; k++) {
            nums[k] = (int32_t)(k * 2654435761u);
        }
        job_t j = {.a = nums, .n = n};
        j.f.sum_fn = ref_sum_i32;
        const double c = run(run_sum, j);
        j.f.sum_fn = asm_sum_i32_sse2;
        const double a = run(run_sum, j);
        double a2 = 0;
        if (avx2) {
            j.f.sum_fn = asm_sum_i32_avx2;
            a2 = run(run_sum, j);
        }
        row("součet int32", "16 KiB", UNIT_GBPS, (double)(n * 4), 1, c, a, a2, 0);
        free(nums);
    }

    {
        const size_t n = 100000;
        int64_t *orig = malloc(n * sizeof *orig), *work = malloc(n * sizeof *work);
        uint64_t x = 88172645463325252ull;
        for (size_t k = 0; k < n; k++) {
            x ^= x << 13;
            x ^= x >> 7;
            x ^= x << 17;
            orig[k] = (int64_t)x;
        }
        job_t j = {.a = work, .b = orig, .n = n};
        j.f.sort_fn = ref_qsort_i64;
        const double c = run(run_sort, j);
        j.f.sort_fn = asm_qsort_i64;
        const double a = run(run_sort, j);
        j.f.sort_fn = libc_sort;
        const double l = run(run_sort, j);
        row("quicksort int64", "100 000 prvků", UNIT_MS, 0, 1, c, a, 0, l);
        free(orig);
        free(work);
    }

    {
        enum { N = 1000 };
        static int64_t values[N];
        static char storage[N][24];
        static char *strings[N];
        uint64_t x = 12345;
        for (size_t k = 0; k < N; k++) {
            x = x * 6364136223846793005ull + 1442695040888963407ull;
            values[k] = (int64_t)(x >> (k % 63 + 1)) * ((k % 2) ? -1 : 1); /* různé délky */
            asm_i64toa(values[k], storage[k]);
            strings[k] = storage[k];
        }
        job_t j = {.b = values, .n = N};
        j.f.itoa_fn = ref_i64toa;
        const double c = run(run_itoa, j);
        j.f.itoa_fn = asm_i64toa;
        const double a = run(run_itoa, j);
        j.f.itoa_fn = libc_itoa;
        const double l = run(run_itoa, j);
        row("itoa (int64 → text)", "1 číslo", UNIT_NS, 0, N, c, a, 0, l);

        j.b = strings;
        j.f.atoi_fn = ref_atoi64;
        const double c2 = run(run_atoi, j);
        j.f.atoi_fn = asm_atoi64;
        const double a2 = run(run_atoi, j);
        j.f.atoi_fn = libc_atoi;
        const double l2 = run(run_atoi, j);
        row("atoi (text → int64)", "1 číslo", UNIT_NS, 0, N, c2, a2, 0, l2);
    }

    {
        job_t j = {.a = s1, .n = BIG};
        j.f.crc_fn = ref_crc32c_table;
        const double c = run(run_crc, j);
        j.f.crc_fn = asm_crc32c_table;
        const double a = run(run_crc, j);
        double hw = 0;
        if (sse42) {
            j.f.crc_fn = asm_crc32c_hw;
            hw = run(run_crc, j);
        }
        row("CRC-32C", "16 KiB", UNIT_GBPS, (double)BIG, 1, c, a, hw, 0);
    }

    printf("\nC = referenční implementace v `ref/ref.c` (gcc -O2 bez náhrad za volání libc),"
           " asm AVX2 / HW = varianta s AVX2, u CRC instrukce `crc32`.\n");
    free(s1);
    free(s2);
    return 0;
}
