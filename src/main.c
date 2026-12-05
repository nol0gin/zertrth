/* zertrth CLI — хардкорный пульт. Только стандартная библиотека. */
#include "zertrth.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void banner(void)
{
    /* Диджейская подсветка пульта. */
    puts("");
    puts("        _                       _   ");
    puts("       | |                     | |  ");
    puts(" ______| |__   ___  _ __   ___ | |_ ");
    puts("|_  / _` ._ \\ / _ \\| '_ \\ / _ \\| __|");
    puts(" / / (_| | | | (_) | | | | (_) | |_ ");
    puts("/___\\__,_|_|_|\\___/|_| |_|\\___/ \\__|");
    puts("");
    puts("  zertrth :: zero truth :: правдивый ноль");
    puts("  канон особых значений: +0 -0 +-Inf NaN bottom");
    puts("");
}

static void usage(void)
{
    puts("пульт:");
    puts("  zertrth banner                 подсветка");
    puts("  zertrth class <литерал>        класс значения (-0, +0, NaN, -Inf, subnormal, bottom...)");
    puts("  zertrth bits <hex-биты>        класс по битам IEEE-754 binary64");
    puts("  zertrth judge <вх> <вых>       приговор судьи по паре битов (hex)");
    puts("  zertrth selftest               встроенная проверка ядра");
}

static void cmd_class(const char *lit)
{
    zt_class c = zt_class_from_literal(lit);
    printf("%s -> %s\n", lit, zt_canon(c));
}

static void cmd_bits(const char *hex)
{
    uint64_t bits = strtoull(hex, NULL, 16);
    printf("0x%016llx -> %s\n", (unsigned long long)bits, zt_canon(zt_class_from_bits(bits)));
}

static int selftest(void)
{
    struct { double v; zt_class want; const char *why; } cases[] = {
        { 0.0, ZT_POS_ZERO, "+0" },
        { -0.0, ZT_NEG_ZERO, "-0" },
        { 1.5, ZT_NORMAL, "обычное" },
        { -7.25, ZT_NORMAL, "обычное отрицательное" },
    };
    int ok = 1;
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        zt_class got = zt_class_from_double(cases[i].v);
        if (got != cases[i].want) {
            printf("FAIL %s: получили %s\n", cases[i].why, zt_canon(got));
            ok = 0;
        }
    }
    /* Inf/NaN без <math.h>: через биты напрямую. */
    if (zt_class_from_bits(0x7FF0000000000000ull) != ZT_POS_INF) { puts("FAIL +Inf"); ok = 0; }
    if (zt_class_from_bits(0xFFF0000000000000ull) != ZT_NEG_INF) { puts("FAIL -Inf"); ok = 0; }
    if (zt_class_from_bits(0x7FF8000000000000ull) != ZT_QUIET_NAN) { puts("FAIL qNaN"); ok = 0; }
    if (zt_class_from_bits(0x7FF0000000000001ull) != ZT_SIGNAL_NAN) { puts("FAIL sNaN"); ok = 0; }
    /* Канон-строки стабильны. */
    if (strcmp(zt_canon(ZT_NEG_ZERO), "-0") != 0) { puts("FAIL канон -0"); ok = 0; }
    printf(ok ? "selftest: OK\n" : "selftest: ПРОВАЛ\n");
    return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc < 2) { banner(); usage(); return 0; }
    const char *cmd = argv[1];
    if (strcmp(cmd, "banner") == 0) { banner(); return 0; }
    if (strcmp(cmd, "class") == 0) {
        if (argc < 3) { puts("нужен литерал, например: zertrth class -0"); return 2; }
        cmd_class(argv[2]); return 0;
    }
    if (strcmp(cmd, "bits") == 0) {
        if (argc < 3) { puts("нужны биты, например: zertrth bits 8000000000000000"); return 2; }
        cmd_bits(argv[2]); return 0;
    }
    if (strcmp(cmd, "judge") == 0) {
        if (argc < 4) { puts("нужны биты входа и выхода: zertrth judge 8000000000000000 0000000000000000"); return 2; }
        uint64_t bin = strtoull(argv[2], NULL, 16);
        uint64_t bout = strtoull(argv[3], NULL, 16);
        printf("%s -> %s : %s\n", zt_canon(zt_class_from_bits(bin)),
               zt_canon(zt_class_from_bits(bout)),
               zt_verdict_name(zt_judge(bin, bout)));
        return 0;
    }
    if (strcmp(cmd, "selftest") == 0) return selftest();
    usage(); return 2;
}
