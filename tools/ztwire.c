/*
 * ztwire v2 — переносящий кодек ztrth на чистом Си, потоковый.
 *
 * Принцип (по слову human:nol0gin): «либо железно работает в обе стороны,
 * либо иногда не работает — нам не надо иногда». Поэтому:
 *   - НЕТ разбора в дерево и НЕТ per-value наблюдения в основном пути:
 *     один проход по байтам, normal-числа идут БАЙТ-В-БАЙТ (написание священно);
 *   - спец-значения IEEE-754 binary64 оборачиваются инертными маркерами-строками;
 *   - то, что целевой носитель не может выразить без потери битов или класса,
 *     decode делает ТОЛЬКО по явному флагу downgrade: тихих замен нет.
 *
 * Режимы:
 *   ztwire encode [--dialect=rfc|py]   спец-числа -> маркеры "@zt:..."
 *   ztwire decode [--target=rfc|py]    маркеры -> значения/литералы носителя
 *   ztwire inventory                   сколько спец-значений в потоке (диагностика)
 *
 * Маркеры: "@zt:+0" "@zt:-0" "@zt:+Inf" "@zt:-Inf"
 *          "@zt:qNaN:<13hex>" "@zt:sNaN:<13hex>" "@zt:hex:<16hex>" "@zt:bottom"
 *
 * Диалекты входа (encode): rfc — только числа RFC 8259;
 *   py — дополнительно bare-слова NaN / Infinity / -Infinity (json.dumps питона).
 * Цели decode: rfc — инертный транспорт: маркеры остаются строками (identity);
 *   py — литералы носителя там, где биты выражаются честно:
 *     +0 -> 0, -0 -> -0.0, +Inf -> Infinity, -Inf -> -Infinity,
 *     qNaN:0000000000000 -> NaN (системный qNaN, потерь нет);
 *     пейлоадные qNaN/sNaN, hex: — py-литерал биты не несёт: ОТКАЗ (exit 2),
 *     флаг --downgrade включает системный NaN с потерей пейлоада (явный выбор).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <inttypes.h>
#include <ctype.h>

#define PREFIX "@zt:"
static const size_t PLEN = 4;

/* ---------- битовая оптика ---------- */
static uint64_t double_to_bits(double d) { uint64_t b; memcpy(&b, &d, 8); return b; }

/* классы канона ztrth: 0 +0, 1 -0, 2 +Inf, 3 -Inf, 4 qNaN, 5 sNaN, 6 sub, 7 normal */
static int classify(uint64_t b, uint64_t *payload) {
    uint64_t sign = b >> 63, exp = (b >> 52) & 0x7FF, mant = b & 0xFFFFFFFFFFFFFULL;
    *payload = 0;
    if (exp == 0x7FF) {
        if (mant == 0) return sign ? 3 : 2;
        *payload = mant & 0x7FFFFFFFFFFFFULL;
        return (mant >> 51) & 1 ? 4 : 5;
    }
    if (exp == 0) return mant ? 6 : (sign ? 1 : 0);
    return 7;
}

static void emit_marker(FILE *out, uint64_t b) {
    uint64_t p; int k = classify(b, &p);
    switch (k) {
        case 0: fputs("\"" PREFIX "+0\"", out); break;
        case 1: fputs("\"" PREFIX "-0\"", out); break;
        case 2: fputs("\"" PREFIX "+Inf\"", out); break;
        case 3: fputs("\"" PREFIX "-Inf\"", out); break;
        case 4: fprintf(out, "\"" PREFIX "qNaN:%013" PRIx64 "\"", p); break;
        case 5: fprintf(out, "\"" PREFIX "sNaN:%013" PRIx64 "\"", p); break;
        default: fprintf(out, "\"" PREFIX "hex:%016" PRIx64 "\"", b); break;
    }
}

