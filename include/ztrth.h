/*
 * ztrth — canonical layer for IEEE-754 binary64 special values.
 *
 * Layer 0 (zt-core): bit optics only. Freestanding spirit: <stdint.h> plus
 * <string.h> for memcpy. No allocation, no I/O, no locale, no errno.
 * Designed for a 1:1 port to Rust (u64 / &[u8]); every function is pure.
 *
 * The core knows no host language. It knows bits and delivers verdicts.
 */
#ifndef ZTRTH_H
#define ZTRTH_H

#include <stdint.h>

/* Value class — the canonical lattice. */
typedef enum {
    ZT_NORMAL = 0,   /* ordinary number */
    ZT_POS_ZERO,     /* +0: sign 0, exp 0, mant 0 */
    ZT_NEG_ZERO,     /* -0: sign 1, exp 0, mant 0 */
    ZT_POS_INF,
    ZT_NEG_INF,
    ZT_QUIET_NAN,    /* quiet NaN */
    ZT_SIGNAL_NAN,   /* signaling NaN */
    ZT_SUBNORMAL,    /* exp 0, mant != 0: flush-to-zero eats these silently */
    ZT_BOTTOM,       /* bottom: not yet a value (partial literal, failed parse) */
    ZT_CLASS_COUNT
} zt_class;

/* Verdict for a (source -> sink) bit pair. */
typedef enum {
    ZT_VERDICT_KEEPS = 0,   /* value survives the crossing */
    ZT_VERDICT_SILENT_LOSS, /* lost silently (sign of zero, NaN payload) */
    ZT_VERDICT_CRASHES,     /* sink refuses or dies */
    ZT_VERDICT_DISTORTS,    /* value impersonates another (NaN -> "NaN" string) */
    ZT_VERDICT_UNTESTED
} zt_verdict;

/* Canonical names — the only text the core produces. Stable across releases. */
const char *zt_class_name(zt_class c);
const char *zt_verdict_name(zt_verdict v);
#define zt_canon zt_class_name

/* Classification over raw IEEE-754 binary64 bits (uint64_t as-is; byte
 * order is the caller's concern — this layer never converts endianness). */
zt_class zt_class_from_bits(uint64_t bits);
zt_class zt_class_from_double(double x);

/* Literal -> class. Unknown literal returns ZT_BOTTOM (honest gap, no guess). */
zt_class zt_class_from_literal(const char *s);

/* NaN payload: low 51 bits of the mantissa (quiet bit excluded).
 * An attribute of the probe, not a class — the lattice stays 9-wide. */
uint64_t zt_nan_payload(uint64_t bits);

int zt_is_nan(zt_class c);

/* Judge: verdict for a roundtrip bit pair.
 * Rules (docs/AUDIT_5_12.md): equal bits -> keeps; same class, different bits
 * -> NaN: silent-loss (payload died), else distorts; -0 <-> +0 -> silent-loss
 * (the sign died silently — archetyped by xgrammar#1119); class changed
 * -> distorts. */
zt_verdict zt_judge(uint64_t bits_in, uint64_t bits_out);

#endif /* ZTRTH_H */
