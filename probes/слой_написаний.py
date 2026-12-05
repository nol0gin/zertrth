#!/usr/bin/env python3
# Слой написаний (issue #3): что каждый носитель ПИШЕТ (S2) для каждого класса.
# «keeps» в матрице roundtrip не должен прятать нестандартные литералы.
import json, sys

ИМЕНА = {"результаты_python.jsonl": "python", "результаты_js.jsonl": "node",
         "результаты_rust.jsonl": "rust", "результаты_cbor.jsonl": "cbor",
         "результаты_msgpack.jsonl": "msgpack"}
ПОКАЗ = {"p0": "+0", "n0": "-0", "pinf": "+Inf", "ninf": "-Inf",
         "qnan0": "NaN", "submin": "subnormal", "norm1": "normal"}
СТАНДАРТ_JSON = {"0", "0.0", "-0.0", "5e-324", "1.0", "2.2250738585072014e-308"}

написания = {}
for путь in sys.argv[1:]:
    имя = ИМЕНА.get(путь.split("/")[-1], путь)
    for line in open(путь, encoding="utf-8"):
        try: r = json.loads(line)
        except Exception: continue
        if r.get("проба", "").startswith("S2") and r.get("вектор") in ПОКАЗ:
            написания[(r["вектор"], имя)] = r.get("выход", "?")

носители = [ИМЕНА.get(p.split("/")[-1], p) for p in sys.argv[1:]]
print("| класс | " + " | ".join(носители) + " |")
print("|---|" + "---|" * len(носители))
for v, имя_класса in ПОКАЗ.items():
    клетки = []
    for z in носители:
        w = написания.get((v, z), "—")
        клетка = f"`{w}`" if len(w) <= 24 else f"`{w[:12]}..` (hex)"
        if z in ("python", "node", "rust") and w not in СТАНДАРТ_JSON and w != "—":
            клетка += " ⚠"
        клетки.append(клетка)
    print(f"| {имя_класса} | " + " | ".join(клетки) + " |")
print()
print("⚠ = написание вне строгого JSON (RFC 8259 не допускает Infinity/NaN/null для чисел).")
print("cbor/msgpack показаны hex-байтами формата; сравнение классов - в матрице потерь.")
