| вектор | класс | результаты_python.jsonl | результаты_js.jsonl | результаты_rust.jsonl | результаты_cbor.jsonl | результаты_msgpack.jsonl | результаты_postgres.txt |
|---|---|---|---|---|---|---|---|
| p0 | +0 | keeps | keeps | keeps | keeps | keeps | keeps |
| n0 | -0 | keeps | silent-loss | keeps | keeps | keeps | json keeps / jsonb silent-loss |
| pinf | +Inf | keeps | distorts | crashes | keeps | keeps | distorts (→ string "Infinity") |
| ninf | -Inf | keeps | distorts | crashes | keeps | keeps | distorts (→ string "-Infinity") |
| qnan0 | qNaN | keeps | distorts | crashes | keeps | keeps | distorts (→ string "NaN") |
| qnan42 | qNaN | keeps (S1: quieted) | distorts (S1: quieted) | crashes (S1: quieted) | keeps | keeps | distorts (no payload lane) |
| snan1 | qNaN | keeps (S1: quieted) | distorts (S1: quieted) | crashes (S1: quieted) | keeps | keeps | distorts (no s/q lane) |
| submin | subnormal | keeps | keeps | keeps | keeps | keeps | keeps (bit-exact via numeric) |
| submax | subnormal | keeps | keeps | keeps | keeps | keeps | keeps (bit-exact via numeric) |
| subneg | subnormal | keeps | keeps | keeps | keeps | keeps | keeps (bit-exact via numeric) |
| norm1 | normal | keeps | keeps | keeps | keeps | keeps | keeps (1e400 stays exact decimal) |
| normmin | normal | keeps | keeps | keeps | keeps | keeps | keeps |

PostgreSQL 18.7 — единственный носитель с двумя внутренними дорожками: текстовый `json`
хранит написание как есть (знак `-0` жив), `jsonb` переводит число в `numeric` (знак `-0`
умирает, но субнормали и `-4.94e-324` возвращаются бит-в-бит, а `1e400` не переполняется —
точный decimal). Inf/NaN в json-выходе подменяются строками `"Infinity"`/`"NaN"`
(класс-подмена; симметричный каст строки в float8 восстанавливает биты). Вход не-RFC
литерала `NaN` честно отвергается: `Token "NaN" is invalid`. NaN-пейлоад непредставим
литералом: единственный вход `'NaN'` даёт системный 7ff8000000000000. В float8-сравнении
PG отвечает `NaN = NaN → true` (политика PG, не IEEE). Проба: probes/postgres_specials.sql,
запуск без драйверов и pip (биты читает encode(float8send(v),'hex')).
