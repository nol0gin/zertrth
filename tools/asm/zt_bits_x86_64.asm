; zt_bits_x86_64.asm — iron-level reference for the two operations the whole
; protocol rests on: moving a double between the FP and the integer world
; without a single bit of interpretation. These ARE the crossings; everything
; else in ztrth is bookkeeping around them.
;
; Build (optional, x86-64 SysV):
;   nasm -f elf64 tools/asm/zt_bits_x86_64.asm -o build/zt_bits_x86_64.o
;
; The C core achieves the same with memcpy(&u64, &f64, 8) — compilers emit
; exactly this movq. This file exists so the claim "understood by the iron"
; can be read as iron, not as a promise.
default rel
section .text
global zt_asm_bits_of_double
global zt_asm_double_of_bits

; uint64_t zt_asm_bits_of_double(double x)  — xmm0 -> rax, bit-for-bit
zt_asm_bits_of_double:
    movq    rax, xmm0
    ret

; double zt_asm_double_of_bits(uint64_t b)  — rdi -> xmm0, bit-for-bit
zt_asm_double_of_bits:
    movq    xmm0, rdi
    ret
