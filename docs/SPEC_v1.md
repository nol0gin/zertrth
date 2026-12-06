# ztrth wire protocol — Specification v1 (2026-12-06)

Status: draft v1, frozen grammar. Product: ztrth, port: ztwire.
Audience: implementers of language ports (Go, PHP, Lua, Java, C#, Haskell, …).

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
```

- `qNaN`/`sNaN` payload = low 52 bits of the pattern (13 hex digits).
- `hex:` is the raw binary64 pattern (escape hatch for bit-exact traffic);
  Inf/NaN bit patterns inside `hex:` are a protocol violation — those classes
  have their own markers.
- The whole string space starting with `"@zt:"` is **reserved by the protocol**.
  User data MUST NOT rely on such strings surviving decode unchanged.

## 4. encode (specials → markers)

- Input dialects: `rfc` (RFC 8259 numbers only) or `py` (additionally bare
  `NaN`, `Infinity`, `-Infinity` as emitted by python's `json.dumps`).
- One pass over the byte stream: no parse tree, no per-value observation in the
  hot path. Diagnostics (inventory) is a separate mode.
- Classes `-0, +Inf, -Inf, qNaN, sNaN` → markers. `+0, subnormal, normal` →
  their spelling, byte-for-byte. Strings and structure pass untouched.

## 5. decode (markers → carrier values)

Targets:
- `rfc` — markers stay strings (inert transport through strict JSON landscapes).
- `py` — carrier literals where bits are exact:
  `+0→0`, `-0→-0.0`, `+Inf→Infinity`, `-Inf→-Infinity`, `qNaN:0000000000000→NaN`,
  `hex:<numeric bits>→%.17g` (C-guaranteed roundtrip, `DBL_DECIMAL_DIG`).

Hard refusals (non-zero exit, reason on stderr — **never a silent loss**):
- payload qNaN/sNaN in a py target (literal cannot carry the payload);
- sNaN anywhere the carrier cannot keep the signaling class;
- `hex:` with Inf/NaN bit patterns;
- `bottom`.
`--downgrade` opts into the explicit, documented loss: payloaded NaN → system qNaN.

## 6. Conformance (acceptance bar for a port)

A port is compliant when, for every vector in `vectors.json`:
1. `encode → real carrier boundary → decode` returns the original bits
   (bit-exact comparison, `zt_judge`);
2. spellings of `+0/subnormal/normal` vectors are byte-identical after encode;
3. a payloaded qNaN/sNaN refused by decode without `--downgrade` exits non-zero;
4. the carrier boundary used in the test is **real** (an actual runtime of that
   language/library, not a mock) — reference boundaries: node JSON (text lane),
   WASM f64/i64 reinterpret lanes (binary lane, `probes/wasm_boundary.wat`).

## 7. Versioning

v1 grammar is frozen. Breaking changes ship as a new prefix (`@zt2:`); v1 markers
stay decodable forever. Ports declare the implemented spec version.

## 8. Port obligations

- MUST: keep the refusal semantics; never rewrite non-marker spellings;
  reserve `@zt:` strings; expose encode/decode/inventory as pure stream functions.
- MUST NOT: depend on package registries for delivery (static binary preferred);
  add runtime per-value telemetry to the hot path.
- Reference C implementation: `tools/ztwire.c` (streaming, static build in Makefile).
