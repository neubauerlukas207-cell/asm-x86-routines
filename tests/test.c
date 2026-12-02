/* test.c - běh testů a hlášení chyb. */
#include "test.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failed_checks = 0;
static int tests_run = 0;
static int tests_failed = 0;
static const char *filter = NULL;

void test_fail(const char *file, int line, const char *expr) {
    failed_checks++;
    if (failed_checks < 50) {
        fprintf(stderr, "    %s:%d: CHECK(%s) failed\n", file, line, expr);
    }
}

void test_fail_eq(const char *file, int line, const char *a_expr, const char *b_expr, long long a,
                  long long b) {
    failed_checks++;
    if (failed_checks < 50) {
        fprintf(stderr, "    %s:%d: %s == %s failed: %lld (0x%llX) != %lld (0x%llX)\n", file, line,
                a_expr, b_expr, a, (unsigned long long)a, b, (unsigned long long)b);
    }
}

void test_fail_str(const char *file, int line, const char *a_expr, const char *a, const char *b) {
    failed_checks++;
    if (failed_checks < 50) {
        fprintf(stderr, "    %s:%d: %s: \"%s\" != \"%s\"\n", file, line, a_expr, a ? a : "(null)",
                b ? b : "(null)");
    }
}

bool test_streq(const char *a, const char *b) {
    return a && b && strcmp(a, b) == 0;
}

void test_run(const char *name, void (*fn)(void)) {
    if (filter && !strstr(name, filter)) {
        return;
    }
    const int before = failed_checks;
    fn();
    tests_run++;
    if (failed_checks != before) {
        tests_failed++;
        fprintf(stderr, "FAIL %s (%d failed checks)\n", name, failed_checks - before);
    } else {
        printf("ok   %s\n", name);
    }
}

void suite_string(void);
void suite_memory(void);
void suite_numeric(void);
void suite_crc(void);
void suite_abi(void);

int main(int argc, char **argv) {
    if (argc > 1) {
        filter = argv[1];
    }
    const char *seed_env = getenv("ASMX_SEED");
    const uint64_t seed = seed_env ? strtoull(seed_env, NULL, 0) : 20261202u;
    rng_seed(seed);
    printf("seed %llu (ASMX_SEED=...), AVX2 %s, SSE4.2 %s\n\n", (unsigned long long)seed,
           have_avx2() ? "yes" : "no", have_sse42() ? "yes" : "no");

    suite_string();
    suite_memory();
    suite_numeric();
    suite_crc();
    suite_abi();
    printf("\n%d tests, %d failed\n", tests_run, tests_failed);
    return tests_failed == 0 && tests_run > 0 ? 0 : 1;
}
