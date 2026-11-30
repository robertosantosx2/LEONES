; ============================================================================
; test_asmbin_validate.asm — standalone Linux syscall harness
; Tests a valid synthetic header and malformed size/range/dimension cases.
; Exit status 0 means all assertions passed.
; ============================================================================

bits 64
default rel
%include "constants.inc"

%define FIXTURE_SIZE 9709312
%define UNTIED_SIZE 10888960

extern asmbin_validate
extern asmbin_rank_scratch_before
extern asmbin_rank_scratch_after
extern asmbin_scratch_lock
global _start

section .text
_start:
    ; Verify SysV callee-saved registers and stack balance on a valid fixture.
    mov     rbx, 0x1111111111111111
    mov     rbp, 0x2222222222222222
    mov     r12, 0x3333333333333333
    mov     r13, 0x4444444444444444
    mov     r14, 0x5555555555555555
    mov     r15, 0x6666666666666666
    mov     [rel saved_rsp], rsp
    mov     rax, 0xA55A112233445566
    mov     [rel asmbin_rank_scratch_before], rax
    mov     rax, 0x5AA5FFEEDDCCBBAA
    mov     [rel asmbin_rank_scratch_after], rax
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jnz     fail
    mov     rax, 0xA55A112233445566
    cmp     [rel asmbin_rank_scratch_before], rax
    jne     fail
    mov     rax, 0x5AA5FFEEDDCCBBAA
    cmp     [rel asmbin_rank_scratch_after], rax
    jne     fail
    cmp     dword [rel asmbin_scratch_lock], 0
    jne     fail
    cmp     rsp, [rel saved_rsp]
    jne     fail
    mov     rax, 0x1111111111111111
    cmp     rbx, rax
    jne     fail
    mov     rax, 0x2222222222222222
    cmp     rbp, rax
    jne     fail
    mov     rax, 0x3333333333333333
    cmp     r12, rax
    jne     fail
    mov     rax, 0x4444444444444444
    cmp     r13, rax
    jne     fail
    mov     rax, 0x5555555555555555
    cmp     r14, rax
    jne     fail
    mov     rax, 0x6666666666666666
    cmp     r15, rax
    jne     fail

    ; Preserve a pristine copy for untied-layout tests. Earlier negative cases
    ; deliberately mutate the primary fixture and restore it independently.
    lea     rsi, [rel fixture]
    lea     rdi, [rel fixture_untied]
    mov     rcx, FIXTURE_SIZE
    rep movsb

    ; Simulate another validator holding the shared scratch lock. This call
    ; must fail fast without clearing the lock or touching either canary.
    mov     dword [rel asmbin_scratch_lock], 1
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    cmp     dword [rel asmbin_scratch_lock], 1
    jne     fail
    mov     rax, 0xA55A112233445566
    cmp     [rel asmbin_rank_scratch_before], rax
    jne     fail
    mov     rax, 0x5AA5FFEEDDCCBBAA
    cmp     [rel asmbin_rank_scratch_after], rax
    jne     fail
    mov     dword [rel asmbin_scratch_lock], 0
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jnz     fail
    cmp     dword [rel asmbin_scratch_lock], 0
    jne     fail

    ; Null base pointers must be rejected.
    xor     edi, edi
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail

    ; ASMBIN v2 uses 2-byte scales per Q8 block, so its canonical
    ; embedding/layer/final-norm offsets and actual size differ from v1.
    mov     dword [rel fixture + HDR_VERSION], ASMBIN_VERSION_V2
    mov     dword [rel fixture + HDR_FLAGS], HDR_FLAG_TIED_EMB | HDR_FLAG_QK_NORM | HDR_FLAG_FP16_SCALES
    mov     qword [rel fixture + HDR_LAYER_STRIDE], 8128
    mov     qword [rel fixture + HDR_OFF_EMBED], 8520960
    mov     qword [rel fixture + HDR_OFF_LAYERS], 9635072
    mov     qword [rel fixture + HDR_OFF_FINAL_NORM], 9643200
    mov     qword [rel fixture + HDR_FILE_SIZE], 9643328
    lea     rdi, [rel fixture]
    mov     rsi, 9643328
    call    asmbin_validate
    test    rax, rax
    jnz     fail
    mov     dword [rel fixture + HDR_VERSION], ASMBIN_VERSION
    mov     dword [rel fixture + HDR_FLAGS], HDR_FLAG_TIED_EMB | HDR_FLAG_QK_NORM
    mov     qword [rel fixture + HDR_LAYER_STRIDE], 8576
    mov     qword [rel fixture + HDR_OFF_EMBED], 8520960
    mov     qword [rel fixture + HDR_OFF_LAYERS], 9700608
    mov     qword [rel fixture + HDR_OFF_FINAL_NORM], 9709184
    mov     qword [rel fixture + HDR_FILE_SIZE], FIXTURE_SIZE

    ; Invalid magic must be rejected.
    mov     dword [rel fixture + HDR_MAGIC], 0
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + HDR_MAGIC], ASMBIN_MAGIC

    ; Unknown format versions must be rejected.
    mov     dword [rel fixture + HDR_VERSION], 3
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + HDR_VERSION], ASMBIN_VERSION

    ; A missing required flag must be rejected.
    mov     dword [rel fixture + HDR_FLAGS], HDR_FLAG_TIED_EMB
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + HDR_FLAGS], HDR_FLAG_TIED_EMB | HDR_FLAG_QK_NORM

    ; RMS epsilon must be positive and finite.
    mov     dword [rel fixture + HDR_RMS_EPS], 0
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + HDR_RMS_EPS], 0xBF800000
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + HDR_RMS_EPS], 0x7F800000
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + HDR_RMS_EPS], 0x7FC00000
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + HDR_RMS_EPS], 0x3A83126F

    ; RoPE theta must also be positive and finite.
    mov     dword [rel fixture + HDR_ROPE_THETA], 0
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + HDR_ROPE_THETA], 0x7F800000
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + HDR_ROPE_THETA], 0x44800000

    ; A truncated fixed header must be rejected before dereference.
    lea     rdi, [rel fixture]
    mov     rsi, 127
    call    asmbin_validate
    test    rax, rax
    jz      fail

    ; Declared size mismatch.
    mov     qword [rel fixture + HDR_FILE_SIZE], FIXTURE_SIZE - 1
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture + HDR_FILE_SIZE], FIXTURE_SIZE

    ; Embedding offset outside the file.
    mov     qword [rel fixture + HDR_OFF_EMBED], FIXTURE_SIZE + 8
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture + HDR_OFF_EMBED], 8520960

    ; Top-level sections must begin at 64-byte boundaries.
    mov     qword [rel fixture + HDR_OFF_EMBED], 8520961
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture + HDR_OFF_EMBED], 8520960

    ; A tokenizer section extending past actual_size must be rejected pre-read.
    mov     qword [rel fixture + HDR_OFF_EMBED], FIXTURE_SIZE + 64
    mov     qword [rel fixture + HDR_OFF_LAYERS], FIXTURE_SIZE + 128
    mov     qword [rel fixture + HDR_OFF_FINAL_NORM], FIXTURE_SIZE + 192
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture + HDR_OFF_EMBED], 8520960
    mov     qword [rel fixture + HDR_OFF_LAYERS], 9700608
    mov     qword [rel fixture + HDR_OFF_FINAL_NORM], 9709184

    ; Layer stride must be 64-byte aligned.
    mov     qword [rel fixture + HDR_LAYER_STRIDE], 65
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture + HDR_LAYER_STRIDE], 8576

    ; A 64-byte-aligned but incorrect canonical layer stride must be rejected.
    mov     qword [rel fixture + HDR_LAYER_STRIDE], 8640
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture + HDR_LAYER_STRIDE], 8576

    ; Final norm must immediately follow the complete layer section.
    mov     qword [rel fixture + HDR_OFF_FINAL_NORM], 9709248
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture + HDR_OFF_FINAL_NORM], 9709184

    ; Tokenizer sub-offset must not overlap its 64-byte section header.
    mov     qword [rel fixture + 128 + TOKH_OFF_B2T], 32
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture + 128 + TOKH_OFF_B2T], 64

    ; Tokenizer reserved header bytes must remain zero.
    mov     qword [rel fixture + 128 + 32], 1
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture + 128 + 32], 0

    ; Byte-to-token IDs must be inside the vocabulary.
    mov     dword [rel fixture + 192], 32768
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + 192], 0

    ; Byte-to-token IDs must also be pairwise distinct.
    mov     dword [rel fixture + 196], 0
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + 196], 1

    ; Token offsets must be monotonic.
    mov     dword [rel fixture + 1220], 2
    mov     dword [rel fixture + 1224], 1
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + 1220], 0
    mov     dword [rel fixture + 1224], 0

    ; Last token offset must produce the canonical token-bytes/table boundary.
    mov     dword [rel fixture + 132288], 1
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + 132288], 0

    ; Token-offset sub-array must begin at its canonical location.
    mov     qword [rel fixture + 128 + TOKH_OFF_OFFSETS], 1096
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture + 128 + TOKH_OFF_OFFSETS], 1088

    ; BPE left/right token IDs must be inside the vocabulary.
    mov     dword [rel fixture + 6283700], 32768
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + 6283700], 1

    ; BPE merged token ID must be inside the vocabulary.
    mov     dword [rel fixture + 6283704], 32768
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + 6283704], 3

    ; BPE rank must be inside the vocabulary.
    mov     dword [rel fixture + 6283708], 32768
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + 6283708], 0

    ; BPE ranks must be globally unique.
    mov     dword [rel fixture + 6283724], 0
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + 6283724], 1

    ; BPE ranks must be contiguous from zero (rank 1 is omitted).
    mov     dword [rel fixture + 6283724], 130
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + 6283724], 1

    ; Empty BPE slots must have zero key and merged ID.
    mov     qword [rel fixture + 6283728], 1
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture + 6283728], 0

    ; Duplicate BPE keys in the same probe chain must be rejected.
    mov     rax, 0x00005BF900003AD7
    mov     qword [rel fixture + 6283712], rax
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     rax, 0x0000756500004CE9
    mov     qword [rel fixture + 6283712], rax

    ; An empty slot before a displaced key breaks its linear-probe chain.
    mov     qword [rel fixture + 6283696], 0
    mov     dword [rel fixture + 6283704], 0
    mov     dword [rel fixture + 6283708], 0xFFFFFFFF
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     rax, 0x00005BF900003AD7
    mov     qword [rel fixture + 6283696], rax
    mov     dword [rel fixture + 6283704], 5840
    mov     dword [rel fixture + 6283708], 0

    ; Invalid tokenizer hash mask must be rejected.
    mov     dword [rel fixture + HDR_HT_MASK], 63
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + HDR_HT_MASK], 524287

    ; EOS IDs must be inside the vocabulary.
    mov     dword [rel fixture + HDR_EOS_1], 32768
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + HDR_EOS_1], 0

    ; EOS_2 must also be inside the vocabulary.
    mov     dword [rel fixture + HDR_EOS_2], 32768
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + HDR_EOS_2], 0

    ; q_dim above the fixed Q8 kernel limit must be rejected.
    mov     dword [rel fixture + HDR_N_HEADS], 129
    mov     dword [rel fixture + HDR_HEAD_DIM], 128
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + HDR_N_HEADS], 1
    mov     dword [rel fixture + HDR_HEAD_DIM], 32

    ; max_seq_len must be nonzero.
    mov     dword [rel fixture + HDR_MAX_SEQ_LEN], 0
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     dword [rel fixture + HDR_MAX_SEQ_LEN], 128

    ; A tied model must keep off_lm_head (bytes 112..119) equal to zero.
    mov     qword [rel fixture + HDR_OFF_LM_HEAD], 1
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture + HDR_OFF_LM_HEAD], 0

    ; The final eight header bytes remain reserved and zero.
    mov     qword [rel fixture + 120], 1
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture + 120], 0

    ; A valid untied v1 fixture places the independent Q8 LM head directly
    ; after the aligned final norm. The extra bytes are backed by the fixture.
    mov     dword [rel fixture_untied + HDR_FLAGS], HDR_FLAG_QK_NORM
    mov     qword [rel fixture_untied + HDR_OFF_LM_HEAD], FIXTURE_SIZE
    mov     qword [rel fixture_untied + HDR_FILE_SIZE], UNTIED_SIZE
    lea     rdi, [rel fixture_untied]
    mov     rsi, UNTIED_SIZE
    call    asmbin_validate
    test    rax, rax
    jnz     fail

    ; Untied flag with a zero LM-head offset must be rejected.
    mov     qword [rel fixture_untied + HDR_OFF_LM_HEAD], 0
    lea     rdi, [rel fixture_untied]
    mov     rsi, UNTIED_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture_untied + HDR_OFF_LM_HEAD], FIXTURE_SIZE

    ; Untied LM-head offsets must be 64-byte aligned.
    mov     qword [rel fixture_untied + HDR_OFF_LM_HEAD], FIXTURE_SIZE + 1
    lea     rdi, [rel fixture_untied]
    mov     rsi, UNTIED_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture_untied + HDR_OFF_LM_HEAD], FIXTURE_SIZE

    ; An aligned but non-canonical LM-head offset must be rejected.
    mov     qword [rel fixture_untied + HDR_OFF_LM_HEAD], FIXTURE_SIZE + 64
    lea     rdi, [rel fixture_untied]
    mov     rsi, UNTIED_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail
    mov     qword [rel fixture_untied + HDR_OFF_LM_HEAD], FIXTURE_SIZE

    ; The independent LM-head extent must fit within the declared file end.
    mov     qword [rel fixture_untied + HDR_FILE_SIZE], UNTIED_SIZE - 64
    lea     rdi, [rel fixture_untied]
    mov     rsi, UNTIED_SIZE - 64
    call    asmbin_validate
    test    rax, rax
    jz      fail

    ; Restore the valid tied fixture for the remaining regression cases.
    mov     dword [rel fixture_untied + HDR_FLAGS], HDR_FLAG_TIED_EMB | HDR_FLAG_QK_NORM
    mov     qword [rel fixture_untied + HDR_OFF_LM_HEAD], 0
    mov     qword [rel fixture_untied + HDR_FILE_SIZE], FIXTURE_SIZE

    ; Invalid GQA divisibility.
    mov     dword [rel fixture + HDR_N_KV_HEADS], 2
    lea     rdi, [rel fixture]
    mov     rsi, FIXTURE_SIZE
    call    asmbin_validate
    test    rax, rax
    jz      fail

    mov     eax, 60
    xor     edi, edi
    syscall
