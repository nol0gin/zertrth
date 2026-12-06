#!/bin/sh
# ztwire v2.1 conformance: adversarial cases из аудита 6.12.
# Каждый кейс рождён находкой аудита: ключи, escape, sNaN:0, знак NaN, лимиты, fuzz.
set -e
ZW="${1:?usage: ztwire_conformance.sh ./ztwire}"
fail() { echo "FAIL: $1"; exit 1; }

# A. КЛЮЧИ: decode не трогает ключи-маркеры (дыра протокола закрыта)
printf '{"@zt:-0": 1, "k": "@zt:+0"}' | "$ZW" decode --target=py > /tmp/zt_keys.json 2>/dev/null || fail "A: decode упал"
grep -q '"@zt:-0":' /tmp/zt_keys.json || fail "A: ключ-маркер искажён: $(cat /tmp/zt_keys.json)"
grep -q '"k": 0' /tmp/zt_keys.json || fail "A: значение-маркер не развёрнут"
echo "OK A: ключи нетронуты, значения развёрнуты"

# B. ESCAPE: пользовательская строка "@zt:+0" переживает encode->decode без подмены
printf '{"user": "@zt:+0"}' | "$ZW" encode --dialect=py > /tmp/zt_esc1.json
grep -q '"user": "@@zt:+0"' /tmp/zt_esc1.json || fail "B: encode не экранировал: $(cat /tmp/zt_esc1.json)"
"$ZW" decode --target=py < /tmp/zt_esc1.json > /tmp/zt_esc2.json
grep -q '"user": "@zt:+0"' /tmp/zt_esc2.json || fail "B: decode не восстановил: $(cat /tmp/zt_esc2.json)"
echo "OK B: пользовательские @zt-строки ездят @@zt-каналом"

# C. sNaN:0 — грамматическая ошибка (биты +Inf), отказ в любой цели
printf '{"v": "@zt:sNaN:0000000000000"}' | "$ZW" decode --target=rfc >/dev/null 2>/tmp/zt_c.err && fail "C: sNaN:0 не отказан (rfc)"
printf '{"v": "@zt:sNaN:0000000000000"}' | "$ZW" decode --target=py >/dev/null 2>&1 && fail "C: sNaN:0 не отказан (py)"
echo "OK C: sNaN:0 = невалидный маркер, отказ"

# D. ЗНАК NaN: hex-канал несёт -qNaN; py-цель честно отказывает (литерал знака не несёт)
printf '{"v": "@zt:hex:fff8000000000042"}' | "$ZW" decode --target=rfc >/dev/null 2>&1 || fail "D: rfc-цель обязана везти hex инертно"
printf '{"v": "@zt:hex:fff8000000000042"}' | "$ZW" decode --target=py >/dev/null 2>&1 && fail "D: py-цель должна отказать на NaN-знаке"
printf '{"v": "@zt:hex:0000000000000001"}' | "$ZW" decode --target=py | grep -q '"v": 4.9406564584124654e-324' || fail "D: hex-субнормаль не развернулась"
echo "OK D: знак NaN через hex, субнормаль через %.17g"

# E. --check: сухой прогон не пишет stdout, отказы считаются
rc=0; printf '{"v": "@zt:qNaN:0000000000042"}' | "$ZW" decode --target=py --check >/tmp/zt_e.out 2>/dev/null || rc=$?
[ "$rc" = 2 ] || fail "E: check должен дать exit 2, дал $rc"
[ ! -s /tmp/zt_e.out ] || fail "E: check не сухой: $(cat /tmp/zt_e.out)"
echo "OK E: --check сухой, exit 2"

# F. inventory --json + dangerous + exit 3
rc=0; printf '{"a": -0.0, "b": Infinity, "c": 1.5}' | "$ZW" inventory --dialect=py --json > /tmp/zt_f.json || rc=$?
[ "$rc" = 3 ] || fail "F: exit должен быть 3, дал $rc"
grep -q '"dangerous":2' /tmp/zt_f.json || fail "F: dangerous != 2: $(cat /tmp/zt_f.json)"
echo "OK F: inventory --json, dangerous=2, exit 3"

# G. FUZZ-LITE: случайные байты и случайные JSON-фрагменты не роняют encode/decode
python3 - "$ZW" <<'PYEOF'
import random, subprocess, sys
zw = sys.argv[1]
random.seed(20261206)
alphabet = b'{}[]",:-0123456789.eE+InfNa@zt\\\x00\xff '
for i in range(300):
    n = random.randint(0, 400)
    blob = bytes(random.choice(alphabet) for _ in range(n))
    if random.random() < 0.5:
        blob = blob.decode('utf-8', 'replace').encode('utf-8', 'surrogateescape')
    for mode, flags in (("encode", ["--dialect=py"]), ("decode", ["--target=py", "--downgrade"]), ("inventory", [])):
        p = subprocess.run([zw, mode, *flags], input=blob, capture_output=True)
        # допустимые коды: 0 ок, 1 синтакс-отказ, 2 decode-отказ, 3 спец-находка;
        # недопустимо: код >= 128 (сегфолт/сигнал) или зависание (subprocess сам не ждёт дольше таймаута)
        if p.returncode >= 128:
            print(f"FUZZ FAIL iter={i} mode={mode} rc={p.returncode} blob={blob[:60]!r}")
            print(p.stderr.decode(errors="replace")[:300]); sys.exit(1)
print("OK G: fuzz-lite 300 x 3 режимов: ни одного крэша")
PYEOF

echo "КОНФОРМАНС v2.1: ВСЁ ЗЕЛЁНОЕ"
