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
s1_тихость = collections.defaultdict(dict)  # вектор → {зонд: пометка}
ЖЕЛАЕМЫЙ = {"qnan42": "qNaN+payload", "snan1": "sNaN"}  # векторы, где литерал богаче канона
for путь in sys.argv[1:]:
    зонд = путь
    for line in open(путь, encoding="utf-8"):
        try: r = json.loads(line)
        except Exception: continue
        if r.get("проба") == "S1-парсинг":
            классы[r["вектор"]] = r.get("класс_выхода", "?")
            v = r["вектор"]
            if v in ЖЕЛАЕМЫЙ and r.get("класс_выхода") == "qNaN":
                # литерал sNaN/с-пейлоадом притих в канонический qNaN уже при парсинге
                s1_тихость[v][зонд] = "S1: quieted"
        if r.get("проба") == "S3-roundtrip":
            if r.get("статус") == "ok":
                матрица[r["вектор"]][зонд] = judge(r["вход"], r["выход"])
            else:
                матрица[r["вектор"]][зонд] = "crashes"  # носитель отказал честно (ошибка)

print("| вектор | класс | " + " | ".join(sys.argv[1:]) + " |")
print("|---|---|" + "---|" * (len(sys.argv) - 1))
for v, столбцы in матрица.items():
    клетки = []
    for z in sys.argv[1:]:
        приговор = столбцы.get(z, "—")
        if v in s1_тихость and z in s1_тихость[v]:
            приговор += " (" + s1_тихость[v][z] + ")"
        клетки.append(приговор)
    print(f"| {v} | {классы.get(v,'?')} | " + " | ".join(клетки) + " |")
