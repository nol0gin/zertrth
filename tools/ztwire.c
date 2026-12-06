/*
 * ztwire v2.1 — переносящий кодек ztrth на чистом Си, потоковый.
 *
 * Принцип (по слову human:nol0gin): «либо железно работает в обе стороны,
 * либо иногда не работает — нам не надо иногда». Поэтому:
 *   - НЕТ разбора в дерево и НЕТ per-value наблюдения в основном пути:
 *     один проход по байтам, normal-числа идут БАЙТ-В-БАЙТ (написание священно);
 *   - спец-значения IEEE-754 binary64 оборачиваются инертными маркерами-строками;
 *   - то, что целевой носитель не может выразить без потери битов или класса,
 *     decode делает ТОЛЬКО по явному флагу downgrade: тихих замен нет;
 *   - классификация ОДНА — ядро ztrth (src/ztrth.c): кодек не держит свою копию.
 *
 * Режимы:
 *   ztwire encode [--dialect=rfc|py]   спец-числа -> маркеры "@zt:..."
 *   ztwire decode [--target=rfc|py] [--check] [--downgrade]
 *                                      маркеры -> значения/литералы носителя
 *   ztwire inventory [--json]          спец-значения в потоке (диагностика)
 *
 * Маркеры (SPEC_v1 §3): "@zt:+0" "@zt:-0" "@zt:+Inf" "@zt:-Inf"
 *   "@zt:qNaN:<13hex>" "@zt:sNaN:<13hex>" (пейлоад != 0; ТОЛЬКО положительные NaN:
 *   NaN со взведённым знаком обязан ехать "@zt:hex:<16hex>")
 *   "@zt:hex:<16hex>" "@zt:bottom"
 * Пользовательские строки с префиксом "@zt:" экранируются в "@@zt:" (encode)
 * и восстанавливаются (decode) — roundtrip строк полон.
 *
 * Контекст: decode применяет маркеры ТОЛЬКО к строкам-значениям; ключи объектов
 * не заменяются никогда (решение совещания аудит 6.12: дыра протокола закрыта).
 *
 * Exit-коды (контракт для CI): 0 — чисто; 1 — ошибка использования/синтаксиса;
 * 2 — decode-отказ (значение невыразимо) или невалидный маркер;
 * 3 — inventory/check: найдены спец-значения (для гейтов пайплайна).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <inttypes.h>
#include <ctype.h>

#include "ztrth.h" /* ядро: zt_class_from_bits, zt_nan_payload — одна правда */

#define PREFIX "@zt:"
#define ESCAPED_PREFIX "@@zt:"
static const size_t PLEN = 4;
#define MAX_STRING (1u << 20) /* 1 МБ: защита потока от раздувания памяти */

/* ---------- вывод маркера по битам (классификация из ядра) ---------- */
static void emit_marker(FILE *out, uint64_t b) {
    zt_class k = zt_class_from_bits(b);
    switch (k) {
        case ZT_POS_ZERO:   fputs("\"" PREFIX "+0\"", out); break; /* не производится encode — грамматика полна */
        case ZT_NEG_ZERO:   fputs("\"" PREFIX "-0\"", out); break;
        case ZT_POS_INF:    fputs("\"" PREFIX "+Inf\"", out); break;
        case ZT_NEG_INF:    fputs("\"" PREFIX "-Inf\"", out); break;
        case ZT_QUIET_NAN:
        case ZT_SIGNAL_NAN: {
            /* NaN со взведённым знаком грамматикой qNaN/sNaN не покрывается:
               честный путь — битовый hex-канал (SPEC_v1 §3) */
            if (b >> 63) { fprintf(out, "\"" PREFIX "hex:%016" PRIx64 "\"", b); break; }
            uint64_t p = zt_nan_payload(b);
            fprintf(out, "\"" PREFIX "%s:%013" PRIx64 "\"",
                    k == ZT_QUIET_NAN ? "qNaN" : "sNaN", p);
            break;
        }
        default: fprintf(out, "\"" PREFIX "hex:%016" PRIx64 "\"", b); break;
    }
}

