#!/usr/bin/env python3
# ztwire — ПЕРЕНОСЯЩИЙ КОДЕК zertrth (слой 2: порт между носителями).
# Спец-значения кодируются маркерами-строками, которые любой JSON-носитель
# переносит без потерь; на приёме биты восстанавливаются точно.
#
# CLI:
#   ztwire encode < in.json  > out.zt.json   — specials -> маркеры "@zt:..."
#   ztwire decode < in.zt.json > out.json    — маркеры -> значения носителя
#   ztwire loss < in.json                     — приговоры судьи по потоку (jsonl)
# Формат маркеров: "@zt:+0" | "@zt:-0" | "@zt:+Inf" | "@zt:-Inf" |
#   "@zt:qNaN:<payload-hex>" | "@zt:sNaN:<payload-hex>" | "@zt:bottom" |
#   "@zt:hex:<16-hex>" (битовая точность для всего, чего попросит душа)
import json, struct, sys

ПРЕФИКС = "@zt:"

def bits(x: float) -> str:
    return format(struct.unpack(">Q", struct.pack(">d", float(x)))[0], "016x")

def klass(b: int):
    sign, exp, mant = b >> 63, (b >> 52) & 0x7FF, b & 0xFFFFFFFFFFFFF
    if exp == 0x7FF:
        if mant == 0: return ("-Inf" if sign else "+Inf"), 0
        return (("qNaN" if (mant >> 51) & 1 else "sNaN"), mant & 0x7FFFFFFFFFFFF)
    if exp == 0 and mant == 0: return (("-0" if sign else "+0"), 0)
    if exp == 0: return ("subnormal", 0)
    return ("normal", 0)

def encode_value(x):
    b = int(bits(x), 16)
    k, payload = klass(b)
    if k == "+0": return ПРЕФИКС + "+0"
    if k == "-0": return ПРЕФИКС + "-0"
    if k == "+Inf": return ПРЕФИКС + "+Inf"
    if k == "-Inf": return ПРЕФИКС + "-Inf"
    if k == "qNaN": return f"{ПРЕФИКС}qNaN:{payload:013x}"
    if k == "sNaN": return f"{ПРЕФИКС}sNaN:{payload:013x}"
    if k == "subnormal": return f"{ПРЕФИКС}hex:{b:016x}"
    return x  # обычные числа идут как числа

def decode_marker(s: str):
    тело = s[len(ПРЕФИКС):]
    if тело == "+0": return struct.unpack(">d", struct.pack(">Q", 0))[0]
    if тело == "-0": return struct.unpack(">d", struct.pack(">Q", 0x8000000000000000))[0]
    if тело == "+Inf": return struct.unpack(">d", struct.pack(">Q", 0x7FF0000000000000))[0]
    if тело == "-Inf": return struct.unpack(">d", struct.pack(">Q", 0xFFF0000000000000))[0]
    if тело.startswith("qNaN:"):
        p = int(тело[5:], 16)
        return struct.unpack(">d", struct.pack(">Q", 0x7FF8000000000000 | p))[0]
    if тело.startswith("sNaN:"):
        p = int(тело[6:], 16)
        return struct.unpack(">d", struct.pack(">Q", 0x7FF0000000000000 | p))[0]
    if тело.startswith("hex:"):
        return struct.unpack(">d", struct.pack(">Q", int(тело[4:], 16)))[0]
    raise ValueError(f"неизвестный маркер: {s}")

def обход(v, fn):
    if isinstance(v, (float, str)):
        return fn(v)
    if isinstance(v, dict):
        return {k: обход(x, fn) for k, x in v.items()}
    if isinstance(v, list):
        return [обход(x, fn) for x in v]
    return v

def encode_stream(поток, выход):
    for line in поток:
        line = line.strip()
        if not line: continue
        v = json.loads(line)
        json.dump(обход(v, encode_value), выход, ensure_ascii=False)
        выход.write("\n")

def decode_stream(поток, выход):
    for line in поток:
        line = line.strip()
        if not line: continue
        v = json.loads(line)
        def f(x):
            if isinstance(x, str) and x.startswith(ПРЕФИКС):
                return decode_marker(x)
            return x
        json.dump(обход(v, f), выход, ensure_ascii=False)
        выход.write("\n")

def приговоры(поток, выход):
    """Прогон значений через судью-модель js-границы: значение -> json-строка ->
    обратно: показывает, ЧТО БЫ умерло без ztwire. (Утилита честности.)"""
    for line in поток:
        line = line.strip()
        if not line: continue
        v = json.loads(line)
        def f(x):
            if not isinstance(x, float): return x
            b_in = bits(x)
            s = json.dumps(x)                # сериализация НАШЕГО носителя
            try:
                y = json.loads(s)             # и обратно (граница roundtrip)
                b_out = bits(y)
            except Exception:
                return {"значение": s, "приговор": "crashes"}
            k_in, _ = klass(int(b_in, 16)); k_out, _ = klass(int(b_out, 16))
            if b_in == b_out: verdict = "keeps"
            elif {k_in, k_out} <= {"+0", "-0"}: verdict = "silent-loss"
            elif k_in != k_out: verdict = "distorts"
            else: verdict = "silent-loss" if "NaN" in k_in else "distorts"
            return {"вход": b_in, "выход": b_out, "класс": k_in, "приговор": verdict}
        json.dump(обход(v, f), выход, ensure_ascii=False)
        выход.write("\n")

if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "encode"
    поток = sys.stdin
    выход = sys.stdout
    {"encode": encode_stream, "decode": decode_stream, "loss": приговоры}[cmd](поток, выход)
