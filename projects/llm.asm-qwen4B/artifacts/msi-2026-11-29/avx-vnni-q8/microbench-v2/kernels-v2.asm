bits 64
default rel

section .text

; V2: cuatro acumuladores independientes.
; nblocks debe ser múltiplo de cuatro.
; Devuelve la suma de los cuatro acumuladores en out[0..7].

global q8_dot_avx2_v2
q8_dot_avx2_v2:
    vpxor ymm3, ymm3, ymm3
    vpxor ymm4, ymm4, ymm4
    vpxor ymm5, ymm5, ymm5
    vpxor ymm6, ymm6, ymm6

    vpcmpeqw ymm15, ymm15, ymm15
    vpsrlw ymm15, ymm15, 15

    mov rax, rdx
    shr rax, 2
    test rax, rax
    jz .avx2_v2_reduce

align 16
.avx2_v2_loop:
    ; Bloque 0
    vmovdqu ymm0, [rdi]
    vmovdqu ymm1, [rsi]
    vpabsb ymm2, ymm0
    vpsignb ymm1, ymm1, ymm0
    vpmaddubsw ymm1, ymm2, ymm1
    vpmaddwd ymm1, ymm1, ymm15
    vpaddd ymm3, ymm3, ymm1

    ; Bloque 1
    vmovdqu ymm0, [rdi+32]
    vmovdqu ymm1, [rsi+32]
    vpabsb ymm2, ymm0
    vpsignb ymm1, ymm1, ymm0
    vpmaddubsw ymm1, ymm2, ymm1
    vpmaddwd ymm1, ymm1, ymm15
    vpaddd ymm4, ymm4, ymm1

    ; Bloque 2
    vmovdqu ymm0, [rdi+64]
    vmovdqu ymm1, [rsi+64]
    vpabsb ymm2, ymm0
    vpsignb ymm1, ymm1, ymm0
    vpmaddubsw ymm1, ymm2, ymm1
    vpmaddwd ymm1, ymm1, ymm15
    vpaddd ymm5, ymm5, ymm1

    ; Bloque 3
    vmovdqu ymm0, [rdi+96]
    vmovdqu ymm1, [rsi+96]
    vpabsb ymm2, ymm0
    vpsignb ymm1, ymm1, ymm0
    vpmaddubsw ymm1, ymm2, ymm1
    vpmaddwd ymm1, ymm1, ymm15
    vpaddd ymm6, ymm6, ymm1

    add rdi, 128
    add rsi, 128
    dec rax
    jnz .avx2_v2_loop

.avx2_v2_reduce:
    vpaddd ymm3, ymm3, ymm4
    vpaddd ymm5, ymm5, ymm6
    vpaddd ymm3, ymm3, ymm5
    vmovdqu [rcx], ymm3
    vzeroupper
    ret


global q8_dot_vnni_v2
q8_dot_vnni_v2:
    vpxor ymm3, ymm3, ymm3
    vpxor ymm4, ymm4, ymm4
    vpxor ymm5, ymm5, ymm5
    vpxor ymm6, ymm6, ymm6

    mov rax, rdx
    shr rax, 2
    test rax, rax
    jz .vnni_v2_reduce

align 16
.vnni_v2_loop:
    ; Bloque 0
    vmovdqu ymm0, [rdi]
    vmovdqu ymm1, [rsi]
    vpabsb ymm2, ymm0
    vpsignb ymm1, ymm1, ymm0
    db 0xc4,0xe2,0x6d,0x50,0xd9

    ; Bloque 1
    vmovdqu ymm0, [rdi+32]
    vmovdqu ymm1, [rsi+32]
    vpabsb ymm2, ymm0
    vpsignb ymm1, ymm1, ymm0
    db 0xc4,0xe2,0x6d,0x50,0xe1

    ; Bloque 2
    vmovdqu ymm0, [rdi+64]
    vmovdqu ymm1, [rsi+64]
    vpabsb ymm2, ymm0
    vpsignb ymm1, ymm1, ymm0
    db 0xc4,0xe2,0x6d,0x50,0xe9

    ; Bloque 3
    vmovdqu ymm0, [rdi+96]
    vmovdqu ymm1, [rsi+96]
    vpabsb ymm2, ymm0
    vpsignb ymm1, ymm1, ymm0
    db 0xc4,0xe2,0x6d,0x50,0xf1

    add rdi, 128
    add rsi, 128
    dec rax
    jnz .vnni_v2_loop

.vnni_v2_reduce:
    vpaddd ymm3, ymm3, ymm4
    vpaddd ymm5, ymm5, ymm6
    vpaddd ymm3, ymm3, ymm5
    vmovdqu [rcx], ymm3
    vzeroupper
    ret
