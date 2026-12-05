#!/usr/bin/env python3
# Зонд zerth: python-json — свидетель поведения Python на тест-векторах.
# Контракт: ../ПРОТОКОЛ.md. Зонд не судит — только свидетельствует.
import json, struct, sys, platform

VEC = sys.argv[1] if len(sys.argv) > 1 else "vectors.json"
data = json.load(open(VEC, encoding="utf-8"))

def bits(x):
    return format(struct.unpack(">Q", struct.pack(">d", float(x)))[0], "016x")

def klass(x):
    b = int(bits(x), 16)
    sign, exp, mant = b >> 63, (b >> 52) & 0x7FF, b & 0xFFFFFFFFFFFFF
    if exp == 0x7FF:
        if mant == 0: return "-Inf" if sign else "+Inf"
        return "qNaN" if (mant >> 51) & 1 else "sNaN"
    if exp == 0: return ("+0" if not sign else "-0") if mant == 0 else "subnormal"
    return "normal"

print(json.dumps({"зонд": "python-json",
                  "конфигурация": f"python {platform.python_version()}, json stdlib, allow_nan=True"},
                 ensure_ascii=False))
for v in data["векторы"]:
    lit, vid = v["литерал"], v["id"]
    # S1 парсинг
    try:
        x = float(lit)
        print(json.dumps({"зонд": "python-json", "вектор": vid, "проба": "S1-парсинг",
                          "вход": lit, "выход": bits(x), "класс_выхода": klass(x),
                          "статус": "ok"}, ensure_ascii=False))
    except Exception as e:
        print(json.dumps({"зонд": "python-json", "вектор": vid, "проба": "S1-парсинг",
                          "вход": lit, "выход": str(e), "статус": "ошибка"}, ensure_ascii=False))
        continue
    # S2 сериализация
    try:
        s = json.dumps(x)
        print(json.dumps({"зонд": "python-json", "вектор": vid, "проба": "S2-json.dumps",
                          "вход": bits(x), "выход": s, "статус": "ok"}, ensure_ascii=False))
        # S3 roundtrip
        try:
            y = json.loads(s)
            print(json.dumps({"зонд": "python-json", "вектор": vid, "проба": "S3-roundtrip",
                              "вход": bits(x), "выход": bits(y), "статус": "ok",
                              "бит_совпал": bits(x) == bits(y)}, ensure_ascii=False))
        except Exception as e:
            print(json.dumps({"зонд": "python-json", "вектор": vid, "проба": "S3-roundtrip",
                              "вход": s, "выход": str(e), "статус": "ошибка"}, ensure_ascii=False))
    except Exception as e:
        print(json.dumps({"зонд": "python-json", "вектор": vid, "проба": "S2-json.dumps",
                          "вход": bits(x), "выход": str(e), "статус": "ошибка"}, ensure_ascii=False))
    # S4 сравнение (только нули)
    if v["класс"] in ("+0", "-0"):
        print(json.dumps({"зонд": "python-json", "вектор": vid, "проба": "S4-сравнение",
                          "вход": lit, "выход": str(x == 0), "signbit": str(struct.pack(">d", x)[0] >> 7 == 1),
                          "статус": "ok"}, ensure_ascii=False))
