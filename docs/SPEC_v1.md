# ztrth wire protocol — Specification v1 (2026-12-06)

Status: draft v1, frozen grammar. Product: ztrth, port: ztwire.
Audience: implementers of language ports (Go, PHP, Lua, Java, C#, Haskell, …).

## 0. Layering (v1.1: the binary frame is the heart; text is a projection)

```
L0  zt-core    bit optics: classes, payloads, judge (C, freestanding)
L1  zt-frame   ZT-WIRE binary value frame — INTEGER transport, self-delimiting,
               canonical byte form, zero allocation, resumable cursor
L2  ztwire     text projections of the frame (@zt: markers for JSON landscapes)
L3  CLI        encode/decode/inventory/check wrappers
```

## 0.1 ZT-WIRE binary frame (see include/ztframe.h)

Stream of self-delimiting frames, every tag fixes its body size:

| tag | body | meaning |
|---|---|---|
| 0x01 FLOAT64 | 8B raw bits | normal and subnormal values |
| 0x02 POS_ZERO, 0x03 NEG_ZERO, 0x04 POS_INF, 0x05 NEG_INF, 0x09 BOTTOM | — | class is the value |
| 0x06 QUIET_NAN | 7B payload | zero body when payload == 0 |
| 0x07 SIGNAL_NAN | 7B payload | MUST be non-zero (zero is +Inf bits) |
| 0x08 BITS | 8B raw bits | escape lane: NaN with the sign bit set |

Canonical-form guarantees (enforced by encoder AND decoder):
one value — one byte image. A signed transaction over a frame cannot be
reshaped into a second valid encoding of the same value (non-malleable).
The reader is a pure cursor: no allocation, no pointers in payloads, flat
frames (no recursion), fixed body sizes — malformed input returns -1, never
crashes; 20k-case fuzz holds. Copy the cursor struct to freeze position for
async feeds.


## 1. Terms

- **value class** — one of the 9 canonical classes of IEEE-754 binary64:
  `+0, -0, +Inf, -Inf, qNaN, sNaN, subnormal, normal, bottom` (see `include/ztrth.h`).
- **carrier** — any JSON-ish transport that moves values as text or bytes
  (python json, JS JSON, rust serde_json, PostgreSQL json/jsonb, CBOR, MessagePack, WASM f64 lanes).
- **spelling** — the exact textual form of a number (`0`, `-0.0`, `1e2`). Spellings of
  normal/subnormal values are sacred: ports MUST NOT rewrite them.
- **marker** — an inert JSON string that stands for a value class or a bit pattern.

## 2. Motivation (what dies where — measured, see probes/матрица_потерь.md)

| class | py text | JS JSON | rust serde | PG jsonb | WASM carry |
|---|---|---|---|---|---|
| -0 | keeps | **silent-loss** | keeps | **silent-loss** | keeps |
| ±Inf | keeps (non-RFC spelling) | **distorts→null** | **crashes** | distorts→string | keeps |
| NaN | keeps (non-RFC spelling) | **distorts→null** | **crashes** | distorts→string | keeps |
| NaN payload | **quieted** (dumps writes `NaN`) | — | — | no payload lane | **keeps** |
| sNaN class | quieted | — | — | — | **quieted at JS packing** |

Rule of the protocol: **only classes that die on at least one major carrier get markers.**
`+0`, `subnormal`, `normal` ride their own spelling everywhere measured — untouched.

## 3. Marker grammar (ABNF)

```
marker = "@zt:" ( "+0" / "-0" / "+Inf" / "-Inf"
        / "qNaN:" 13HEXDIG / "sNaN:" 13HEXDIG
        / "hex:" 16HEXDIG / "bottom" )
; constraints beyond the grammar:
;   sNaN payload MUST NOT be zero (bits 7FF0000000000000 are +Inf, not NaN)
;   qNaN:/sNaN: markers denote POSITIVE NaN only;
;   a NaN with the sign bit set MUST travel via "hex:" (bit channel)
```

- `qNaN`/`sNaN` payload = low 51 bits of the pattern (13 hex digits, quiet bit excluded).
- `hex:` is the raw binary64 pattern — the bit-exact channel for anything the short
  markers cannot name (signed NaN included). An `rfc`-target carries any `hex:` marker
  inertly; a `py`-target refuses non-numeric bit patterns (refusals, §5).
- Markers MUST be written without JSON escape sequences (`"@zt:\u002b0"` is a
  protocol violation; decoders match raw bytes).
- **User-string escape:** any user string starting with `"@zt:"` is escaped by
  encode to `"@@zt:…"` (both keys and values) and restored by decode. The roundtrip
  of arbitrary strings is total.

## 4. encode (specials → markers)

- Input dialects: `rfc` (RFC 8259 numbers only) or `py` (additionally bare
  `NaN`, `Infinity`, `-Infinity` as emitted by python's `json.dumps`).
- One pass over the byte stream: no parse tree, no per-value observation in the
  hot path. Diagnostics (inventory) is a separate mode.
- Classes `-0, +Inf, -Inf, qNaN, sNaN` → markers. `+0, subnormal, normal` →
  their spelling, byte-for-byte. Strings and structure pass untouched.

## 5. decode (markers → carrier values)

**Keys are never rewritten.** Marker substitution applies only to string *values*
(an object key is detected by the `:` that follows it). `@@zt:`-unescaping applies
to all strings. This closes the key-collision hole (audit 6.12).

Targets:
- `rfc` — markers stay strings (inert transport through strict JSON landscapes).
- `py` — carrier literals where bits are exact:
  `+0→0`, `-0→-0.0`, `+Inf→Infinity`, `-Inf→-Infinity`, `qNaN:0000000000000→NaN`,
  `hex:<numeric bits>→%.17g` (C-guaranteed roundtrip, `DBL_DECIMAL_DIG`).

Hard refusals (exit 2, reason on stderr — **never a silent loss**):
- payload qNaN/sNaN in a py target (literal cannot carry the payload);
- sNaN anywhere the carrier cannot keep the signaling class;
- `hex:` with Inf/NaN bit patterns in a py target (rfc carries them inertly);
- `bottom`; `sNaN:0000000000000` in any target (grammar violation: those bits are +Inf).
`--downgrade` opts into the explicit, documented loss: payloaded NaN → system qNaN.

**Exit-code contract (for CI gates):** 0 clean; 1 usage/syntax; 2 decode refusal;
3 `inventory`/`--check` found dangerous specials. Decode writes the stream as it
goes and is **not atomic** across a refusal — run `--check` first when partial
output is unacceptable (it is dry: nothing hits stdout).

**Locale:** `%.17g` output assumes the C locale. Embedders must not call
`setlocale(LC_NUMERIC, …)` to a comma-decimal locale around the codec (§8).

## 6. Conformance (acceptance bar for a port)

A port is compliant when, for every vector in `vectors.json`:
1. `encode → real carrier boundary → decode` returns the original bits
   (bit-exact comparison, `zt_judge`);
2. spellings of `+0/subnormal/normal` vectors are byte-identical after encode;
3. a payloaded qNaN/sNaN refused by decode without `--downgrade` exits non-zero;
4. the carrier boundary used in the test is **real** (an actual runtime of that
   language/library, not a mock) — reference boundaries: node JSON (text lane),
   WASM f64/i64 reinterpret lanes (binary lane, `probes/wasm_boundary.wat`);
5. object keys survive decode untouched; user `"@zt:…"` strings roundtrip via
   the `@@zt:` escape (`tests/ztwire_conformance.sh`, cases A–G);
6. random byte input never crashes the codec (fuzz-lite bar: exit codes stay
   below 128; syntax refusal exit 1 on garbage is legitimate honest behavior).

## 7. Versioning

v1 grammar is frozen. Breaking changes ship as a new prefix (`@zt2:`); v1 markers
stay decodable forever. Ports declare the implemented spec version.

## 8. Port obligations

- MUST: keep the refusal semantics; never rewrite non-marker spellings;
  reserve `@zt:` strings; expose encode/decode/inventory as pure stream functions.
- MUST NOT: depend on package registries for delivery (static binary preferred);
  add runtime per-value telemetry to the hot path.
- Reference C implementation: `tools/ztwire.c` (streaming, static build in Makefile).