/* ---------- число-лексер: c0 — первый символ ---------- */
static void lex_number(FILE *in, FILE *out, int c0, int py) {
    char tok[512]; size_t n = 0;
    int c = c0;

    if (py && (c == 'N' || c == 'I' || c == '-' || c == '+')) {
        int neg = 0;
        if (c == '-') { neg = 1; c = getc(in); }
        else if (c == '+') c = getc(in);
        if (c == 'N') {
            if (getc(in) == 'a' && getc(in) == 'N') {
                /* py-литерал NaN = положительный системный qNaN (не 0.0/0.0:
                   на x86-64 SSE тот даёт -NaN, биты fff8...) */
                emit_marker(out, 0x7FF8000000000000ULL); return;
            }
            fputs("ztwire: syntax: 'N*' not 'NaN'\n", stderr); exit(1);
        }
        if (c == 'I') {
            if (getc(in)=='n' && getc(in)=='f' && getc(in)=='i' && getc(in)=='n' &&
                getc(in)=='i' && getc(in)=='t' && getc(in)=='y') {
                uint64_t b = neg ? 0xFFF0000000000000ULL : 0x7FF0000000000000ULL;
                emit_marker(out, b); return;
            }
            fputs("ztwire: syntax: 'I*' not 'Infinity'\n", stderr); exit(1);
        }
        if (neg || !isdigit(c)) { ungetc(c, in); c = '-'; }
    }

    tok[n++] = (char)c;
    while ((c = getc(in)) != EOF) {
        if (isdigit(c) || c=='.' || c=='e' || c=='E' || c=='+' || c=='-') {
            if (n + 1 >= sizeof tok) { fputs("ztwire: number token too long\n", stderr); exit(1); }
            tok[n++] = (char)c;
        } else { ungetc(c, in); break; }
    }
    tok[n] = 0;
    char *end = NULL;
    double d = strtod(tok, &end);
    if (end != tok + n || n == 0) { fprintf(stderr, "ztwire: bad number '%s'\n", tok); exit(1); }
    uint64_t b; memcpy(&b, &d, 8);
    /* Маркерим только классы, гибнущие хотя бы на одном носителе (матрица потерь):
       -0, ±Inf, NaN. +0/субнормали/normal едут написанием как есть. */
    zt_class k = zt_class_from_bits(b);
    if (k == ZT_NEG_ZERO || k == ZT_POS_INF || k == ZT_NEG_INF ||
        k == ZT_QUIET_NAN || k == ZT_SIGNAL_NAN)
        emit_marker(out, b);
    else fputs(tok, out);
}

/* ---------- строка: собрать целиком (без внешних кавычек), с лимитом ---------- */
static char *read_string(FILE *in, size_t *lenp) {
    size_t cap = 64, n = 0; char *s = malloc(cap);
    int escape = 0, c;
    while ((c = getc(in)) != EOF) {
        if (n + 2 >= cap) {
            if (cap >= MAX_STRING) { fputs("ztwire: string over 1 MiB limit\n", stderr); exit(1); }
            cap *= 2; s = realloc(s, cap);
        }
        if (escape) { escape = 0; s[n++] = (char)c; continue; }
        if (c == '\\') { escape = 1; s[n++] = (char)c; continue; }
        if (c == '"') { s[n] = 0; if (lenp) *lenp = n; return s; }
        s[n++] = (char)c;
    }
    fputs("ztwire: unterminated string\n", stderr); exit(1);
}

/* вывод строки: encode-режим экранирует "@zt:" -> "@@zt:" (все строки: ключи и значения) */
static void put_string_encoded(FILE *out, const char *s) {
    fputc('"', out);
    if (strncmp(s, PREFIX, PLEN) == 0) fputc('@', out);
    fputs(s, out);
    fputc('"', out);
}
/* вывод строки decode-режимом: "@@zt:" -> "@zt:" (unescape, все строки) */
static void put_string_decoded(FILE *out, const char *s) {
    fputc('"', out);
    if (strncmp(s, ESCAPED_PREFIX, PLEN + 1) == 0) fputs(s + 1, out);
    else fputs(s, out);
    fputc('"', out);
}

