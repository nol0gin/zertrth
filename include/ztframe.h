/*
 * ztframe — ZT-WIRE binary value frame (layer 1).
 *
 * A minimal INTEGER transport for IEEE-754 binary64 values across runtime
 * boundaries (Haskell -> Go -> Lean -> asm -> python and back). It is not a
 * document format and does not compete with CBOR/MessagePack: containers are
 * the outer protocol's business. This layer moves VALUES, bit-exact, with one
 * canonical byte form per value (non-malleable), zero allocation, and a
 * resumable cursor (async-safe: feed chunks, the cursor remembers position).
 *
 * Frame grammar (all integers big-endian, every tag fixes its body size —
 * the stream is self-delimiting, no length ambiguity anywhere):
 *
 *   stream := frame*
 *   frame  := tag body
 *   tag 0x01 FLOAT64    body = 8B raw bits ; normals and subnormals
 *   tag 0x02 POS_ZERO   body = -
 *   tag 0x03 NEG_ZERO   body = -
 *   tag 0x04 POS_INF    body = -
 *   tag 0x05 NEG_INF    body = -
 *   tag 0x06 QUIET_NAN  body = 7B payload  ; 7 zero bytes when payload == 0
 *   tag 0x07 SIGNAL_NAN body = 7B payload  ; MUST be non-zero
 *   tag 0x08 BITS       body = 8B raw bits ; escape: signed NaN only
 *   tag 0x09 BOTTOM     body = -
 *
 * Canonical form rules (enforced by zt_frame_canonical and by the encoder):
 *   - FLOAT64 must carry normal/subnormal bits (specials have their tags);
 *   - SIGNAL_NAN payload must be non-zero (zero payload is +Inf bits);
 *   - BITS is valid only for NaN patterns with the sign bit set.
 * One value, one byte image — signed transactions cannot be reshaped.
 *
 * Security posture: no allocation, no pointers in payloads, no execution of
 * data, fixed body sizes, depth-free (flat frames). Malformed input returns
 * an error code, never crashes.
 */
#ifndef ZTFRAME_H
#define ZTFRAME_H

#include <stdint.h>
#include <stddef.h>

enum {
    ZT_F_FLOAT64    = 0x01,
    ZT_F_POS_ZERO   = 0x02,
    ZT_F_NEG_ZERO   = 0x03,
    ZT_F_POS_INF    = 0x04,
    ZT_F_NEG_INF    = 0x05,
    ZT_F_QUIET_NAN  = 0x06,
    ZT_F_SIGNAL_NAN = 0x07,
    ZT_F_BITS       = 0x08,
    ZT_F_BOTTOM     = 0x09
};

typedef struct {
    uint8_t  tag;     /* ZT_F_* */
    uint64_t bits;    /* full binary64 pattern where applicable, else 0 */
    uint64_t payload; /* NaN payload where applicable, else 0 */
} zt_value;

/* Encode one value (tag + bits) into buf. Returns bytes written,
 * or 0 if cap is too small or the (tag, bits) pair is not canonical.
 * The function refuses to produce a non-canonical frame. */
size_t zt_frame_put(uint8_t *buf, size_t cap, uint8_t tag, uint64_t bits);

/* Resumable cursor over a frame stream. Copy the struct to freeze position. */
typedef struct {
    const uint8_t *p;
    const uint8_t *end;
} zt_reader;

void zt_reader_init(zt_reader *r, const uint8_t *buf, size_t len);

/* Decode the next frame. Returns 1 on success, 0 on end of stream,
 * -1 on malformed input (short body, unknown tag, non-canonical frame). */
int zt_frame_get(zt_reader *r, zt_value *out);

/* Whole-buffer canonical check: every frame well-formed and canonical. */
int zt_frame_canonical(const uint8_t *buf, size_t len);

/* Tag for a raw binary64 pattern under canonical rules (0 on error). */
uint8_t zt_tag_for_bits(uint64_t bits);

#endif /* ZTFRAME_H */
