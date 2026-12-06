#!/usr/bin/env python3
# Тест порта ztwire: encode -> произвольная строка-канал -> decode = биты бит-в-бит.
import json, struct, subprocess, sys, math

def bits(x): return format(struct.unpack(">Q", struct.pack(">d", float(x)))[0], "016x")

ЗНАЧЕНИЯ = [0.0, -0.0, 1.5, float("inf"), float("-inf"), float("nan"), 5e-324,
            2.2250738585072011e-308, -7.25]
провалы = 0
payload = json.dumps({"поле": ЗНАЧЕНИЯ, "гнездо": {"х": [float("nan"), -0.0]}})
enc = subprocess.run([sys.executable, "tools/ztwire.py", "encode"], input=payload + "\n",
                     capture_output=True, text=True).stdout.strip()
# канал: строка проходит через «чужой носитель» нетронутой (строки все переносят)
dec = subprocess.run([sys.executable, "tools/ztwire.py", "decode"], input=enc + "\n",
                     capture_output=True, text=True).stdout.strip()
получили = json.loads(dec)["поле"]
for a, b in zip(ЗНАЧЕНИЯ, получили):
    if bits(a) != bits(b):
        print(f"FAIL: {a} -> {b}: {bits(a)} != {bits(b)}"); провалы += 1
гнездо = json.loads(dec)["гнездо"]["х"]
if bits(гнездо[0]) != bits(float("nan")) or bits(гнездо[1]) != bits(-0.0):
    print("FAIL: гнездо"); провалы += 1
print("ztwire-тест: OK (бит-в-бит через канал)" if not провалы else f"ztwire-тест: {провалы} ПРОВАЛОВ")
sys.exit(1 if провалы else 0)