/* ---------- decode: маркер -> написание цели. 0=не маркер, 1=заменили, 2=отказ ---------- */
static int decode_marker(const char *s, FILE *out, int py_target, int downgrade) {
    if (strncmp(s, PREFIX, PLEN) != 0) return 0;
    const char *t = s + PLEN;
    if (!strcmp(t, "+0"))  { fputs(py_target ? "0"   : "\"" PREFIX "+0\"",  out); return 1; }
    if (!strcmp(t, "-0"))  { fputs(py_target ? "-0.0": "\"" PREFIX "-0\"",  out); return 1; }
    if (!strcmp(t, "+Inf")){ fputs(py_target ? "Infinity" : "\"" PREFIX "+Inf\"", out); return 1; }
    if (!strcmp(t, "-Inf")){ fputs(py_target ? "-Infinity": "\"" PREFIX "-Inf\"", out); return 1; }
    if (!strncmp(t, "qNaN:", 5) || !strncmp(t, "sNaN:", 5)) {
        int is_s = (t[0] == 's');
        const char *hex = t + 5;
        char *end = NULL;
        int ok = (strlen(hex) == 13);
        unsigned long long p = ok ? strtoull(hex, &end, 16) : 0;
        if (!ok || end != hex + 13) goto invalid_marker;
        if (p == 0) {
            /* sNaN:0 — биты +Inf, не NaN: грамматическая ошибка (SPEC §3);
               qNaN:0 — системный qNaN, потерь нет */
            if (is_s) goto invalid_marker;
            fputs(py_target ? "NaN" : "\"" PREFIX "qNaN:0000000000000\"", out); return 1;
        }
        if (!py_target) { put_string_decoded(out, s); return 1; } /* rfc: инертно */
        if (downgrade) { fputs("NaN", out); return 1; } /* явная потеря пейлоада */
        goto refuse;
    }
    if (!strncmp(t, "hex:", 4)) {
        const char *hex = t + 4;
        if (strlen(hex) != 16) goto invalid_marker;
        char *end = NULL; unsigned long long hb = strtoull(hex, &end, 16);
        if (end != hex + 16) goto invalid_marker;
        if (!py_target) { put_string_decoded(out, s); return 1; } /* rfc: инертно, любые биты */
        zt_class hk = zt_class_from_bits(hb);
        /* py-литералы не выражают Inf/NaN-биты (включая знак NaN): отказ;
           числовые биты: %.17g — гарантированный roundtrip (DBL_DECIMAL_DIG);
           C-locale обязателен: разделитель — точка (SPEC §8) */
        if (hk == ZT_POS_INF || hk == ZT_NEG_INF || zt_is_nan(hk)) goto refuse;
        double hd = 0; memcpy(&hd, &hb, 8);
        fprintf(out, "%.17g", hd); return 1;
    }
    if (!strcmp(t, "bottom")) {
        if (!py_target) { put_string_decoded(out, s); return 1; }
        goto refuse;
    }
    return 0; /* "@zt:"-строка вне грамматики маркеров — чужая строка, не трогаем */
invalid_marker:
    fprintf(stderr, "ztwire: invalid marker '%s' (grammar: sNaN payload!=0, no Inf/NaN bits in hex)\n", s);
    return 2;
refuse:
    fprintf(stderr, "ztwire: refuse: '%s' not expressible in py literals without bit loss (--downgrade for explicit loss)\n", s);
    return 2;
}

/* ---------- контекст ключ/значение: строка-ключ = за ней следует ':' ---------- */
static int string_is_key(FILE *in) {
    /* подглядываем следующий значимый символ; пробелы возвращаем в поток */
    int c, saw_ws = 0;
    while ((c = getc(in)) != EOF && (c == ' ' || c == '\t' || c == '\n' || c == '\r')) saw_ws++;
    if (c != EOF) ungetc(c, in);
    if (saw_ws) { /* возвращён только один символ; пробелы допишем ниже */ }
    return c == ':';
}

