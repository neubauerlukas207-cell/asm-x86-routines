/* test_abi.c - dodržení volací konvence a detekce CPU. */
#include "asmx.h"
#include "test.h"
#include "util.h"

#include <string.h>

/* Z tests/abi.asm: zavolá fn(a, b, c) a vrátí masku porušených registrů. */
uint32_t abi_call(const void *fn, uint64_t a, uint64_t b, uint64_t c, uint64_t *ret);
int abi_bad_clobber_rbx(void);

#define U(x) ((uint64_t)(uintptr_t)(x))

/* Převod ukazatele na funkci na const void * pro abi_call (POSIX to garantuje). */
#define FN(f) ((const void *)(uintptr_t)(f))

TEST(abi_checker_detects_clobbered_register) {
    uint64_t ret = 0;
    CHECK_EQ(abi_call(FN(abi_bad_clobber_rbx), 0, 0, 0, &ret), 1); /* bit 0 = RBX */
    CHECK_EQ(ret, 42);
}

TEST(abi_all_routines_preserve_callee_saved_registers) {
    static char text[300];
    static char other[300];
    static unsigned char dst[300];
    static int32_t nums[300];
    static int64_t sortme[300];
    static int64_t sortcopy[300];
    rng_fill_nonzero(text, sizeof text - 1);
    memcpy(other, text, sizeof other);
    other[250] = 'x';
    rng_fill(nums, sizeof nums);
    rng_fill(sortme, sizeof sortme);
    char numbuf[32];

    const struct {
        const char *name;
        const void *fn;
        uint64_t a, b, c;
    } calls[] = {
        {"asm_strlen", FN(asm_strlen), U(text), 0, 0},
        {"asm_memcpy", FN(asm_memcpy), U(dst), U(text), 299},
        {"asm_memcpy (rep)", FN(asm_memcpy), U(sortcopy), U(sortme), sizeof sortme},
        {"asm_memset", FN(asm_memset), U(dst), 0x41, 300},
        {"asm_strcmp", FN(asm_strcmp), U(text), U(other), 0},
        {"asm_memchr_sse2", FN(asm_memchr_sse2), U(text), 0, 300},
        {"asm_sum_i32_scalar", FN(asm_sum_i32_scalar), U(nums), 300, 0},
        {"asm_sum_i32_sse2", FN(asm_sum_i32_sse2), U(nums), 300, 0},
        {"asm_qsort_i64", FN(asm_qsort_i64), U(sortme), 300, 0},
        {"asm_i64toa", FN(asm_i64toa), (uint64_t)INT64_MIN, U(numbuf), 0},
        {"asm_atoi64", FN(asm_atoi64), U("  -12345"), 0, 0},
        {"asm_crc32c_table", FN(asm_crc32c_table), 0, U(text), 300},
        {"asm_crc32_ieee_table", FN(asm_crc32_ieee_table), 0, U(text), 300},
        {"asm_cpu_features", FN(asm_cpu_features), 0, 0, 0},
        /* tyto jen pokud je CPU umí (viz níže) */
        {"asm_memchr_avx2", FN(asm_memchr_avx2), U(text), 0, 300},
        {"asm_sum_i32_avx2", FN(asm_sum_i32_avx2), U(nums), 300, 0},
        {"asm_crc32c_hw", FN(asm_crc32c_hw), 0, U(text), 300},
    };
    for (size_t k = 0; k < sizeof calls / sizeof calls[0]; k++) {
        if ((calls[k].fn == FN(asm_memchr_avx2) || calls[k].fn == FN(asm_sum_i32_avx2)) &&
            !have_avx2()) {
            continue;
        }
        if (calls[k].fn == FN(asm_crc32c_hw) && !have_sse42()) {
            continue;
        }
        uint64_t ret = 0;
        const uint32_t bad = abi_call(calls[k].fn, calls[k].a, calls[k].b, calls[k].c, &ret);
        if (bad != 0) {
            test_fail(__FILE__, __LINE__, calls[k].name);
        }
        CHECK_EQ(bad, 0);
    }
    CHECK_STR(numbuf, "-9223372036854775808");
}

TEST(abi_results_through_harness_match_direct_calls) {
    uint64_t ret = 0;
    abi_call(FN(asm_strlen), U("hello, world"), 0, 0, &ret);
    CHECK_EQ(ret, 12);
    abi_call(FN(asm_atoi64), U("  -12345"), 0, 0, &ret);
    CHECK_EQ((int64_t)ret, -12345);
    abi_call(FN(asm_crc32c_table), 0, U("123456789"), 9, &ret);
    CHECK_EQ((uint32_t)ret, 0xE3069283u);
}

TEST(cpu_features_match_compiler_builtin) {
    __builtin_cpu_init();
    CHECK_EQ(have_sse42(), __builtin_cpu_supports("sse4.2") != 0);
    CHECK_EQ(have_avx2(), __builtin_cpu_supports("avx2") != 0);
    CHECK_EQ(asm_cpu_features() & ~3u, 0);
}

void suite_abi(void);
void suite_abi(void) {
    RUN(abi_checker_detects_clobbered_register);
    RUN(abi_all_routines_preserve_callee_saved_registers);
    RUN(abi_results_through_harness_match_direct_calls);
    RUN(cpu_features_match_compiler_builtin);
}
