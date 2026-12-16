#define _GNU_SOURCE

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

enum { LIMBS = 4 };

typedef struct {
    uint64_t n[LIMBS];
    uint64_t base[LIMBS];
    uint64_t rin[LIMBS];
    uint64_t square[LIMBS];
    uint64_t result[LIMBS];
    uint64_t acc[LIMBS];
    uint64_t term[LIMBS];
    uint64_t tmp[LIMBS];
} rsa_state;

extern void rsa_roi_enter(void);
extern void rsa_roi_exit(void);

static const uint64_t modulus[LIMBS] = {
    0xe000000000000001ULL,
    0x7fffffffffffffffULL,
    0x0fffffffffffffffULL,
    0x0000000000000000ULL,
};

static const uint64_t base_value[LIMBS] = {
    0x8899aabbccddeeffULL,
    0x0011223344556677ULL,
    0x0123456789abcdefULL,
    0x0000000000000000ULL,
};

static const uint64_t rin_value[LIMBS] = {
    0xe123456789abcde0ULL,
    0x8123456789abcdf0ULL,
    0x0edcba9876543217ULL,
    0x0000000000000000ULL,
};

static const uint64_t expected[2][LIMBS] = {
    {
        0x96ebfaec48984416ULL,
        0xbd9df2e725582a44ULL,
        0x0653df3636bebbecULL,
        0x0000000000000000ULL,
    },
    {
        0x2553521b3ea8c9a6ULL,
        0x63df17ed6a67ae1eULL,
        0x064f5745e2ba946dULL,
        0x0000000000000000ULL,
    },
};

static inline __attribute__((always_inline)) int cmp_limbs(
    const uint64_t *a, const uint64_t *b)
{
    for (int i = LIMBS - 1; i >= 0; --i) {
        if (a[i] > b[i])
            return 1;
        if (a[i] < b[i])
            return -1;
    }
    return 0;
}

static inline __attribute__((always_inline)) void mod_add(
    rsa_state *s, const uint64_t *a, const uint64_t *b, uint64_t *out)
{
    uint64_t carry = 0;
    for (unsigned i = 0; i < LIMBS; ++i) {
        __uint128_t sum = (__uint128_t)a[i] + b[i] + carry;
        out[i] = (uint64_t)sum;
        carry = (uint64_t)(sum >> 64);
    }

    if (carry || cmp_limbs(out, s->n) >= 0) {
        uint64_t borrow = 0;
        for (unsigned i = 0; i < LIMBS; ++i) {
            uint64_t x = out[i];
            uint64_t y = s->n[i];
            uint64_t difference = x - y - borrow;
            uint64_t next_borrow = (x < y) || (borrow && x == y);
            out[i] = difference;
            borrow = next_borrow;
        }
    }
}

static inline __attribute__((always_inline)) void mod_mul(
    rsa_state *s, const uint64_t *a, const uint64_t *b, uint64_t *out)
{
    for (unsigned i = 0; i < LIMBS; ++i) {
        s->acc[i] = 0;
        s->term[i] = a[i];
    }

    for (unsigned bit = 0; bit < LIMBS * 64; ++bit) {
        if ((b[bit >> 6] >> (bit & 63)) & 1) {
            mod_add(s, s->acc, s->term, s->tmp);
            for (unsigned i = 0; i < LIMBS; ++i)
                s->acc[i] = s->tmp[i];
        }

        mod_add(s, s->term, s->term, s->tmp);
        for (unsigned i = 0; i < LIMBS; ++i)
            s->term[i] = s->tmp[i];
    }

    for (unsigned i = 0; i < LIMBS; ++i)
        out[i] = s->acc[i];
}

