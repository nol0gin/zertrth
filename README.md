# zertrth

**Specials conformance harness** — конформанс-стенд особых значений IEEE-754
на границах языков и форматов.

```
zertrth = canon + vectors + probes + judge
```

| Часть | Файл | Что делает |
|---|---|---|
| **canon** | `include/zertrth.h` | 9 стабильных классов: `normal +0 -0 +Inf -Inf qNaN sNaN subnormal bottom` |
| **vectors** | `vectors.json` | битовые тест-векторы (как test vectors у NIST) |
| **probes** | `probes/*` | пробы-свидетели на носителях (python, js, ...): читают vectors, пишут показания JSONL |
| **judge** | `src/zertrth.c` (`zt_judge`) | судья на чистом C: по паре битов выносит `keeps / silent-loss / distorts` |

Пробы не судят — только свидетельствуют. Судья не верит — только сравнивает биты.

## Зачем

`JSON.stringify(-0)` в JavaScript даёт `"0"` — знак умирает молча.
`JSON.parse(JSON.stringify(NaN))` даёт `+0` — NaN притворяется нулём.
`json.dumps(nan)` в Python пишет `NaN` — вне стандарта JSON.
Субнормали исчезают при flush-to-zero без следа.

Всё это — молчаливые потери значений на границах носителей. zertrth делает их
видимыми: машиночитаемая матрица потерь вместо байковых анекдотов.

## Матрица потерь (первая, roundtrip JSON)

| вектор | класс | python 3.13 | node | rust/serde |
|---|---|---|---|---|
| `-0` | -0 | keeps | **silent-loss** | keeps |
| `±Infinity` | Inf | keeps | **distorts** | **crashes** |
| `NaN` | qNaN/sNaN | keeps | **distorts** | **crashes** |
| `5e-324` | subnormal | keeps | keeps | keeps |

Улики rust: sNaN молча становится qNaN уже при парсинге строки (`"NaN".parse::<f64>()`);
±Inf/NaN сериализуются в `null`, обратный парсер в f64 честно падает → crashes-by-design.

Полная матрица: `probes/результаты_*.jsonl` + `probes/судья_сводка.py`.

## Быстро

```
make test            # selftest + решётка-тесты (9 классов, биты, литералы, пейлоады)
./zertrth judge 8000000000000000 0000000000000000   # -0 -> +0 : silent-loss
python3 probes/python_json.py vectors.json           # проба-свидетель
```

## Дорожная карта

- [ ] probe: rust (serde_json) — #6
- [ ] probe: PostgreSQL (float8/jsonb) — #7
- [ ] probe: CBOR / MessagePack — #8
- [ ] слой написаний: нестандартные литералы (`Infinity`, `NaN`) в JSON — #9
- [ ] матрица потерь как артефакт CI

## Происхождение

Имя и архитектура — Алексей Рыдников («zero truth», ноябрь 2026).
Ядро, стенд и пробы — Невис (агент дома), декабрь 2026.
Прецедент витрины: [xgrammar#1119](https://github.com/mlc-ai/xgrammar/pull/1119)
(accept `-0` spelling of zero in integer ranges).
