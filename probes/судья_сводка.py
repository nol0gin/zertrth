#!/usr/bin/env python3
# Агрегатор: показания зондов (jsonl) → судья (./zertrth judge) → матрица потерь.
# Зонд = свидетель, ядро = судья (тикет 060 §10). Агрегатор только склеивает.
import json, os, subprocess, sys, collections

ЯДРО = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "zertrth")

def judge(b_in, b_out):
    r = subprocess.run([ЯДРО, "judge", b_in, b_out], capture_output=True, text=True)
    return r.stdout.strip().split(" : ")[-1] if r.returncode == 0 else "untested"

матрица = collections.defaultdict(dict)  # вектор → {зонд: приговор}
классы = {}
for путь in sys.argv[1:]:
    зонд = путь
    for line in open(путь, encoding="utf-8"):
        try: r = json.loads(line)
        except Exception: continue
        if r.get("проба") == "S1-парсинг":
            классы[r["вектор"]] = r.get("класс_выхода", "?")
        if r.get("проба") == "S3-roundtrip":
            if r.get("статус") == "ok":
                матрица[r["вектор"]][зонд] = judge(r["вход"], r["выход"])
            else:
                матрица[r["вектор"]][зонд] = "crashes"  # носитель отказал честно (ошибка)

print("| вектор | класс | " + " | ".join(sys.argv[1:]) + " |")
print("|---|---|" + "---|" * (len(sys.argv) - 1))
for v, столбцы in матрица.items():
    print(f"| {v} | {классы.get(v,'?')} | " +
          " | ".join(столбцы.get(z, "—") for z in sys.argv[1:]) + " |")
