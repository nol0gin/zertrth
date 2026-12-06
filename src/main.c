/* ztrth CLI — a console, not a GUI. Standard library only. */
#include "ztrth.h"
#include "ztframe.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void banner(void)
{
    /* DJ lights for the console. */
    puts("");
    puts("        _                       _   ");
    puts("       | |                     | |  ");
    puts(" ______| |__   ___  _ __   ___ | |_ ");
    puts("|_  / _` ._ \\ / _ \\| '_ \\ / _ \\| __|");
    puts(" / / (_| | | | (_) | | | | (_) | |_ ");
    puts("/___\\__,_|_|_|\\___/|_| |_|\\___/ \\__|");
    puts("");
    puts("  ztrth :: zero truth");
    puts("  canonical layer for specials: +0 -0 +-Inf NaN bottom");
    puts("");
}

static void usage(void)
{
    puts("console:");
    puts("  ztrth banner                    lights");
    puts("  ztrth class <literal>           class of a value (-0, +0, NaN, -Inf, subnormal, bottom...)");
    puts("  ztrth bits <hex-bits>           class from raw IEEE-754 binary64 bits");
    puts("  ztrth judge <in> <out>          verdict for a bit pair (hex)");
    puts("  ztrth frame <hex-bits>          canonical ZT-WIRE frame for the value (hex)");
    puts("  ztrth selftest                  core self-check");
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
        { 1.5, ZT_NORMAL, "plain" },
        { -7.25, ZT_NORMAL, "plain negative" },
    };
    int ok = 1;
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        zt_class got = zt_class_from_double(cases[i].v);
        if (got != cases[i].want) {
            printf("FAIL %s: got %s\n", cases[i].why, zt_canon(got));
            ok = 0;
        }
    }
    /* Inf/NaN without <math.h>: straight from bits. */
    if (zt_class_from_bits(0x7FF0000000000000ull) != ZT_POS_INF) { puts("FAIL +Inf"); ok = 0; }
    if (zt_class_from_bits(0xFFF0000000000000ull) != ZT_NEG_INF) { puts("FAIL -Inf"); ok = 0; }
    if (zt_class_from_bits(0x7FF8000000000000ull) != ZT_QUIET_NAN) { puts("FAIL qNaN"); ok = 0; }
    if (zt_class_from_bits(0x7FF0000000000001ull) != ZT_SIGNAL_NAN) { puts("FAIL sNaN"); ok = 0; }
    /* frame roundtrip of every class */
    {
        uint64_t vs[] = { 0x0000000000000000ull, 0x8000000000000000ull, 0x7FF0000000000000ull,
                          0xFFF0000000000000ull, 0x7FF8000000000042ull, 0x7FF0000000000001ull,
                          0xFFF8000000000042ull, 0x0000000000000001ull, 0x3FF0000000000000ull };
        uint8_t buf[16]; zt_reader r; zt_value v;
        for (unsigned i = 0; i < sizeof vs / sizeof vs[0]; i++) {
            size_t n = zt_frame_put(buf, sizeof buf, zt_tag_for_bits(vs[i]), vs[i]);
            if (!n || !zt_frame_canonical(buf, n)) { printf("FAIL frame %u\n", i); ok = 0; continue; }
            zt_reader_init(&r, buf, n);
            if (zt_frame_get(&r, &v) != 1 || v.bits != vs[i]) { printf("FAIL frame bits %u\n", i); ok = 0; }
        }
    }
    if (strcmp(zt_canon(ZT_NEG_ZERO), "-0") != 0) { puts("FAIL canon -0"); ok = 0; }
    printf(ok ? "selftest: OK\n" : "selftest: FAILED\n");
    return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc < 2) { banner(); usage(); return 0; }
    const char *cmd = argv[1];
    if (strcmp(cmd, "banner") == 0) { banner(); return 0; }
    if (strcmp(cmd, "class") == 0) {
        if (argc < 3) { puts("need a literal, e.g.: ztrth class -0"); return 2; }
        cmd_class(argv[2]); return 0;
    }
    if (strcmp(cmd, "bits") == 0) {
        if (argc < 3) { puts("need bits, e.g.: ztrth bits 8000000000000000"); return 2; }
        cmd_bits(argv[2]); return 0;
    }
    if (strcmp(cmd, "frame") == 0) {
        if (argc < 3) { puts("need bits, e.g.: ztrth frame 8000000000000000"); return 2; }
        uint64_t bits = strtoull(argv[2], NULL, 16);
        uint8_t buf[16];
        size_t n = zt_frame_put(buf, sizeof buf, zt_tag_for_bits(bits), bits);
        if (!n) { puts("not canonical"); return 2; }
        for (size_t i = 0; i < n; i++) printf("%02x", buf[i]);
        printf("\n");
        return 0;
    }
    if (strcmp(cmd, "judge") == 0) {
        if (argc < 4) { puts("need in/out bits: ztrth judge 8000000000000000 0000000000000000"); return 2; }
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
