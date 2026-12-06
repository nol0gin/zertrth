/* Lattice tests for ztrth — the full IEEE-754 binary64 class table.
 * Each class: bit pattern x canon x literal x payload. */
#include "ztrth.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>

static int fails = 0;

static void check_bits(uint64_t bits, zt_class want, const char *why)
{
    zt_class got = zt_class_from_bits(bits);
    if (got != want) {
        printf("FAIL bits 0x%016llx: want %s, got %s (%s)\n",
               (unsigned long long)bits, zt_canon(want), zt_canon(got), why);
        fails++;
    }
}

static void check_lit(const char *lit, zt_class want)
{
    zt_class got = zt_class_from_literal(lit);
    if (got != want) {
        printf("FAIL literal '%s': want %s, got %s\n",
               lit, zt_canon(want), zt_canon(got));
        fails++;
    }
}

int main(void)
{
    /* zeros: the only pair differing by the sign bit alone */
    check_bits(0x0000000000000000ull, ZT_POS_ZERO, "+0");
    check_bits(0x8000000000000000ull, ZT_NEG_ZERO, "-0");

    /* infinities: all-ones exponent, zero mantissa */
    check_bits(0x7FF0000000000000ull, ZT_POS_INF, "+Inf");
    check_bits(0xFFF0000000000000ull, ZT_NEG_INF, "-Inf");

    /* NaN: quiet bit = top mantissa bit */
    check_bits(0x7FF8000000000000ull, ZT_QUIET_NAN, "qNaN canonical");
    check_bits(0xFFF8000000000000ull, ZT_QUIET_NAN, "qNaN negative sign (sign ignored)");
    check_bits(0x7FF8000000000001ull, ZT_QUIET_NAN, "qNaN payload 1");
    check_bits(0x7FFC0000DEADBEEFull, ZT_QUIET_NAN, "qNaN payload");
    check_bits(0x7FF0000000000001ull, ZT_SIGNAL_NAN, "sNaN minimal");
    check_bits(0x7FF7FFFFFFFFFFFFull, ZT_SIGNAL_NAN, "sNaN max payload");
    check_bits(0xFFF0000000000001ull, ZT_SIGNAL_NAN, "sNaN negative sign");

    /* subnormals: exponent 0, mantissa != 0 */
    check_bits(0x0000000000000001ull, ZT_SUBNORMAL, "min positive subnormal");
    check_bits(0x000FFFFFFFFFFFFFull, ZT_SUBNORMAL, "max subnormal");
    check_bits(0x8000000000000001ull, ZT_SUBNORMAL, "negative subnormal");
    check_bits(0x0008000000000000ull, ZT_SUBNORMAL, "subnormal midpoint");

    /* normals: reference points */
    check_bits(0x0010000000000000ull, ZT_NORMAL, "min normal");
    check_bits(0x3FF0000000000000ull, ZT_NORMAL, "1.0");
    check_bits(0xBFF0000000000000ull, ZT_NORMAL, "-1.0");
    check_bits(0x0000000000000002ull, ZT_SUBNORMAL, "subnormal 2 (not normal!)");

    /* literals: canon both ways */
    check_lit("+0", ZT_POS_ZERO);
    check_lit("0", ZT_POS_ZERO);
    check_lit("-0", ZT_NEG_ZERO);
    check_lit("+Inf", ZT_POS_INF);
    check_lit("Inf", ZT_POS_INF);
    check_lit("-Inf", ZT_NEG_INF);
    check_lit("NaN", ZT_QUIET_NAN);
    check_lit("qNaN", ZT_QUIET_NAN);
    check_lit("sNaN", ZT_SIGNAL_NAN);
    check_lit("subnormal", ZT_SUBNORMAL);
    check_lit("normal", ZT_NORMAL);
    check_lit("bottom", ZT_BOTTOM);
    check_lit("_", ZT_BOTTOM);
    check_lit("garbage-unknown", ZT_BOTTOM); /* honest gap */

    /* canon strings are stable (public probe interface) */
    const struct { zt_class c; const char *canon; } canon_table[] = {
        { ZT_NORMAL, "normal" }, { ZT_POS_ZERO, "+0" }, { ZT_NEG_ZERO, "-0" },
        { ZT_POS_INF, "+Inf" }, { ZT_NEG_INF, "-Inf" },
        { ZT_QUIET_NAN, "qNaN" }, { ZT_SIGNAL_NAN, "sNaN" },
        { ZT_SUBNORMAL, "subnormal" }, { ZT_BOTTOM, "bottom" },
    };
    for (unsigned i = 0; i < sizeof canon_table / sizeof canon_table[0]; i++) {
        if (strcmp(zt_canon(canon_table[i].c), canon_table[i].canon) != 0) {
            printf("FAIL canon of class %d: want '%s'\n", (int)canon_table[i].c, canon_table[i].canon);
            fails++;
        }
    }

    /* NaN payloads: mantissa without the quiet bit */
    if (zt_nan_payload(0x7FF8000000000000ull) != 0) { puts("FAIL canonical qNaN payload != 0"); fails++; }
    if (zt_nan_payload(0x7FF8000000000042ull) != 0x42) { puts("FAIL payload 0x42"); fails++; }
    if (zt_nan_payload(0x7FF7FFFFFFFFFFFFull) != 0x7FFFFFFFFFFFFull) { puts("FAIL sNaN max payload"); fails++; }

    /* zt_is_nan */
    if (!zt_is_nan(ZT_QUIET_NAN) || !zt_is_nan(ZT_SIGNAL_NAN)) { puts("FAIL is_nan(NaN)"); fails++; }
    if (zt_is_nan(ZT_NORMAL) || zt_is_nan(ZT_BOTTOM)) { puts("FAIL is_nan(non-NaN)"); fails++; }

    /* sign-blindness of the classifier for NaN */
    if (zt_class_from_bits(0x7FF8000000000042ull) != zt_class_from_bits(0xFFF8000000000042ull)) {
        puts("FAIL sign must not change the NaN class"); fails++;
    }

    printf(fails ? "lattice: %d FAILURES\n" : "lattice: OK (all classes, bits, literals, payloads)\n", fails);
    return fails ? 1 : 0;
}
