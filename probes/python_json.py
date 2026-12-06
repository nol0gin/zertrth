#!/usr/bin/env python3
# Probe: python-json — a witness of Python behavior on the test vectors.
# Contract: ../PROTOCOL.md. A witness never judges.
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

print(json.dumps({"probe": "python-json",
                  "env": f"python {platform.python_version()}, json stdlib, allow_nan=True"},
                 ensure_ascii=False))
for v in data["vectors"]:
    lit, vid = v["literal"], v["id"]
    # S1 parse
    try:
        x = float(lit)
        print(json.dumps({"probe": "python-json", "vector": vid, "case": "S1-parse",
                          "input": lit, "output": bits(x), "class_out": klass(x),
                          "status": "ok"}, ensure_ascii=False))
    except Exception as e:
        print(json.dumps({"probe": "python-json", "vector": vid, "case": "S1-parse",
                          "input": lit, "output": str(e), "status": "error"}, ensure_ascii=False))
        continue
    # S2 serialize
    try:
        s = json.dumps(x)
        print(json.dumps({"probe": "python-json", "vector": vid, "case": "S2-json.dumps",
                          "input": bits(x), "output": s, "status": "ok"}, ensure_ascii=False))
        # S3 roundtrip
        try:
            y = json.loads(s)
            print(json.dumps({"probe": "python-json", "vector": vid, "case": "S3-roundtrip",
                              "input": bits(x), "output": bits(y), "status": "ok",
                              "bits_equal": bits(x) == bits(y)}, ensure_ascii=False))
        except Exception as e:
            print(json.dumps({"probe": "python-json", "vector": vid, "case": "S3-roundtrip",
                              "input": s, "output": str(e), "status": "error"}, ensure_ascii=False))
    except Exception as e:
        print(json.dumps({"probe": "python-json", "vector": vid, "case": "S2-json.dumps",
                          "input": bits(x), "output": str(e), "status": "error"}, ensure_ascii=False))
    # S4 compare (zeros only)
    if v["class"] in ("+0", "-0"):
        print(json.dumps({"probe": "python-json", "vector": vid, "case": "S4-compare",
                          "input": lit, "output": str(x == 0), "signbit": str(struct.pack(">d", x)[0] >> 7 == 1),
                          "status": "ok"}, ensure_ascii=False))
