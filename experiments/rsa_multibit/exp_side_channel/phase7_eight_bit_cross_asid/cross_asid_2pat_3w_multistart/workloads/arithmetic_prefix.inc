/* Exact original arithmetic body with one explicit early-return boundary. */
static inline __attribute__((always_inline)) void mod_mul_prefix(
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
        /* Public fixed stop: full first bit, no final result copy. */
        if (bit == 0) return;
    }

    for (unsigned i = 0; i < LIMBS; ++i)
        out[i] = s->acc[i];
}

