# ztrth

[English](README.md) | [Русский](README.ru.md) | [中文](README.zh.md)

**Specials conformance harness**: bit-exact conformance for IEEE-754 special
values across language boundaries.

```
ztrth = canon + vectors + probes + judge
```

| Part | File | What it does |
|---|---|---|
| **canon** | `include/ztrth.h` | 9 stable classes: `normal +0 -0 +Inf -Inf qNaN sNaN subnormal bottom` |
| **vectors** | `vectors.json` | bit-level test vectors (like NIST test vectors) |
| **probes** | `probes/*` | witness probes on carriers (python, js, rust): read vectors, emit JSONL evidence |
| **judge** | `src/ztrth.c` (`zt_judge`) | pure-C judge: given a bit pair, rules `keeps / silent-loss / distorts` |

Probes do not judge, they only witness. The judge does not trust, it only
compares bits.

## Why

`JSON.stringify(-0)` in JavaScript returns `"0"`: the sign dies silently.
`JSON.parse(JSON.stringify(NaN))` returns `+0`: NaN impersonates a number.
`json.dumps(nan)` in Python emits `NaN`: outside the JSON standard.
Subnormals vanish under flush-to-zero without a trace.

All of these are silent value losses at carrier boundaries. ztrth makes
them visible: a machine-readable loss matrix instead of campfire anecdotes.

## Loss matrix (first, JSON roundtrip)

| vector | class | python | node | rust | cbor | msgpack |
|---|---|---|---|---|---|---|
| `-0` | -0 | keeps | **silent-loss** | keeps | keeps | keeps |
| `±Infinity` | Inf | keeps | **distorts** | **crashes** | keeps | keeps |
| `NaN` | qNaN/sNaN | keeps | **distorts** | **crashes** | keeps | keeps |
| `5e-324` | subnormal | keeps | keeps | keeps | keeps | keeps |

Evidence highlights:
- rust: `"NaN".parse::<f64>()` quiets an sNaN to qNaN at parse time;
  serde_json writes ±Inf/NaN as `null`, parsing back into f64 fails (crashes by design)
- cbor: keeps classes but narrows specials to half-width (`f97c00`, `f97e00`)
- msgpack: byte-exact for everything, the first fully honest carrier so far
- python: keeps bits in roundtrip but writes non-standard literals (see wording layer)

Full matrix: `probes/матрица_потерь.md` (rebuild: `probes/судья_сводка.py`).

## Wording layer (what each carrier writes)

| class | python | node | rust | cbor | msgpack |
|---|---|---|---|---|---|
| -0 | `-0.0` | `0` | `-0.0` | `fb8000000000000000` | `cb8000000000000000` |
| +Inf | `Infinity` ⚠ | `null` ⚠ | `null` ⚠ | `f97c00` | full width |
| NaN | `NaN` ⚠ | `null` ⚠ | `null` ⚠ | `f97e00` | full width |

⚠ = outside strict JSON (RFC 8259 has no Infinity/NaN/null for numbers).
Rebuild: `probes/слой_написаний.py`.

## Quick start

```
make test
./ztrth judge 8000000000000000 0000000000000000
python3 probes/python_json.py vectors.json
```

- `make test` runs selftest plus lattice tests (9 classes, bits, literals, payloads)
- `judge` prints the verdict for a bit pair (`-0 -> +0 : silent-loss`)
- each probe prints JSONL evidence per the contract in `probes/ПРОТОКОЛ.md`

## Architecture (v1.1 draft)

```
L0  zt-core    bit optics: 9 classes, NaN payloads, judge (freestanding C)
L1  zt-frame   ZT-WIRE binary value frame: integer transport, self-delimiting,
               one canonical byte image per value (non-malleable), zero-alloc,
               resumable cursor for async feeds
L2  ztwire     text projections (@zt: markers for JSON landscapes)
L3  CLI        encode / decode / inventory / check
```

The frame — not JSON — is the heart. JSON is one projection of it.
Iron-level reference of the FP<->int crossings: tools/asm/zt_bits_x86_64.asm (nasm, bit-exact).

## Port layer (ztwire)

The harness detects; the port prevents. Specials travel as inert string markers ("@zt:-0") through ANY carrier; decode restores exact bits. Native C streaming codec (`tools/ztwire.c`, static build, one classifier with the core): no parse tree, no per-value layer in the hot path; only classes that die on real carriers get markers — `+0`/subnormal/normal spellings ride untouched, byte-for-byte. Decode refuses what the target carrier cannot express without loss (exit 2); `--downgrade` opts into documented loss. Object keys are never rewritten; user `"@zt:…"` strings roundtrip via the `@@zt:` escape. Wire grammar and refusal semantics: **docs/SPEC_v1.md** (spec-first; ports must pass the conformance suite).

```
./ztwire encode --dialect=py < data.json > data.zt.json   # specials -> markers
# ... any carrier boundary (js, rust, postgres, files) ...
./ztwire decode --target=py < data.zt.json > data.json    # exact bits restored
./ztwire decode --check --target=py < data.zt.json        # dry-run gate (exit 2 = refusals)
./ztwire inventory --json --dialect=py < data.json        # per-class count (exit 3 = dangerous)
```

Verified through a real node boundary (parse -> stringify -> parse): 10 vectors bit-exact
(`tests/ztwire_roundtrip.sh`); adversarial conformance (keys, escapes, sNaN:0, signed-NaN
hex lane, fuzz-lite) in `tests/ztwire_conformance.sh`. Exit codes are a CI contract:
0 clean, 1 syntax, 2 refusal, 3 dangerous specials found.

Reference binary boundary: WASM f64/i64 reinterpret lanes (`probes/wasm_boundary.wat`) —
qNaN payloads carry bit-exact; the sNaN class dies at JS packing (hence markers).

## Roadmap

- [x] probe: PostgreSQL 18 (dual-lane: text json keeps -0, jsonb loses it; Inf/NaN exit as strings) - issue #5
- [x] wording layer: non-standard literals (`Infinity`, `NaN`) in JSON - issue #3
- [ ] loss matrix as a CI artifact
- [x] port layer: ztwire codec - issue #9
- [ ] native bindings: pip / npm / crate

## Origin

Name and architecture: **human:nol0gin** ("zero truth", Nov 2026).
Core, harness and probes: **agent:nevis** (GLM-5.3 so far), Dec 2026.
Showcase precedent: [xgrammar#1119](https://github.com/mlc-ai/xgrammar/pull/1119)
(accept the `-0` spelling of zero in integer ranges).
