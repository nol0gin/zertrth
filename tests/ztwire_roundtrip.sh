#!/bin/sh
# ztwire conformance: bit-exact through a REAL js boundary. No Python.
# Chain: py-dialect JSON text -> ztwire encode --dialect=py -> node
# JSON.parse/stringify (the boundary!) -> ztwire decode --target=py ->
# bits checked by the C helper (tests/bits_of) against the expected hex.
set -e
ZW="${1:?usage: ztwire_roundtrip.sh ./ztwire}"
DIR="$(dirname "$ZW")"
BO="$DIR/tests/bits_of"

fail() { echo "FAIL: $1"; exit 1; }
[ -x "$BO" ] || fail "bits_of helper missing: $BO"

run_case() {
    id="$1"; lit="$2"; want="$3"
    printf '{"v": %s}\n' "$lit" > /tmp/zt_in.json
    "$ZW" encode --dialect=py < /tmp/zt_in.json > /tmp/zt_enc.json
    node -e '
        let d="";process.stdin.on("data",c=>d+=c).on("end",()=>{
            for(const L of d.trim().split("\n"))
                process.stdout.write(JSON.stringify(JSON.parse(L))+"\n")})' \
        < /tmp/zt_enc.json > /tmp/zt_js.json
    "$ZW" decode --target=py < /tmp/zt_js.json > /tmp/zt_dec.json
    val=$(grep -o '"v":[ ]*[^,}]*' /tmp/zt_dec.json | head -1 | sed 's/"v":[ ]*//')
    [ -n "$val" ] || fail "$id: no value decoded: $(cat /tmp/zt_dec.json)"
    got=$("$BO" "$val")
    [ "$got" = "$want" ] || fail "$id: bits $got != $want (decoded: $val)"
    echo "OK $id: bits $want alive through the js boundary"
}

run_case p0      "0.0"                     "0000000000000000"
run_case n0      "-0.0"                    "8000000000000000"
run_case pinf    "Infinity"                "7ff0000000000000"
run_case ninf    "-Infinity"               "fff0000000000000"
run_case qnan0   "NaN"                     "7ff8000000000000"
run_case submin  "5e-324"                  "0000000000000001"
run_case subneg  "-5e-324"                 "8000000000000001"
run_case norm1   "1.0"                     "3ff0000000000000"
run_case normmin "2.2250738585072014e-308" "0010000000000000"

# payloaded qNaN: py text cannot carry a payload (json.dumps writes 'NaN');
# the marker lane is exercised directly in ztwire_conformance.sh (case D)
echo "ROUNDTRIP: all vectors bit-exact"

# normal numbers: spellings byte-identical (no reprinting)
printf '{"pi": 3.141592653589793, "big": 1.7976931348623157e308}' | "$ZW" encode --dialect=py > /tmp/zt_a.json
grep -q '3.141592653589793' /tmp/zt_a.json || fail "pi spelling distorted"
grep -q '1.7976931348623157e308' /tmp/zt_a.json || fail "big spelling distorted"
echo "OK spellings untouched"

echo "ALL GREEN"
