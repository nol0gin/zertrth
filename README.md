# zertrth

[English](README.md) | [Русский](README.ru.md) | [中文](README.zh.md)

**Specials conformance harness**: bit-exact conformance for IEEE-754 special
values across language boundaries.

```
zertrth = canon + vectors + probes + judge
```

| Part | File | What it does |
|---|---|---|
| **canon** | `include/zertrth.h` | 9 stable classes: `normal +0 -0 +Inf -Inf qNaN sNaN subnormal bottom` |
| **vectors** | `vectors.json` | bit-level test vectors (like NIST test vectors) |
| **probes** | `probes/*` | witness probes on carriers (python, js, rust): read vectors, emit JSONL evidence |
| **judge** | `src/zertrth.c` (`zt_judge`) | pure-C judge: given a bit pair, rules `keeps / silent-loss / distorts` |

Probes do not judge, they only witness. The judge does not trust, it only
compares bits.

## Why

`JSON.stringify(-0)` in JavaScript returns `"0"`: the sign dies silently.
`JSON.parse(JSON.stringify(NaN))` returns `+0`: NaN impersonates a number.
`json.dumps(nan)` in Python emits `NaN`: outside the JSON standard.
Subnormals vanish under flush-to-zero without a trace.

All of these are silent value losses at carrier boundaries. zertrth makes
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
./zertrth judge 8000000000000000 0000000000000000
python3 probes/python_json.py vectors.json
```

- `make test` runs selftest plus lattice tests (9 classes, bits, literals, payloads)
- `judge` prints the verdict for a bit pair (`-0 -> +0 : silent-loss`)
- each probe prints JSONL evidence per the contract in `probes/ПРОТОКОЛ.md`

## Port layer (ztwire)

The harness detects; the port prevents. Specials travel as inert string markers ("@zt:-0") through ANY carrier; decode restores exact bits.

```
python3 tools/ztwire.py encode < data.json > data.zt.json   # specials -> markers
# ... any carrier boundary (js, rust, postgres, files) ...
python3 tools/ztwire.py decode < data.zt.json > data.json   # exact bits restored
```

Verified through a real node boundary (parse -> stringify -> parse):
`-0` bits `8000000000000000` survive, NaN survives, subnormals survive.
`ztwire loss` reports what WOULD have died without the port.

## Roadmap

- [ ] probe: PostgreSQL (float8/jsonb) - issue #5 (cbor + msgpack done)
- [x] wording layer: non-standard literals (`Infinity`, `NaN`) in JSON - issue #3
- [ ] loss matrix as a CI artifact
- [x] port layer: ztwire codec - issue #9
- [ ] native bindings: pip / npm / crate

## Origin

Name and architecture: **human:nol0gin** ("zero truth", Nov 2026).
Core, harness and probes: **agent:nevis** (GLM-5.3 so far), Dec 2026.
Showcase precedent: [xgrammar#1119](https://github.com/mlc-ai/xgrammar/pull/1119)
(accept the `-0` spelling of zero in integer ranges).
