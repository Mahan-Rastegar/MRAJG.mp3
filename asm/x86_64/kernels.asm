; MRAJG.mp3 -- x86-64 (System V AMD64 ABI) twins of the C reference kernels.
; See core/include/mrajg/kernels.h for the contract of each function.
; Assemble: nasm -f elf64 kernels.asm
; Only caller-saved registers are used; no stack, no memory except *rem.

default rel
bits 64

section .text

global mrajg_asm_clamp_i32
global mrajg_asm_divmod10_u32
global mrajg_asm_scale_u32
global mrajg_asm_battery_pct

; int32_t mrajg_asm_clamp_i32(int32_t x /*edi*/, int32_t lo /*esi*/, int32_t hi /*edx*/)
; result = min(max(x, lo), hi)
mrajg_asm_clamp_i32:
    mov     eax, edi
    cmp     eax, esi
    cmovl   eax, esi            ; x < lo  -> lo
    cmp     eax, edx
    cmovg   eax, edx            ; x > hi  -> hi
    ret

; uint32_t mrajg_asm_divmod10_u32(uint32_t n /*edi*/, uint32_t *rem /*rsi*/)
; q = (n * 0xCCCCCCCD) >> 35   (exact for every 32-bit n; proved in lean/MRAJG/Kernels.lean)
mrajg_asm_divmod10_u32:
    mov     eax, edi            ; rax = n (zero-extended)
    mov     ecx, 0xCCCCCCCD     ; rcx = magic (zero-extended)
    imul    rax, rcx            ; 64-bit product, < 2^64
    shr     rax, 35             ; rax = q
    test    rsi, rsi
    jz      .done
    lea     ecx, [rax + rax*4]  ; 5q
    add     ecx, ecx            ; 10q  (<= n, fits in 32 bits)
    mov     edx, edi
    sub     edx, ecx            ; r = n - 10q
    mov     [rsi], edx
.done:
    ret

; uint32_t mrajg_asm_scale_u32(uint32_t num /*edi*/, uint32_t den /*esi*/, uint32_t width /*edx*/)
; den == 0 -> 0 ; num >= den -> width ; else floor(num*width/den)
mrajg_asm_scale_u32:
    xor     eax, eax
    test    esi, esi
    jz      .done               ; den == 0
    mov     eax, edx            ; default result: width
    cmp     edi, esi
    jae     .done               ; num >= den
    mov     ecx, esi            ; rcx = den
    mov     eax, edi            ; rax = num
    mov     edi, edx            ; rdi = width
    imul    rax, rdi            ; num * width  (< 2^64)
    xor     edx, edx
    div     rcx                 ; quotient < width: cannot overflow
.done:
    ret

; uint8_t mrajg_asm_battery_pct(uint16_t pin_mv /*di*/)
; pct = clamp((2*mv - 3350) / 8, 0, 100)
mrajg_asm_battery_pct:
    movzx   eax, di
    lea     eax, [rax*2 - 3350] ; signed: negative below 3350 mV
    xor     ecx, ecx
    test    eax, eax
    cmovs   eax, ecx            ; negative -> 0
    shr     eax, 3              ; / 8
    mov     ecx, 100
    cmp     eax, ecx
    cmova   eax, ecx            ; > 100 -> 100
    ret

section .note.GNU-stack noexec
