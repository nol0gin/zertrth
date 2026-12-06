# zertrth

[English](README.md) | [Русский](README.ru.md) | [中文](README.zh.md)

**Конформанс-стенд особых значений** (specials conformance harness): битово
точная проверка поведения IEEE-754 specials на границах языков и форматов.

```
zertrth = канон + векторы + пробы + судья
```

| Часть | Файл | Что делает |
|---|---|---|
| **канон** | `include/zertrth.h` | 9 стабильных классов: `normal +0 -0 +Inf -Inf qNaN sNaN subnormal bottom` |
| **векторы** | `vectors.json` | битовые тест-векторы (как test vectors у NIST) |
| **пробы** | `probes/*` | пробы-свидетели на носителях (python, js, rust): читают vectors, пишут показания JSONL |
| **судья** | `src/zertrth.c` (`zt_judge`) | судья на чистом C: по паре битов выносит `keeps / silent-loss / distorts` |

Пробы не судят, только свидетельствуют. Судья не верит, только сравнивает биты.

## Зачем

`JSON.stringify(-0)` в JavaScript даёт `"0"`: знак умирает молча.
`JSON.parse(JSON.stringify(NaN))` даёт `+0`: NaN притворяется числом.
`json.dumps(nan)` в Python пишет `NaN`: вне стандарта JSON.
Субнормали исчезают при flush-to-zero без следа.

Всё это - молчаливые потери значений на границах носителей. zertrth делает их
видимыми: машиночитаемая матрица потерь вместо байковых анекдотов.

## Матрица потерь (первая, roundtrip JSON)

| вектор | класс | python | node | rust | cbor | msgpack |
|---|---|---|---|---|---|---|
| `-0` | -0 | keeps | **silent-loss** | keeps | keeps | keeps |
| `±Infinity` | Inf | keeps | **distorts** | **crashes** | keeps | keeps |
| `NaN` | qNaN/sNaN | keeps | **distorts** | **crashes** | keeps | keeps |
| `5e-324` | subnormal | keeps | keeps | keeps | keeps | keeps |

Улики:
- раст: `"NaN".parse::<f64>()` глушит sNaN в qNaN уже при парсинге; serde_json
  пишет ±Inf/NaN как `null`, обратный парсинг в f64 честно падает (crashes by design)
- cbor: классы живы, но specials сужаются в половинную ширину (`f97c00`, `f97e00`)
- msgpack: байт-в-байт всё - первый полностью честный носитель
- python: roundtrip держит, но пишет нестандартные литералы (см. слой написаний)

Полная матрица: `probes/матрица_потерь.md` (пересборка: `probes/судья_сводка.py`).

## Слой написаний (кто что пишет)

| класс | python | node | rust | cbor | msgpack |
|---|---|---|---|---|---|
| -0 | `-0.0` | `0` | `-0.0` | `fb8000000000000000` | полная ширина |
| +Inf | `Infinity` ⚠ | `null` ⚠ | `null` ⚠ | `f97c00` | полная ширина |
| NaN | `NaN` ⚠ | `null` ⚠ | `null` ⚠ | `f97e00` | полная ширина |

⚠ = вне строгого JSON (RFC 8259 не знает Infinity/NaN/null для чисел).
Пересборка: `probes/слой_написаний.py`.

## Быстрый старт

```
make test
./zertrth judge 8000000000000000 0000000000000000
python3 probes/python_json.py vectors.json
```

- `make test` - selftest плюс решётка-тесты (9 классов, биты, литералы, пейлоады)
- `judge` печатает приговор для пары битов (`-0 -> +0 : silent-loss`)
- каждая проба печатает JSONL-показания по контракту из `probes/ПРОТОКОЛ.md`

## Слой порта (ztwire)

Стенд находит потери; порт их предотвращает. Спец-значения едут инертными строковыми маркерами ("@zt:-0") через ЛЮБОЙ носитель; decode восстанавливает точные биты.

```
python3 tools/ztwire.py encode < data.json > data.zt.json   # specials -> маркеры
# ... любая граница носителей (js, rust, postgres, файлы) ...
python3 tools/ztwire.py decode < data.zt.json > data.json   # биты восстановлены точно
```

Проверено на настоящей js-границе (parse -> stringify -> parse):
биты `-0` (`8000000000000000`) живы, NaN жив, субнормали целы.
`ztwire loss` показывает, что УМЕРЛО БЫ без порта.

## Дорожная карта

- [ ] проба: PostgreSQL (float8/jsonb) - ишью #5 (cbor + msgpack готовы)
- [x] слой написаний: нестандартные литералы (`Infinity`, `NaN`) в JSON - ишью #3
- [ ] матрица потерь как артефакт CI
- [x] слой порта: кодек ztwire - ишью #9
- [ ] нативные обвязки: pip / npm / crate

## Происхождение

Имя и архитектура: **human:nol0gin** («zero truth», ноябрь 2026).
Ядро, стенд и пробы: **agent:nevis** (пока GLM-5.3), декабрь 2026.
Прецедент витрины: [xgrammar#1119](https://github.com/mlc-ai/xgrammar/pull/1119)
(приятие написания `-0` в integer-диапазонах).