/* ---------- число-лексер: c0 — первый символ ---------- */
static void lex_number(FILE *in, FILE *out, int c0, int py) {
    char tok[512]; size_t n = 0;
    int c = c0;

    /* py-слова: NaN, Infinity, -Infinity */
    if (py && (c == 'N' || c == 'I' || ((c == '-' || c == '+') ))) {
        int neg = 0;
        if (c == '-') { neg = 1; c = getc(in); }
        else if (c == '+') c = getc(in);
        if (c == 'N') {
            if (getc(in) == 'a' && getc(in) == 'N') { emit_marker(out, 0x7FF8000000000000ULL); return; }
            fputs("ztwire: syntax: 'N*' не 'NaN'\n", stderr); exit(1);
        }
        if (c == 'I') {
            if (getc(in)=='n' && getc(in)=='f' && getc(in)=='i' && getc(in)=='n' && getc(in)=='i' && getc(in)=='t' && getc(in)=='y') {
                emit_marker(out, neg ? 0xFFF0000000000000ULL : 0x7FF0000000000000ULL); return;
            }
            fputs("ztwire: syntax: 'I*' не 'Infinity'\n", stderr); exit(1);
        }
        if (neg || !isdigit(c)) { ungetc(c, in); c = '-'; } /* обычное число после знака */
    }

    /* RFC-число: -?(0|[1-9]\d*)(\.\d+)?([eE][+-]?\d+)? — здесь: мягкий сбор цифр, точность strtod */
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
    uint64_t b = double_to_bits(d);
    uint64_t p; int k = classify(b, &p);
    /* Маркерим только классы, гибнущие хотя бы на одном носителе (матрица потерь):
       -0 (js/jsonb), ±Inf и NaN (js/rust/py-RFC). +0, субнормали и normal
       переживают все носители — едут написанием как есть. */
    if (k == 1 || k == 2 || k == 3 || k == 4 || k == 5) emit_marker(out, b);
    else fputs(tok, out);
}

/* ---------- строка: собрать целиком, вернуть malloc-буфер без кавычек ---------- */
static char *read_string(FILE *in, size_t *lenp) {
    size_t cap = 64, n = 0; char *s = malloc(cap);
    int escape = 0, c;
    while ((c = getc(in)) != EOF) {
        if (n + 2 >= cap) { cap *= 2; s = realloc(s, cap); }
        if (escape) { escape = 0; s[n++] = (char)c; continue; } /* сырые байты эскейпов — как есть */
        if (c == '\\') { escape = 1; s[n++] = (char)c; continue; }
        if (c == '"') { s[n] = 0; if (lenp) *lenp = n; return s; }
        s[n++] = (char)c;
    }
    fputs("ztwire: unterminated string\n", stderr); exit(1);
}

/* эхо строки в out как JSON-строку (содержимое уже без внешних кавычек) */
static void put_json_string(FILE *out, const char *s) { fputc('"', out); fputs(s, out); fputc('"', out); }

/* ---------- decode: маркер -> написание цели. 0=не маркер, 1=заменили, 2=отказ ---------- */
static int decode_marker(const char *s, FILE *out, int py_target, int downgrade) {
    if (strncmp(s, PREFIX, PLEN) != 0) return 0;
    const char *t = s + PLEN;
    if (!strcmp(t, "+0"))  { fputs(py_target ? "0"   : "\"" PREFIX "+0\"",  out); return 1; }
    if (!strcmp(t, "-0"))  { fputs(py_target ? "-0.0": "\"" PREFIX "-0\"",  out); return 1; }
    if (!strcmp(t, "+Inf")){ fputs(py_target ? "Infinity" : "\"" PREFIX "+Inf\"", out); return 1; }
    if (!strcmp(t, "-Inf")){ fputs(py_target ? "-Infinity": "\"" PREFIX "-Inf\"", out); return 1; }
    if (!strncmp(t, "qNaN:", 5) || !strncmp(t, "sNaN:", 5)) {
        const char *hex = t + 5;
        if (strlen(hex) != 13 || t[0]=='s') {
            if (!py_target) { put_json_string(out, s); return 1; } /* rfc-цель: едет строкой */
            goto refuse;
        }
        char *end = NULL; unsigned long long p = strtoull(hex, &end, 16);
        if (end != hex + 13) { if (!py_target) { put_json_string(out, s); return 1; } goto refuse; }
        if (p == 0) { fputs(py_target ? "NaN" : "\"" PREFIX "qNaN:0000000000000\"", out); return 1; }
        if (downgrade) { fputs(py_target ? "NaN" : s, out); return 1; } /* явная потеря пейлоада */
        goto refuse;
    }
    if (!strncmp(t, "hex:", 4)) {
        const char *hex = t + 4;
        if (strlen(hex) != 16) { if (!py_target) { put_json_string(out, s); return 1; } goto refuse; }
        char *end = NULL; unsigned long long hb = strtoull(hex, &end, 16);
        if (end != hex + 16) { if (!py_target) { put_json_string(out, s); return 1; } goto refuse; }
        uint64_t p2; int hk = classify(hb, &p2);
        /* hex-эскейп числовых битов: %.17g гарантированно roundtrip-ится (DBL_DECIMAL_DIG);
           битовые паттерны Inf/NaN в hex запрещены — для них свои маркеры (согласованность) */
        if (hk == 2 || hk == 3 || hk == 4 || hk == 5) {
            if (!py_target) { put_json_string(out, s); return 1; }
            goto refuse;
        }
        double hd = 0; memcpy(&hd, &hb, 8);
        if (py_target) fprintf(out, "%.17g", hd); else { put_json_string(out, s); }
        return 1;
    }
    if (!strcmp(t, "bottom")) {
        if (!py_target) { put_json_string(out, s); return 1; }
        goto refuse;
    }
    return 0; /* "@zt:"-строка не по грамматике маркеров — чужая строка, не трогаем */
refuse:
    fprintf(stderr, "ztwire: refuse: '%s' невыразим в py-литералах без потери битов (флаг --downgrade для явной потери)\n", s);
    return 2;
}

