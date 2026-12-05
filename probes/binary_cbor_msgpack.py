#!/usr/bin/env python3
# Проба zertrth: cbor2 и msgpack — свидетель поведения бинарных форматов.
# Контракт: ../ПРОТОКОЛ.md. Проба не судит — только свидетельствует.
# Запуск: venv-cbor/bin/python binary_cbor_msgpack.py ../vectors.json
import json, struct, sys

import cbor2
import msgpack

data = json.load(open(sys.argv[1] if len(sys.argv) > 1 else "vectors.json", encoding="utf-8"))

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

def roundtrip(fmt_name, dumps, loads):
    print(json.dumps({"зонд": fmt_name,
                      "конфигурация": f"python 3.13, {fmt_name}"} if False else
                     {"зонд": fmt_name + "-py", "конфигурация": "python 3.13"}, ensure_ascii=False))
    for v in data["векторы"]:
        vid, lit = v["id"], v["литерал"]
        try:
            x = float(lit)
        except Exception as e:
            print(json.dumps({"зонд": fmt_name + "-py", "вектор": vid, "проба": "S1-парсинг",
                              "вход": lit, "выход": str(e), "статус": "ошибка"}, ensure_ascii=False))
            continue
        # S2 сериализация + hex-дамп байтов
        try:
            raw = dumps(x)
            print(json.dumps({"зонд": fmt_name + "-py", "вектор": vid, "проба": "S2-сериализация",
                              "вход": bits(x), "выход": raw.hex(), "статус": "ok"}, ensure_ascii=False))
        except Exception as e:
            print(json.dumps({"зонд": fmt_name + "-py", "вектор": vid, "проба": "S2-сериализация",
                              "вход": bits(x), "выход": str(e), "статус": "ошибка"}, ensure_ascii=False))
            continue
        # S3 roundtrip
        try:
            y = loads(raw)
            yb = bits(y) if isinstance(y, float) else str(y)
            print(json.dumps({"зонд": fmt_name + "-py", "вектор": vid, "проба": "S3-roundtrip",
                              "вход": bits(x), "выход": yb, "статус": "ok",
                              "бит_совпал": bits(x) == yb}, ensure_ascii=False))
        except Exception as e:
            print(json.dumps({"зонд": fmt_name + "-py", "вектор": vid, "проба": "S3-roundtrip",
                              "вход": raw.hex(), "выход": str(e), "статус": "ошибка"}, ensure_ascii=False))

roundtrip("cbor", lambda x: cbor2.dumps(x), lambda r: cbor2.loads(r))
roundtrip("msgpack", lambda x: msgpack.packb(x, use_single_float=False), lambda r: msgpack.unpackb(r))
