// Probe: js-json — a witness of JavaScript (node) behavior on the test vectors.
// Contract: ../PROTOCOL.md. A witness never judges.
'use strict';
const fs = require('fs');
const vec = JSON.parse(fs.readFileSync(process.argv[2] || 'vectors.json', 'utf8'));
const buf = new ArrayBuffer(8), u64 = new BigUint64Array(buf), f64 = new Float64Array(buf);
const bits = (x) => { f64[0] = x; return u64[0].toString(16).padStart(16, '0'); };
const fromBits = (h) => { u64[0] = BigInt('0x' + h); return f64[0]; };
function klass(h) {
  const b = BigInt('0x' + h);
  const sign = Number(b >> 63n), exp = Number((b >> 52n) & 0x7FFn), mant = b & 0xFFFFFFFFFFFFFn;
  if (exp === 0x7FF) {
    if (mant === 0n) return sign ? '-Inf' : '+Inf';
    return (mant >> 51n) & 1n ? 'qNaN' : 'sNaN';
  }
  if (exp === 0) return mant === 0n ? (sign ? '-0' : '+0') : 'subnormal';
  return 'normal';
}
const out = (o) => console.log(JSON.stringify(o));
out({ 'probe': 'js-json', 'env': `node ${process.version}, JSON stdlib` });
for (const v of vec['vectors']) {
  const lit = v['literal'], vid = v['id'];
  // S1 parse
  let x;
  try {
    x = parseFloat(lit);
    out({ 'probe': 'js-json', 'vector': vid, 'case': 'S1-parse', 'input': lit,
          'output': bits(x), 'class_out': klass(bits(x)), 'status': 'ok' });
  } catch (e) { out({ 'probe': 'js-json', 'vector': vid, 'case': 'S1-parse', 'input': lit, 'output': String(e), 'status': 'error' }); continue; }
  // S2 serialize
  let s;
  try {
    s = JSON.stringify(x);
    out({ 'probe': 'js-json', 'vector': vid, 'case': 'S2-JSON.stringify', 'input': bits(x), 'output': s, 'status': 'ok' });
  } catch (e) { out({ 'probe': 'js-json', 'vector': vid, 'case': 'S2-JSON.stringify', 'input': bits(x), 'output': String(e), 'status': 'error' }); continue; }
  // S3 roundtrip
  try {
    const y = JSON.parse(s);
    out({ 'probe': 'js-json', 'vector': vid, 'case': 'S3-roundtrip', 'input': bits(x),
          'output': bits(y), 'status': 'ok', 'bits_equal': bits(x) === bits(y) });
  } catch (e) { out({ 'probe': 'js-json', 'vector': vid, 'case': 'S3-roundtrip', 'input': s, 'output': String(e), 'status': 'error' }); }
  // S4 compare (zeros)
  if (v['class'] === '+0' || v['class'] === '-0') {
    out({ 'probe': 'js-json', 'vector': vid, 'case': 'S4-compare', 'input': lit,
          'output': String(x === 0), 'signbit': String(Object.is(x, -0)), 'status': 'ok' });
  }
}