/* ---------- инвентарь (диагностика) ---------- */
static long inv[8];
static void inventory_number(const char *tok) {
    double d = strtod(tok, NULL);
    uint64_t b = double_to_bits(d); uint64_t p; inv[classify(b, &p)]++;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fputs("использование: ztwire encode|decode|inventory [--dialect=rfc|py] [--target=rfc|py] [--downgrade]\n", stderr);
        return 1;
    }
    const char *mode = argv[1];
    int py = 0, py_target = 0, downgrade = 0;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--dialect=py")) py = 1;
        else if (!strcmp(argv[i], "--dialect=rfc")) py = 0;
        else if (!strcmp(argv[i], "--target=py")) py_target = 1;
        else if (!strcmp(argv[i], "--target=rfc")) py_target = 0;
        else if (!strcmp(argv[i], "--downgrade")) downgrade = 1;
        else { fprintf(stderr, "ztwire: неизвестный флаг %s\n", argv[i]); return 1; }
    }
    FILE *in = stdin, *out = stdout;
    int c;
    long rc = 0;

    if (!strcmp(mode, "encode")) {
        while ((c = getc(in)) != EOF) {
            if (c == '"') { char *s = read_string(in, NULL); put_json_string(out, s); free(s); }
            else if (isdigit(c) || c == '-' || (py && (c == 'N' || c == 'I' || c == '+')))
                lex_number(in, out, c, py);
            else fputc(c, out);
        }
    }
    else if (!strcmp(mode, "decode")) {
        while ((c = getc(in)) != EOF) {
            if (c == '"') {
                char *s = read_string(in, NULL);
                int r = decode_marker(s, out, py_target, downgrade);
                if (r == 2) rc = 2;
                else if (r == 0) put_json_string(out, s);
                free(s);
            }
            else fputc(c, out);
        }
    }
    else if (!strcmp(mode, "inventory")) {
        while ((c = getc(in)) != EOF) {
            if (c == '"') { char *s = read_string(in, NULL); free(s); } /* строки не считаем */
            else if (isdigit(c) || c == '-' || c == 'N' || c == 'I') {
                char tok[512]; size_t n = 0; tok[n++] = (char)c;
                while ((c = getc(in)) != EOF && n < sizeof(tok)-1 &&
                       (isdigit(c) || c=='.' || c=='e' || c=='E' || c=='+' || c=='-')) tok[n++] = (char)c;
                tok[n] = 0; if (c != EOF) ungetc(c, in);
                inventory_number(tok);
            }
        }
        const char *names[8] = {"+0","-0","+Inf","-Inf","qNaN","sNaN","subnormal","normal"};
        for (int i = 0; i < 8; i++) if (inv[i]) printf("%s %ld\n", names[i], inv[i]);
    }
    else { fprintf(stderr, "ztwire: неизвестный режим '%s'\n", mode); return 1; }

    return rc ? 2 : 0;
}
