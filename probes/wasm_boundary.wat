;; ztrth probe: WASM f64 boundary — reference carrier for specials.
;; Questions the probe answers:
;;   1. carry: does a value cross the JS<->WASM boundary bit-for-bit?
;;   2. reinterpret: f64 <-> i64 bit lanes, both ways
;;   3. arithmetic (add 0.0, mul 1.0, neg): do NaN payloads survive ops? does -0 survive neg?
;; Compile: wat2wasm probes/wasm_boundary.wat -o probes/wasm_boundary.wasm
;; Run:     node probes/wasm_boundary.js
(module
  (func (export "carry") (param f64) (result f64)
    local.get 0)
  (func (export "bits") (param f64) (result i64)
    local.get 0
    i64.reinterpret_f64)
  (func (export "from_bits") (param i64) (result f64)
    local.get 0
    f64.reinterpret_i64)
  (func (export "add_zero") (param f64) (result f64)
    local.get 0
    f64.const 0
    f64.add)
  (func (export "mul_one") (param f64) (result f64)
    local.get 0
    f64.const 1
    f64.mul)
  (func (export "neg") (param f64) (result f64)
    local.get 0
    f64.neg))
