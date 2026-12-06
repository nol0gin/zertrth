/* zertrth — ядро: классификация и приговоры. */
#include "zertrth.h"
#include <string.h>

static const char *k_class_names[ZT_CLASS_COUNT] = {
    "normal", "+0", "-0", "+Inf", "-Inf", "qNaN", "sNaN", "subnormal", "bottom"
};
static const char *k_verdict_names[] = {
    "keeps", "silent-loss", "crashes", "distorts", "untested"
};

const char *zt_class_name(zt_class c)
{
    return (c >= 0 && c < ZT_CLASS_COUNT) ? k_class_names[c] : "bottom";
}
const char *zt_verdict_name(zt_verdict v)
{
    return (v >= 0 && v <= ZT_VERDICT_UNTESTED) ? k_verdict_names[v] : "untested";
}
const char *zt_canon(zt_class c)
{
    return zt_class_name(c);
}

zt_class zt_class_from_bits(uint64_t bits)
{
    uint64_t sign = bits >> 63;
    uint64_t exp = (bits >> 52) & 0x7FFu;
    uint64_t mant = bits & 0xFFFFFFFFFFFFFull;

    if (exp == 0x7FFu) {
        if (mant == 0) return sign ? ZT_NEG_INF : ZT_POS_INF;
        return (mant & (1ull << 51)) ? ZT_QUIET_NAN : ZT_SIGNAL_NAN;
    }
    if (exp == 0 && mant == 0) return sign ? ZT_NEG_ZERO : ZT_POS_ZERO;
    if (exp == 0) return ZT_SUBNORMAL; /* мантисса != 0: субнормаль, не normal (аудит 5.12) */
    return ZT_NORMAL;
}

zt_class zt_class_from_double(double x)
{
    uint64_t bits;
    memcpy(&bits, &x, sizeof bits); /* порядок байт машины нейтрален memcpy */
    return zt_class_from_bits(bits);
}

zt_class zt_class_from_literal(const char *s)
{
    if (!s) return ZT_BOTTOM;
    if (strcmp(s, "+0") == 0 || strcmp(s, "0") == 0) return ZT_POS_ZERO;
    if (strcmp(s, "-0") == 0) return ZT_NEG_ZERO;
    if (strcmp(s, "+Inf") == 0 || strcmp(s, "Inf") == 0) return ZT_POS_INF;
    if (strcmp(s, "-Inf") == 0) return ZT_NEG_INF;
    if (strcmp(s, "qNaN") == 0 || strcmp(s, "NaN") == 0) return ZT_QUIET_NAN;
    if (strcmp(s, "sNaN") == 0) return ZT_SIGNAL_NAN;
    if (strcmp(s, "subnormal") == 0) return ZT_SUBNORMAL;
    if (strcmp(s, "bottom") == 0 || strcmp(s, "_") == 0) return ZT_BOTTOM;
    if (strcmp(s, "normal") == 0) return ZT_NORMAL;
    return ZT_BOTTOM; /* незнакомое — честная дыра, не выдумка */
}

uint64_t zt_nan_payload(uint64_t bits)
{
    return bits & 0x7FFFFFFFFFFFFull; /* мантисса без бита тишины */
}

int zt_is_nan(zt_class c)
{
    return c == ZT_QUIET_NAN || c == ZT_SIGNAL_NAN;
}

zt_verdict zt_judge(uint64_t bits_in, uint64_t bits_out)
{
    if (bits_in == bits_out) return ZT_VERDICT_KEEPS;

    zt_class cin = zt_class_from_bits(bits_in);
    zt_class cout = zt_class_from_bits(bits_out);

    /* Смена класса — подмена сути значения. Особый случай -0 → +0:
     * класс по канону различен, но семантика потери — «знак умер молча»,
     * а не «значение стало другим»: это archетип silent-loss (см. #1119). */
    if ((cin == ZT_NEG_ZERO && cout == ZT_POS_ZERO) ||
        (cin == ZT_POS_ZERO && cout == ZT_NEG_ZERO))
        return ZT_VERDICT_SILENT_LOSS;

    if (cin == cout) {
        /* Класс тот же, биты иные: уцелел знак нуля, но умер пейлоад NaN
         * (или субнормаль сменилась субнормалью — уже само по себе потеря
         * точности на краю; помечаем молчаливой потерей атрибута). */
        return zt_is_nan(cin) ? ZT_VERDICT_SILENT_LOSS
                              : ZT_VERDICT_DISTORTS;
    }

    /* NaN → число/null-подмена, Inf → число, субнормаль → +0 (FTZ):
     * значение притворилось чем-то другим. */
    return ZT_VERDICT_DISTORTS;
}
