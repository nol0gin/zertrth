/* zertrth — правдивый ноль. Канонический слой особых числовых значений.
 * Чистый C, freestanding-дух: только <stdint.h> и <string.h>.
 * Ядро не знает ни одного изучаемого языка: оно знает биты и выносит приговор.
 */
#ifndef ZERTRTH_H
#define ZERTRTH_H

#include <stdint.h>

/* Класс особого значения — канон решётки. */
typedef enum {
    ZT_NORMAL = 0, /* обычное число */
    ZT_POS_ZERO,   /* +0 (в IEEE-754: знак 0, экспонента 0, мантисса 0) */
    ZT_NEG_ZERO,   /* -0 (знак 1, экспонента 0, мантисса 0) */
    ZT_POS_INF,
    ZT_NEG_INF,
    ZT_QUIET_NAN,  /* тихий NaN */
    ZT_SIGNAL_NAN, /* сигнальный NaN */
    ZT_BOTTOM,     /* ⊥ — ещё не число: частичный литерал или незавершённый разбор */
    ZT_CLASS_COUNT
} zt_class;

/* Приговор для пары представлений (источник → приёмник). */
typedef enum {
    ZT_VERDICT_KEEPS = 0,      /* значение переживает переход */
    ZT_VERDICT_SILENT_LOSS,    /* теряется молча (знак, NaN → null...) */
    ZT_VERDICT_CRASHES,        /* приёмник падает/отказывает */
    ZT_VERDICT_DISTORTS,       /* искажается (NaN → строка "NaN" в JSON...) */
    ZT_VERDICT_UNTESTED        /* зонд не ходил */
} zt_verdict;

/* Канонические имена классов и приговоров — единственный текст ядра. */
const char *zt_class_name(zt_class c);
const char *zt_verdict_name(zt_verdict v);

/* Классификация по битам IEEE-754 binary64 (big-endian представление не важна:
 * функция принимает uint64_t как есть, порядок байт — на стороне вызывающего). */
zt_class zt_class_from_bits(uint64_t bits);
zt_class zt_class_from_double(double x);

/* Каноническое имя значения: "normal", "+0", "-0", "+Inf", "-Inf", "qNaN",
 * "sNaN", "bottom". Стабильно и не зависит от языка-носителя. */
const char *zt_canon(zt_class c);

/* Парсинг литерала особого класса из строки вида "-0", "+0", "NaN", "-Inf",
 * "bottom". Возвращает ZT_BOTTOM при незнакомой строке (честная дыра, не ошибка). */
zt_class zt_class_from_literal(const char *s);

#endif /* ZERTRTH_H */
