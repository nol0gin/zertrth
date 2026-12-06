// ztrth probe: WASM f64 boundary witness (node >= 16, WebAssembly built in).
// Splits the bit lanes: numbers cross as f64 (binary64), bits read via i64.reinterpret.
// The probe is a witness (probes/ПРОТОКОЛ.md); the judge is zt_judge.
'use strict';
const fs = require('fs');
const path = require('path');

const wat = path.join(__dirname, 'wasm_boundary.wasm');
const mod = new WebAssembly.Module(fs.readFileSync(wat));
const w = new WebAssembly.Instance(mod, {}).exports;

const buf = new ArrayBuffer(8);
const f64 = new Float64Array(buf);
const u64 = new BigUint64Array(buf);
const toBits = (x) => { f64[0] = x; return u64[0]; };
const fromBits = (b) => { u64[0] = BigInt(b); return f64[0]; };

const vectors = {
  p0:      0x0000000000000000n,
  n0:      0x8000000000000000n,
  pinf:    0x7ff0000000000000n,
  ninf:    0xfff0000000000000n,
  qnan0:   0x7ff8000000000000n,
  qnan42:  0x7ff8000000000042n,
  snan1:   0x7ff0000000000001n,
  submin:  0x0000000000000001n,
  submax:  0x000fffffffffffffn,
  subneg:  0x8000000000000001n,
  norm1:   0x3ff0000000000000n,
  normmin: 0x0010000000000000n,
};

function verdict(bIn, bOut) {
  if (bIn === bOut) return 'keeps';
  const cls = (b) => {
    const exp = (b >> 52n) & 0x7ffn, mant = b & 0xfffffffffffffn, sign = b >> 63n;
    if (exp === 0x7ffn) {
      if (mant === 0n) return sign ? '-Inf' : '+Inf';
      return (mant >> 51n) & 1n ? 'qNaN' : 'sNaN';
    }
    if (exp === 0n) return mant ? 'sub' : (sign ? '-0' : '+0');
    return 'normal';
  };
  const a = cls(bIn), b = cls(bOut);
  if (new Set([a, b]).size === 1) return a.startsWith('NaN') ? 'quieted' : 'silent-loss';
  if ((a === '+0' && b === '-0') || (a === '-0' && b === '+0')) return 'silent-loss';
  if (a === 'sNaN' && b === 'qNaN') return 'quieted';
  return 'distorts';
}

const fns = ['carry', 'add_zero', 'mul_one', 'neg', 'bits_then_from_bits'];
const out = fs.createWriteStream(path.join(__dirname, 'результаты_wasm.jsonl'));
for (const [name, b] of Object.entries(vectors)) {
  const v = fromBits(b);
  for (const fn of fns) {
    let bOut;
    if (fn === 'bits_then_from_bits') bOut = toBits(fromBits(w.bits(v)));
    else if (fn === 'carry') bOut = toBits(w.carry(v));
    else bOut = toBits(w[fn](v));
    const rec = {
      вектор: name, класс_входа: 'wasm:' + fn,
      вход: b.toString(16).padStart(16, '0'),
      выход: bOut.toString(16).padStart(16, '0'),
      приговор: verdict(b, bOut),
    };
    out.write(JSON.stringify(rec) + '\n');
  }
}
out.end();
console.log('результаты_wasm.jsonl записан:', Object.keys(vectors).length, 'векторов x', fns.length, 'функций');
