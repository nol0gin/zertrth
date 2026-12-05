/* Решётка-тесты zertrth — полная таблица классов IEEE-754 binary64.
 * Каждый класс: битовый шаблон × канон × литерал × пейлоад. Аудит 5.12, п.1 плана. */
#include "zertrth.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>

static int fails = 0;

static void check_bits(uint64_t bits, zt_class want, const char *why)
{
    zt_class got = zt_class_from_bits(bits);
    if (got != want) {
        printf("FAIL bits 0x%016llx: ждали %s, получили %s (%s)\n",
               (unsigned long long)bits, zt_canon(want), zt_canon(got), why);
        fails++;
    }
}

static void check_lit(const char *lit, zt_class want)
{
    zt_class got = zt_class_from_literal(lit);
    if (got != want) {
        printf("FAIL литерал '%s': ждали %s, получили %s\n",
               lit, zt_canon(want), zt_canon(got));
        fails++;
    }
}

int main(void)
{
    /* --- нули: единственная пара, различающаяся только знаком бита --- */
    check_bits(0x0000000000000000ull, ZT_POS_ZERO, "+0");
    check_bits(0x8000000000000000ull, ZT_NEG_ZERO, "-0");

    /* --- бесконечности: экспонента все-единицы, мантисса ноль --- */
    check_bits(0x7FF0000000000000ull, ZT_POS_INF, "+Inf");
    check_bits(0xFFF0000000000000ull, ZT_NEG_INF, "-Inf");

    /* --- NaN: бит тишины = старший бит мантиссы --- */
    check_bits(0x7FF8000000000000ull, ZT_QUIET_NAN, "qNaN канонический");
    check_bits(0xFFF8000000000000ull, ZT_QUIET_NAN, "qNaN отрицательный (знак не важен)");
    check_bits(0x7FF8000000000001ull, ZT_QUIET_NAN, "qNaN с пейлоадом 1");
    check_bits(0x7FFC0000DEADBEEFull, ZT_QUIET_NAN, "qNaN с пейлоадом");
    check_bits(0x7FF0000000000001ull, ZT_SIGNAL_NAN, "sNaN минимальный");
    check_bits(0x7FF7FFFFFFFFFFFFull, ZT_SIGNAL_NAN, "sNaN максимальный пейлоад");
    check_bits(0xFFF0000000000001ull, ZT_SIGNAL_NAN, "sNaN отрицательный");

    /* --- субнормали: экспонента 0, мантисса != 0 (класс с 5.12) --- */
    check_bits(0x0000000000000001ull, ZT_SUBNORMAL, "минимальная положительная субнормаль");
    check_bits(0x000FFFFFFFFFFFFFull, ZT_SUBNORMAL, "максимальная субнормаль");
    check_bits(0x8000000000000001ull, ZT_SUBNORMAL, "отрицательная субнормаль");
    check_bits(0x0008000000000000ull, ZT_SUBNORMAL, "середина субнормалей");

    /* --- обычные: реперы нормальности --- */
    check_bits(0x0010000000000000ull, ZT_NORMAL, "минимальная нормальная");
    check_bits(0x3FF0000000000000ull, ZT_NORMAL, "1.0");
    check_bits(0xBFF0000000000000ull, ZT_NORMAL, "-1.0");
    check_bits(0x0000000000000002ull, ZT_SUBNORMAL, "субнормаль 2 (не normal!)");

    /* --- литералы: канон туда и обратно --- */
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
    check_lit("мусор-неизвестный", ZT_BOTTOM); /* честная дыра */

    /* --- канон-строки стабильны (это публичный интерфейс зондов) --- */
    const struct { zt_class c; const char *canon; } canon_table[] = {
        { ZT_NORMAL, "normal" }, { ZT_POS_ZERO, "+0" }, { ZT_NEG_ZERO, "-0" },
        { ZT_POS_INF, "+Inf" }, { ZT_NEG_INF, "-Inf" },
        { ZT_QUIET_NAN, "qNaN" }, { ZT_SIGNAL_NAN, "sNaN" },
        { ZT_SUBNORMAL, "subnormal" }, { ZT_BOTTOM, "bottom" },
    };
    for (unsigned i = 0; i < sizeof canon_table / sizeof canon_table[0]; i++) {
        if (strcmp(zt_canon(canon_table[i].c), canon_table[i].canon) != 0) {
            printf("FAIL канон класса %d: ждали '%s'\n", (int)canon_table[i].c, canon_table[i].canon);
            fails++;
        }
    }

    /* --- пейлоады NaN: мантисса без бита тишины --- */
    if (zt_nan_payload(0x7FF8000000000000ull) != 0) { puts("FAIL пейлоад qNaN-канон != 0"); fails++; }
    if (zt_nan_payload(0x7FF8000000000042ull) != 0x42) { puts("FAIL пейлоад 0x42"); fails++; }
    if (zt_nan_payload(0x7FF7FFFFFFFFFFFFull) != 0x7FFFFFFFFFFFFull) { puts("FAIL sNaN макс. пейлоад"); fails++; }

    /* --- zt_is_nan --- */
    if (!zt_is_nan(ZT_QUIET_NAN) || !zt_is_nan(ZT_SIGNAL_NAN)) { puts("FAIL is_nan(NaN)"); fails++; }
    if (zt_is_nan(ZT_NORMAL) || zt_is_nan(ZT_BOTTOM)) { puts("FAIL is_nan(не-NaN)"); fails++; }

    /* --- самопроверка симметрии знака: классификатор слеп к знаку NaN/Inf-нормалей --- */
    if (zt_class_from_bits(0x7FF8000000000042ull) != zt_class_from_bits(0xFFF8000000000042ull)) {
        puts("FAIL знак не должен менять класс NaN"); fails++;
    }

    printf(fails ? "решётка: %d ПРОВАЛОВ\n" : "решётка: OK (все классы, биты, литералы, пейлоады)\n", fails);
    return fails ? 1 : 0;
}
