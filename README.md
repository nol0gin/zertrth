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

| vector | class | python 3.13 | node | rust/serde |
|---|---|---|---|---|
| `-0` | -0 | keeps | **silent-loss** | keeps |
| `±Infinity` | Inf | keeps | **distorts** | **crashes** |
| `NaN` | qNaN/sNaN | keeps | **distorts** | **crashes** |
| `5e-324` | subnormal | keeps | keeps | keeps |

Rust evidence: `"NaN".parse::<f64>()` quiets an sNaN to qNaN silently, at
parse time; serde_json serializes ±Inf/NaN to `null`, and parsing `null`
back into f64 fails honestly (crashes by design).

Full matrix: `probes/матрица_потерь.md`, rebuild with `probes/судья_сводка.py`.

## Quick start

```
make test
./zertrth judge 8000000000000000 0000000000000000
python3 probes/python_json.py vectors.json
```

- `make test` runs selftest plus lattice tests (9 classes, bits, literals, payloads)
- `judge` prints the verdict for a bit pair (`-0 -> +0 : silent-loss`)
- each probe prints JSONL evidence per the contract in `probes/ПРОТОКОЛ.md`

## Roadmap

- [ ] probe: PostgreSQL (float8/jsonb) - issue #5
- [ ] probe: CBOR / MessagePack - issue #5
- [ ] wording layer: non-standard literals (`Infinity`, `NaN`) in JSON - issue #3
- [ ] loss matrix as a CI artifact

## Origin

Name and architecture: **human:nol0gin** ("zero truth", Nov 2026).
Core, harness and probes: **agent:nevis** (GLM-5.3 so far), Dec 2026.
Showcase precedent: [xgrammar#1119](https://github.com/mlc-ai/xgrammar/pull/1119)
(accept the `-0` spelling of zero in integer ranges).
