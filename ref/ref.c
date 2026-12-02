/* ref.c - referenční implementace v C (viz ref.h). */
#include "ref.h"

#include <stdbool.h>

size_t ref_strlen(const char *s) {
    size_t n = 0;
    while (s[n] != '\0') {
        n++;
    }
    return n;
}

void *ref_memcpy(void *dst, const void *src, size_t n) {
    unsigned char *d = dst;
    const unsigned char *s = src;
    for (size_t k = 0; k < n; k++) {
        d[k] = s[k];
    }
    return dst;
}

void *ref_memset(void *dst, int c, size_t n) {
    unsigned char *d = dst;
    for (size_t k = 0; k < n; k++) {
        d[k] = (unsigned char)c;
    }
    return dst;
}

int ref_strcmp(const char *a, const char *b) {
    const unsigned char *x = (const unsigned char *)a;
    const unsigned char *y = (const unsigned char *)b;
    while (*x != '\0' && *x == *y) {
        x++;
        y++;
    }
    return (int)*x - (int)*y;
}

void *ref_memchr(const void *s, int c, size_t n) {
    const unsigned char *p = s;
    for (size_t k = 0; k < n; k++) {
        if (p[k] == (unsigned char)c) {
            return (void *)(p + k);
        }
    }
    return NULL;
}

int64_t ref_sum_i32(const int32_t *a, size_t n) {
    int64_t sum = 0;
    for (size_t k = 0; k < n; k++) {
        sum += a[k];
    }
    return sum;
}

/* Stejný algoritmus jako asm_qsort_i64, aby benchmark porovnával jazyk, ne algoritmus. */
static void insertion_sort(int64_t *lo, int64_t *hi) {
    for (int64_t *p = lo + 1; p <= hi; p++) {
        const int64_t v = *p;
        int64_t *q = p;
        while (q > lo && q[-1] > v) {
            *q = q[-1];
            q--;
        }
        *q = v;
    }
}

static void swap64(int64_t *a, int64_t *b) {
    const int64_t t = *a;
    *a = *b;
    *b = t;
}

static void sort_range(int64_t *lo, int64_t *hi) {
    while (hi - lo >= 16) {
        int64_t *mid = lo + (hi - lo) / 2;
        if (*lo > *mid) {
            swap64(lo, mid);
        }
        if (*mid > *hi) {
            swap64(mid, hi);
            if (*lo > *mid) {
                swap64(lo, mid);
            }
        }
        const int64_t pivot = *mid;
        int64_t *i = lo - 1;
        int64_t *j = hi + 1;
        for (;;) {
            do {
                i++;
            } while (*i < pivot);
            do {
                j--;
            } while (*j > pivot);
            if (i >= j) {
                break;
            }
            swap64(i, j);
        }
        if (j + 1 - lo < hi - j) {
            sort_range(lo, j);
            lo = j + 1;
        } else {
            sort_range(j + 1, hi);
            hi = j;
        }
    }
    insertion_sort(lo, hi);
}

void ref_qsort_i64(int64_t *a, size_t n) {
    if (n >= 2) {
        sort_range(a, a + n - 1);
    }
}

size_t ref_i64toa(int64_t value, char *buf) {
    char tmp[20];
    size_t len = 0;
    size_t pos = 0;
    uint64_t u = (uint64_t)value;
    if (value < 0) {
        buf[pos++] = '-';
        u = 0 - u;
    }
    do {
        tmp[len++] = (char)('0' + u % 10);
        u /= 10;
    } while (u != 0);
    while (len > 0) {
        buf[pos++] = tmp[--len];
    }
    buf[pos] = '\0';
    return pos;
}

int64_t ref_atoi64(const char *s) {
    while (*s == ' ' || (*s >= '\t' && *s <= '\r')) {
        s++;
    }
    bool negative = false;
    if (*s == '-' || *s == '+') {
        negative = *s == '-';
        s++;
    }
    const uint64_t limit = negative ? (uint64_t)INT64_MAX + 1 : (uint64_t)INT64_MAX;
    uint64_t value = 0;
    for (; *s >= '0' && *s <= '9'; s++) {
        const unsigned digit = (unsigned)(*s - '0');
        if (value > (limit - digit) / 10) {
            value = limit;
            break;
        }
        value = value * 10 + digit;
    }
    return negative ? (int64_t)(0 - value) : (int64_t)value;
}

static uint32_t crc_bitwise(uint32_t poly, uint32_t crc, const void *buf, size_t n) {
    const unsigned char *p = buf;
    crc = ~crc;
    for (size_t k = 0; k < n; k++) {
        crc ^= p[k];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 1u) ? (crc >> 1) ^ poly : crc >> 1;
        }
    }
    return ~crc;
}

uint32_t ref_crc32c(uint32_t crc, const void *buf, size_t n) {
    return crc_bitwise(0x82F63B78u, crc, buf, n);
}

uint32_t ref_crc32_ieee(uint32_t crc, const void *buf, size_t n) {
    return crc_bitwise(0xEDB88320u, crc, buf, n);
}

/* Tabulková verze v C - pro férové srovnání v benchmarku. */
uint32_t ref_crc32c_table(uint32_t crc, const void *buf, size_t n) {
    static uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int bit = 0; bit < 8; bit++) {
                c = (c & 1u) ? (c >> 1) ^ 0x82F63B78u : c >> 1;
            }
            table[i] = c;
        }
        ready = true;
    }
    const unsigned char *p = buf;
    crc = ~crc;
    for (size_t k = 0; k < n; k++) {
        crc = (crc >> 8) ^ table[(crc ^ p[k]) & 0xFFu];
    }
    return ~crc;
}
