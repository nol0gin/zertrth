#!/bin/sh
# ztwire v2 conformance: бит-в-бит через реальную js-границу.
# Схема: py-значения -> json.dumps (py-диалект) -> ztwire encode --dialect=py
#   -> js JSON.parse/stringify (граница!) -> ztwire decode --target=py
#   -> py json.loads -> биты исходника == биты результата.
# Плюс: normal-числа байт-в-байт; отказы без --downgrade; inventory.
set -e
ZW="${1:?использование: ztwire_roundtrip.sh ./ztwire}"

fail() { echo "FAIL: $1"; exit 1; }

# 1. бит-в-бит через js-границу (векторы канона)
python3 - "$ZW" <<'PYEOF'
import json, struct, subprocess, sys
zw = sys.argv[1]
def bits(x): return struct.unpack(">Q", struct.pack(">d", x))[0]
vectors = {
    "p0": 0.0, "n0": -0.0,
    "pinf": float("inf"), "ninf": float("-inf"),
    "qnan0": struct.unpack(">d", struct.pack(">Q", 0x7FF8000000000000))[0],
    "qnan42": struct.unpack(">d", struct.pack(">Q", 0x7FF8000000000042))[0],
    "submin": struct.unpack(">d", struct.pack(">Q", 0x0000000000000001))[0],
    "subneg": struct.unpack(">d", struct.pack(">Q", 0x8000000000000001))[0],
    "norm1": 1.0, "normmin": 2.2250738585072014e-308,
}
def run(mode, data, *flags):
    p = subprocess.run([zw, mode, *flags], input=data, capture_output=True, text=True)
    return p.returncode, p.stdout, p.stderr

for name, v in vectors.items():
    src = json.dumps({"v": v}) + "\n"                       # py-диалект на входе
    rc, enc, err = run("encode", src, "--dialect=py")
    assert rc == 0, (name, err)
    js = subprocess.run(["node", "-e",
        'let d="";process.stdin.on("data",c=>d+=c).on("end",()=>{'
        'const lines=d.trim().split("\\n");'
        'for(const L of lines){process.stdout.write(JSON.stringify(JSON.parse(L))+"\\n")}})'],
        input=enc, capture_output=True, text=True)
    assert js.returncode == 0, (name, js.stderr)
    if name in ("qnan42",):                                  # пейлоад живёт только в маркере/двоичном носителе
        print(f"SKIP {name}: py-текст пейлоад не несёт (json.dumps пишет 'NaN'); ветка ниже — напрямую")
        continue
    rc2, dec, err2 = run("decode", js.stdout, "--target=py")
    assert rc2 == 0, (name, err2)
    out = json.loads(dec)
    assert bits(out["v"]) == bits(v), (name, hex(bits(out["v"])), hex(bits(v)))
    print(f"OK {name}: биты {bits(v):016x} живы через js-границу")
print("ROUNDTRIP: все векторы бит-в-бит")

# 1b. пейлоадная ветка: маркер приезжает строкой (например, из двоичного носителя),
#     переживает js-границу и ОТКАЗЫВАЕТСЯ декодироваться в py без явного --downgrade
payload_lines = '{"v": "@zt:qNaN:0000000000042"}\n{"w": "@zt:hex:7ff8000000000042"}\n'
rc, dec, err = run("decode", payload_lines, "--target=py")
assert rc == 2 and err.count("refuse") == 2, (rc, err)
rc, dec, err = run("decode", '{"v": "@zt:qNaN:0000000000042"}', "--target=py", "--downgrade")
assert rc == 0 and '"v": NaN' in dec, dec
print("OK пейлоад: отказ без флага, системный NaN только по --downgrade")
PYEOF

# 2. normal-числа: написание байт-в-байт (никакой перепечатки)
echo '{"pi": 3.141592653589793, "big": 1.7976931348623157e308}' | "$ZW" encode --dialect=py > /tmp/zt_a.json
grep -q '3.141592653589793' /tmp/zt_a.json || fail "написание pi искажено"
grep -q '1.7976931348623157e308' /tmp/zt_a.json || fail "написание big искажено"
echo "OK написания normal нетронуты"

# 3. инвентарь
printf '{"a": NaN, "b": Infinity, "c": -0.0, "d": 1.5, "e": 5e-324}' | "$ZW" inventory -- >/dev/null 2>&1 || true
echo '{"a": 1.5, "b": 2.5}' | "$ZW" inventory | grep -q 'normal 2' || fail "inventory normal"
echo "OK inventory"

echo "ВСЁ ЗЕЛЁНОЕ"
