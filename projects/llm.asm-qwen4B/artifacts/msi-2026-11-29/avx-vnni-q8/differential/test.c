#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

extern uint64_t matmul_init_cpu_features(void);
extern void matmul_set_fp16(uint64_t);
extern void quantize_x_q8_0(const float *, uint64_t);
extern void matmul_q8_0_range(
    const void *, const float *, float *,
    uint64_t, uint64_t, uint64_t
);
extern uint32_t g_has_avx_vnni;

static uint32_t seed = 0x91e10da5u;

static uint32_t rnd(void) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

static void *aligned(size_t n) {
    void *p = NULL;
    if (posix_memalign(&p, 64, n ? n : 64) != 0) return NULL;
    return p;
}

static int run_case(uint64_t K, int fp16) {
    const uint64_t M = 5;
    const uint64_t scale_bytes = fp16 ? K / 16 : K / 8;
    const uint64_t stride = K + scale_bytes;

    uint8_t *W = aligned(M * stride);
    float *x = aligned(K * sizeof(float));
    float *out_avx2 = aligned(M * sizeof(float));
    float *out_vnni = aligned(M * sizeof(float));

    if (!W || !x || !out_avx2 || !out_vnni) {
        fprintf(stderr, "ERROR: allocation K=%lu\n", K);
        return 0;
    }

    for (uint64_t i = 0; i < K; ++i) {
        int v = (int)(rnd() % 20001) - 10000;
        x[i] = (float)v / 317.0f;
    }

    for (uint64_t r = 0; r < M; ++r) {
        uint8_t *row = W + r * stride;

        for (uint64_t i = 0; i < K; ++i) {
            int v = (int)(rnd() % 255) - 127;
            ((int8_t *)row)[i] = (int8_t)v;
        }

        if (fp16) {
            _Float16 *s = (_Float16 *)(row + K);
            for (uint64_t b = 0; b < K / 32; ++b) {
                float value = 0.0005f + (float)(rnd() % 1000) / 100000.0f;
                s[b] = (_Float16)value;
            }
        } else {
            float *s = (float *)(row + K);
            for (uint64_t b = 0; b < K / 32; ++b) {
                s[b] = 0.0005f + (float)(rnd() % 1000) / 100000.0f;
            }
        }
    }

    matmul_set_fp16(fp16);
    quantize_x_q8_0(x, K);

    g_has_avx_vnni = 0;
    matmul_q8_0_range(W, x, out_avx2, K, 0, M);

    g_has_avx_vnni = 1;
    matmul_q8_0_range(W, x, out_vnni, K, 0, M);

    int exact = memcmp(out_avx2, out_vnni, M * sizeof(float)) == 0;
    float max_abs = 0.0f;

    for (uint64_t i = 0; i < M; ++i) {
        float d = fabsf(out_avx2[i] - out_vnni[i]);
        if (d > max_abs) max_abs = d;
    }

    printf("K=%-5lu scales=%s exact=%s max_abs_diff=%.9g\n",
           K, fp16 ? "FP16" : "FP32",
           exact ? "YES" : "NO", max_abs);

    free(W);
    free(x);
    free(out_avx2);
    free(out_vnni);
    return exact;
}

int main(void) {
    uint64_t detected = matmul_init_cpu_features();

    printf("AVX_VNNI_DETECTED=%lu\n", detected);
    if (detected != 1) {
        fprintf(stderr, "ERROR: AVX-VNNI unavailable; refusing VNNI test\n");
        return 2;
    }

    const uint64_t lengths[] = {
        32, 64, 96, 128, 160, 192, 224, 256, 288, 512, 1024
    };

    unsigned passed = 0;
    unsigned total = 0;

    for (int fp16 = 0; fp16 <= 1; ++fp16) {
        for (unsigned i = 0; i < sizeof(lengths) / sizeof(lengths[0]); ++i) {
            ++total;
            if (run_case(lengths[i], fp16)) ++passed;
        }
    }

    printf("DIFFERENTIAL_TESTS=%u/%u\n", passed, total);
    printf("RESULT=%s\n", passed == total ? "PASS" : "FAIL");
    return passed == total ? 0 : 1;
}
