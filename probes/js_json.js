// Зонд zertrth: js-json — свидетель поведения JavaScript (node) на тест-векторах.
// Контракт: ../ПРОТОКОЛ.md. Зонд не судит — только свидетельствует.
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
out({ 'зонд': 'js-json', 'конфигурация': `node ${process.version}, JSON stdlib` });
for (const v of vec['векторы']) {
  const lit = v['литерал'], vid = v['id'];
  // S1 парсинг
  let x;
  try {
    x = parseFloat(lit);
    out({ 'зонд': 'js-json', 'вектор': vid, 'проба': 'S1-парсинг', 'вход': lit,
          'выход': bits(x), 'класс_выхода': klass(bits(x)), 'статус': 'ok' });
  } catch (e) { out({ 'зонд': 'js-json', 'вектор': vid, 'проба': 'S1-парсинг', 'вход': lit, 'выход': String(e), 'статус': 'ошибка' }); continue; }
  // S2 сериализация
  let s;
  try {
    s = JSON.stringify(x);
    out({ 'зонд': 'js-json', 'вектор': vid, 'проба': 'S2-JSON.stringify', 'вход': bits(x), 'выход': s, 'статус': 'ok' });
  } catch (e) { out({ 'зонд': 'js-json', 'вектор': vid, 'проба': 'S2-JSON.stringify', 'вход': bits(x), 'выход': String(e), 'статус': 'ошибка' }); continue; }
  // S3 roundtrip
  try {
    const y = JSON.parse(s);
    out({ 'зонд': 'js-json', 'вектор': vid, 'проба': 'S3-roundtrip', 'вход': bits(x),
          'выход': bits(y), 'статус': 'ok', 'бит_совпал': bits(x) === bits(y) });
  } catch (e) { out({ 'зонд': 'js-json', 'вектор': vid, 'проба': 'S3-roundtrip', 'вход': s, 'выход': String(e), 'статус': 'ошибка' }); }
  // S4 сравнение (нули)
  if (v['класс'] === '+0' || v['класс'] === '-0') {
    out({ 'зонд': 'js-json', 'вектор': vid, 'проба': 'S4-сравнение', 'вход': lit,
          'выход': String(x === 0), 'signbit': String(Object.is(x, -0)), 'статус': 'ok' });
  }
}
