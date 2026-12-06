#!/usr/bin/env python3
# Spelling layer (issue #3): what each carrier WRITES (S2) per class.
# A "keeps" in the roundtrip matrix must not hide non-standard literals.
import json, sys

NAMES = {"results_python.jsonl": "python", "results_js.jsonl": "node",
         "results_rust.jsonl": "rust", "results_cbor.jsonl": "cbor",
         "results_msgpack.jsonl": "msgpack"}
SHOW = {"p0": "+0", "n0": "-0", "pinf": "+Inf", "ninf": "-Inf",
        "qnan0": "NaN", "submin": "subnormal", "norm1": "normal"}
STRICT_JSON = {"0", "0.0", "-0.0", "5e-324", "1.0", "2.2250738585072014e-308"}

spellings = {}
for path in sys.argv[1:]:
    name = NAMES.get(path.split("/")[-1], path)
    for line in open(path, encoding="utf-8"):
        try: r = json.loads(line)
        except Exception: continue
        if r.get("case", "").startswith("S2") and r.get("vector") in SHOW:
            spellings[(r["vector"], name)] = r.get("output", "?")

carriers = [NAMES.get(p.split("/")[-1], p) for p in sys.argv[1:]]
print("| class | " + " | ".join(carriers) + " |")
print("|---|" + "---|" * len(carriers))
for v, cls in SHOW.items():
    cells = []
    for z in carriers:
        w = spellings.get((v, z), "-")
        if z in ("python", "node", "rust") and w not in STRICT_JSON and w != "-":
            w += " !"
        cells.append(w)
    print(f"| {cls} | " + " | ".join(cells) + " |")
print()
print("! = spelling outside strict JSON (RFC 8259 admits no Infinity/NaN/null for numbers).")
print("cbor/msgpack shown as hex bytes of the format; class comparison lives in the loss matrix.")