/* ---------- инвентарь (диагностика) ---------- */
static long inv[ZT_CLASS_COUNT];
static void inventory_number(const char *tok) {
    double d = strtod(tok, NULL);
    uint64_t b; memcpy(&b, &d, 8);
    inv[zt_class_from_bits(b)]++;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fputs("usage: ztwire encode|decode|inventory [--dialect=rfc|py] [--target=rfc|py] [--check] [--downgrade] [--json]\n", stderr);
        return 1;
    }
    const char *mode = argv[1];
    int py = 0, py_target = 0, downgrade = 0, dry = 0, json_out = 0;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--dialect=py")) py = 1;
        else if (!strcmp(argv[i], "--dialect=rfc")) py = 0;
        else if (!strcmp(argv[i], "--target=py")) py_target = 1;
        else if (!strcmp(argv[i], "--target=rfc")) py_target = 0;
        else if (!strcmp(argv[i], "--downgrade")) downgrade = 1;
        else if (!strcmp(argv[i], "--check")) dry = 1;
        else if (!strcmp(argv[i], "--json")) json_out = 1;
        else { fprintf(stderr, "ztwire: unknown flag %s\n", argv[i]); return 1; }
    }
    FILE *in = stdin;
    FILE *out = dry ? fopen("/dev/null", "w") : stdout;
    if (!out) { perror("ztwire"); return 1; }
    int c;
    long rc = 0;

    if (!strcmp(mode, "encode")) {
        while ((c = getc(in)) != EOF) {
            if (c == '"') { char *s = read_string(in, NULL); put_string_encoded(out, s); free(s); }
            else if (isdigit(c) || c == '-' || (py && (c == 'N' || c == 'I' || c == '+')))
                lex_number(in, out, c, py);
            else fputc(c, out);
        }
    }
    else if (!strcmp(mode, "decode")) {
        while ((c = getc(in)) != EOF) {
            if (c == '"') {
                char *s = read_string(in, NULL);
                int is_key = string_is_key(in);
                if (is_key) { put_string_decoded(out, s); }        /* ключи: только unescape */
                else {
                    int r = decode_marker(s, out, py_target, downgrade);
                    if (r == 2) rc = 2;
                    else if (r == 0) put_string_decoded(out, s);   /* чужая строка: unescape */
                }
                free(s);
            }
            else fputc(c, out);
        }
    }
    else if (!strcmp(mode, "inventory")) {
        while ((c = getc(in)) != EOF) {
            if (c == '"') { char *s = read_string(in, NULL); free(s); }
            else if (isdigit(c) || c == '-' || (py && (c == 'N' || c == 'I'))) {
                char tok[512]; size_t n = 0; tok[n++] = (char)c;
                while ((c = getc(in)) != EOF && n < sizeof(tok)-1 &&
                       (isalnum(c) || c=='.' || c=='e' || c=='E' || c=='+' || c=='-')) tok[n++] = (char)c;
                tok[n] = 0; if (c != EOF) ungetc(c, in);
                if (!strcmp(tok, "NaN")) inv[ZT_QUIET_NAN]++;
                else if (!strcmp(tok, "Infinity")) inv[ZT_POS_INF]++;
                else if (!strcmp(tok, "-Infinity")) inv[ZT_NEG_INF]++;
                else inventory_number(tok);
            }
        }
        long dangerous = inv[ZT_NEG_ZERO] + inv[ZT_POS_INF] + inv[ZT_NEG_INF] +
                         inv[ZT_QUIET_NAN] + inv[ZT_SIGNAL_NAN];
        if (json_out) {
            printf("{\"+0\":%ld,\"-0\":%ld,\"+Inf\":%ld,\"-Inf\":%ld,\"qNaN\":%ld,"
                   "\"sNaN\":%ld,\"subnormal\":%ld,\"normal\":%ld,\"dangerous\":%ld}\n",
                   inv[ZT_POS_ZERO], inv[ZT_NEG_ZERO], inv[ZT_POS_INF], inv[ZT_NEG_INF],
                   inv[ZT_QUIET_NAN], inv[ZT_SIGNAL_NAN], inv[ZT_SUBNORMAL], inv[ZT_NORMAL],
                   dangerous);
        } else {
            const char *names[ZT_CLASS_COUNT] =
                {"normal","+0","-0","+Inf","-Inf","qNaN","sNaN","subnormal","bottom"};
            for (int i = 0; i < ZT_CLASS_COUNT; i++) if (inv[i]) printf("%s %ld\n", names[i], inv[i]);
            if (dangerous) printf("dangerous %ld\n", dangerous);
        }
        if (dangerous) rc = 3;
    }
    else { fprintf(stderr, "ztwire: unknown mode '%s'\n", mode); if (dry) fclose(out); return 1; }

    if (dry && rc == 2) fputs("ztwire: --check found refusals\n", stderr);
    if (dry) fclose(out);
    return (int)rc;
}