fail:
    ; 100: malformed fixture unexpectedly accepted.
    ; 101..: valid fixture rejected; add abs(error) to 100 for diagnosis.
    test    rax, rax
    jz      .assertion_failed
    neg     eax
    add     eax, 100
    mov     edi, eax
    mov     eax, 60
    syscall
.assertion_failed:
    mov     eax, 60
    mov     edi, 100
    syscall
section .data
align 8
saved_rsp: dq 0

fixture:
    dd ASMBIN_MAGIC
    dd ASMBIN_VERSION
    dd 32                         ; dim
    dd 32                         ; hidden_dim
    dd 1                          ; n_layers
    dd 1                          ; n_heads
    dd 1                          ; n_kv_heads
    dd 32                         ; head_dim
    dd 32768                     ; vocab_size
    dd 128                        ; max_seq_len
    dd 0x3A83126F                 ; rms_eps (float32)
    dd 0x44800000                 ; rope_theta (float32)
    dd 0, 0                       ; eos ids
    dd 524287                     ; fixed 19-bit BPE hash mask
    dd HDR_FLAG_TIED_EMB | HDR_FLAG_QK_NORM
    dq 128                        ; tokenizer offset
    dq 8520960                   ; embedding offset
    dq 9700608                    ; layers offset
    dq 8576                       ; canonical v1 layer stride
    dq 9709184                    ; final norm offset
    dq FIXTURE_SIZE               ; file size
    times 128 - ($ - fixture) db 0
    dq 64, 1088, 132224, 132224  ; canonical tokenizer sub-offsets
    times 192 - ($ - fixture) db 0
    %assign byte_id 0
    %rep 256
        dd byte_id
        %assign byte_id byte_id + 1
    %endrep                         ; byte_to_tok[256] = 0..255
    times 1216 - ($ - fixture) db 0
    times (32768 + 1) * 4 db 0   ; monotonic token_offsets[]
    times 132352 - ($ - fixture) db 0
    times 384459 dq 0, 0xFFFFFFFF00000000 ; empty slots before the collision cluster
    ; 130 distinct keys deliberately share home slot 384459. The final key
    ; requires 129 displaced probes, proving acceptance beyond the old 128 cap.
    dq 0x00005BF900003AD7 ; home=384459
    dd 5840, 0
    dq 0x0000756500004CE9 ; home=384459
    dd 16974, 1
    dq 0x00000C17000021F7 ; home=384459
    dd 11790, 2
    dq 0x000045B50000441D ; home=384459
    dd 2514, 3
    dq 0x0000343E00003A4E ; home=384459
    dd 28300, 4
    dq 0x00001A660000106E ; home=384459
    dd 10964, 5
    dq 0x000015E400006C93 ; home=384459
    dd 631, 6
    dq 0x000025E800003774 ; home=384459
    dd 23900, 7
    dq 0x0000665300006BFF ; home=384459
    dd 21074, 8
    dq 0x0000509C00005BD1 ; home=384459
    dd 11373, 9
    dq 0x0000166A00003EBC ; home=384459
    dd 21798, 10
    dq 0x0000550400004551 ; home=384459
    dd 6741, 11
    dq 0x00004C3E000021D5 ; home=384459
    dd 28179, 12
    dq 0x000057CE000071A1 ; home=384459
    dd 18799, 13
    dq 0x00006F7300000541 ; home=384459
    dd 29876, 14
    dq 0x0000006A00007CAF ; home=384459
    dd 32025, 15
    dq 0x000042280000255A ; home=384459
    dd 26498, 16
    dq 0x00002FE400007994 ; home=384459
    dd 10616, 17
    dq 0x0000225B000018B1 ; home=384459
    dd 15116, 18
    dq 0x0000212C00000E70 ; home=384459
    dd 12188, 19
    dq 0x0000425700001CDE ; home=384459
    dd 24373, 20
    dq 0x00002F4900006A42 ; home=384459
    dd 6539, 21
    dq 0x00005C9400004A29 ; home=384459
    dd 9917, 22
    dq 0x000001FA00001119 ; home=384459
    dd 4883, 23
    dq 0x000071CA00000560 ; home=384459
    dd 30506, 24
    dq 0x0000089100001797 ; home=384459
    dd 8232, 25
    dq 0x000059CA00001DD9 ; home=384459
    dd 30627, 26
    dq 0x00000EB900006B26 ; home=384459
    dd 31199, 27
    dq 0x00006D0B0000413B ; home=384459
    dd 11846, 28
    dq 0x00006DCE000033AE ; home=384459
    dd 8572, 29
    dq 0x000021290000734F ; home=384459
    dd 5240, 30
    dq 0x0000779700000508 ; home=384459
    dd 31903, 31
    dq 0x0000353E00004D0B ; home=384459
    dd 585, 32
    dq 0x00007C8200002590 ; home=384459
    dd 8722, 33
    dq 0x0000313B000066F6 ; home=384459
    dd 6193, 34
    dq 0x00003DFD00005C24 ; home=384459
    dd 6689, 35
    dq 0x00001FFD0000042F ; home=384459
    dd 9260, 36
    dq 0x000078F200006BAC ; home=384459
    dd 25758, 37
    dq 0x00007A240000110E ; home=384459
    dd 2866, 38
    dq 0x00006A480000294E ; home=384459
    dd 5014, 39
    dq 0x000030B100001B8B ; home=384459
    dd 19516, 40
    dq 0x0000356D0000448F ; home=384459
    dd 31228, 41
    dq 0x00000B2500003800 ; home=384459
    dd 17189, 42
    dq 0x0000458D000060FC ; home=384459
    dd 9865, 43
    dq 0x00003AC0000003A3 ; home=384459
    dd 15971, 44
    dq 0x0000706C0000039B ; home=384459
    dd 29703, 45
    dq 0x0000278A00006DE6 ; home=384459
    dd 5488, 46
    dq 0x00006F410000729C ; home=384459
    dd 25053, 47
    dq 0x0000566200004716 ; home=384459
    dd 7544, 48
    dq 0x000016D60000568A ; home=384459
    dd 28000, 49
    dq 0x0000180C0000752E ; home=384459
    dd 3386, 50
    dq 0x00002EA70000468D ; home=384459
    dd 30004, 51
    dq 0x00002F0C000049F8 ; home=384459
    dd 30980, 52
    dq 0x00004E3E0000474F ; home=384459
    dd 5517, 53
    dq 0x00002454000029C8 ; home=384459
    dd 19996, 54
    dq 0x0000393300000A5A ; home=384459
    dd 17293, 55
    dq 0x000041F200001973 ; home=384459
    dd 23397, 56
    dq 0x000031D600007648 ; home=384459
    dd 10270, 57
    dq 0x000008F300007FE1 ; home=384459
    dd 2260, 58
    dq 0x00002C1300002624 ; home=384459
    dd 21047, 59
    dq 0x0000432800003817 ; home=384459
    dd 31551, 60
    dq 0x0000363E00005FC8 ; home=384459
    dd 5638, 61
    dq 0x0000265B000063A5 ; home=384459
    dd 2560, 62
    dq 0x0000186A00006436 ; home=384459
    dd 31904, 63
    dq 0x00003A5F0000797A ; home=384459
    dd 13273, 64
    dq 0x0000497800006EC7 ; home=384459
    dd 14399, 65
    dq 0x0000092200007765 ; home=384459
    dd 135, 66
    dq 0x000072CA0000181D ; home=384459
    dd 2791, 67
    dq 0x000076C300004EAE ; home=384459
    dd 17777, 68
    dq 0x00002AB50000245F ; home=384459
    dd 20244, 69
    dq 0x000018D900001725 ; home=384459
    dd 12286, 70
    dq 0x00005A00000029C0 ; home=384459
    dd 960, 71
    dq 0x000058CA00000B1C ; home=384459
    dd 25574, 72
    dq 0x00003F2F00000186 ; home=384459
    dd 16565, 73
    dq 0x000079F200007E69 ; home=384459
    dd 30811, 74
    dq 0x00004094000017AE ; home=384459
    dd 22594, 75
    dq 0x00000C1E0000365A ; home=384459
    dd 17016, 76
    dq 0x000047B8000004B8 ; home=384459
    dd 19568, 77
    dq 0x0000249100004A12 ; home=384459
    dd 28323, 78
    dq 0x0000765E00004B43 ; home=384459
    dd 16801, 79
    dq 0x000046F200007724 ; home=384459
    dd 15894, 80
    dq 0x0000223300003590 ; home=384459
    dd 22467, 81
    dq 0x0000647B000029A6 ; home=384459
    dd 3617, 82
    dq 0x000067AA00005961 ; home=384459
    dd 16651, 83
    dq 0x00001F3000006238 ; home=384459
    dd 360, 84
    dq 0x0000582C000060A9 ; home=384459
    dd 14549, 85
    dq 0x00002A17000079EC ; home=384459
    dd 9219, 86
    dq 0x00002E1300004B9E ; home=384459
    dd 31153, 87
    dq 0x00007BE70000163E ; home=384459
    dd 4645, 88
    dq 0x00007EBF00006B54 ; home=384459
    dd 27155, 89
    dq 0x000071A20000223F ; home=384459
    dd 5089, 90
    dq 0x0000402C00007922 ; home=384459
    dd 14670, 91
    dq 0x00007A5A00001CF5 ; home=384459
    dd 5967, 92
    dq 0x00005F5E00007679 ; home=384459
    dd 21975, 93
    dq 0x0000261E0000435B ; home=384459
    dd 27001, 94
    dq 0x000044E4000028E4 ; home=384459
    dd 28104, 95
    dq 0x0000566900005B79 ; home=384459
    dd 12770, 96
    dq 0x00003EEF0000461B ; home=384459
    dd 1290, 97
    dq 0x00007B24000023CB ; home=384459
    dd 7919, 98
    dq 0x00005A94000024AF ; home=384459
    dd 32579, 99
    dq 0x00002D1A00004D44 ; home=384459
    dd 31326, 100
    dq 0x00007BB100000A57 ; home=384459
    dd 1544, 101
    dq 0x00003D9100004456 ; home=384459
    dd 487, 102
    dq 0x00006F0400005252 ; home=384459
    dd 16726, 103
    dq 0x00003D2C000040EB ; home=384459
    dd 32279, 104
    dq 0x0000601A00005489 ; home=384459
    dd 13475, 105
    dq 0x00006E9F00004EE7 ; home=384459
    dd 15750, 106
    dq 0x000060E400005B5F ; home=384459
    dd 15427, 107
    dq 0x0000491300006B5C ; home=384459
    dd 13423, 108
    dq 0x00004F7700000114 ; home=384459
    dd 20619, 109
    dq 0x0000510100005F3C ; home=384459
    dd 12349, 110
    dq 0x00000EBC00000647 ; home=384459
    dd 5379, 111
    dq 0x0000241E00001DE1 ; home=384459
    dd 16895, 112
    dq 0x00007CEE00003D5E ; home=384459
    dd 14924, 113
    dq 0x000038FA00006352 ; home=384459
    dd 7244, 114
    dq 0x000040C300000F32 ; home=384459
    dd 20469, 115
    dq 0x0000709F00007461 ; home=384459
    dd 25856, 116
    dq 0x000014E4000059D6 ; home=384459
    dd 28346, 117
    dq 0x0000167B000002A3 ; home=384459
    dd 6430, 118
    dq 0x000017AA00000CE4 ; home=384459
    dd 9358, 119
    dq 0x000018A00000701D ; home=384459
    dd 2237, 120
    dq 0x000038CB00006BCE ; home=384459
    dd 9369, 121
    dq 0x00001805000060CB ; home=384459
    dd 30928, 122
    dq 0x00004B4C000037DE ; home=384459
    dd 810, 123
    dq 0x000026C000006710 ; home=384459
    dd 3536, 124
    dq 0x0000553A00005138 ; home=384459
    dd 9842, 125
    dq 0x0000795A00000A38 ; home=384459
    dd 914, 126
    dq 0x00000F7C00005D99 ; home=384459
    dd 27925, 127
    dq 0x000030AA00000728 ; home=384459
    dd 14290, 128
    dq 0x0000072C0000016F ; home=384459
    dd 2203, 129
    times 139699 dq 0, 0xFFFFFFFF00000000 ; remaining empty slots
    times FIXTURE_SIZE - ($ - fixture) db 0
    times FIXTURE_SIZE - ($ - fixture_untied) db 0

section .bss
align 64
fixture_untied: resb UNTIED_SIZE

    times UNTIED_SIZE - FIXTURE_SIZE db 0

section .note.GNU-stack noalloc noexec nowrite progbits
