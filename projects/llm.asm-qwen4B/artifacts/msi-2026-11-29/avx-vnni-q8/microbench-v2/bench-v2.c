#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include <time.h>

#define NBLOCKS 128
#define NBYTES (NBLOCKS * 32)
#define REPS 200000
#define ROUNDS 5

extern void q8_dot_avx2_v2(const int8_t *, const int8_t *,
                        uint64_t, int32_t *);
extern void q8_dot_vnni_v2(const int8_t *, const int8_t *,
                        uint64_t, int32_t *);

static int8_t a[NBYTES], w[NBYTES];
static int32_t ref[8], out[8];

static uint32_t rng = 0x12345678;
static uint32_t next_random(void) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static void expected(void) {
    for (int lane = 0; lane < 8; lane++) {
        int64_t sum = 0;
        for (int b = 0; b < NBLOCKS; b++)
            for (int j = 0; j < 4; j++) {
                int i = b * 32 + lane * 4 + j;
                sum += (int)a[i] * (int)w[i];
            }
        ref[lane] = (int32_t)sum;
    }
}

static int check(const char *name,
                 void (*fn)(const int8_t *, const int8_t *,
                            uint64_t, int32_t *)) {
    fn(a, w, NBLOCKS, out);
    for (int i = 0; i < 8; i++) {
        if (out[i] != ref[i]) {
            fprintf(stderr,
                    "%s MISMATCH lane=%d expected=%d actual=%d\n",
                    name, i, ref[i], out[i]);
            return 0;
        }
    }
    printf("%s_INTEGER_EXACT=PASS\n", name);
    return 1;
}

static double now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC_RAW, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

static double benchmark(
    void (*fn)(const int8_t *, const int8_t *, uint64_t, int32_t *),
    uint64_t *checksum
) {
    for (int i = 0; i < 1000; i++)
        fn(a, w, NBLOCKS, out);

    uint64_t sum = 0;
    double start = now_ns();

    for (int i = 0; i < REPS; i++) {
        fn(a, w, NBLOCKS, out);
        sum += (uint32_t)out[i & 7];
    }

    double elapsed = now_ns() - start;
    *checksum = sum;
    return elapsed / REPS;
}

static void fill_random(void) {
    for (int i = 0; i < NBYTES; i++) {
        a[i] = (int8_t)((int)(next_random() % 255) - 127);
        w[i] = (int8_t)((int)(next_random() % 255) - 127);
    }
}

static void fill_extremes(void) {
    for (int i = 0; i < NBYTES; i++) {
        a[i] = (i & 1) ? 127 : -127;
        w[i] = (i & 2) ? 127 : -127;
    }
}

int main(void) {
    printf("DEVICE=CPU_ONLY\n");
    printf("NBLOCKS=%d BYTES_PER_INPUT=%d REPS=%d ROUNDS=%d\n",
           NBLOCKS, NBYTES, REPS, ROUNDS);

    fill_random();
    expected();

    if (!check("AVX2_RANDOM", q8_dot_avx2_v2) ||
        !check("VNNI_RANDOM", q8_dot_vnni_v2))
        return 2;

    fill_extremes();
    expected();

    if (!check("AVX2_EXTREMES", q8_dot_avx2_v2) ||
        !check("VNNI_EXTREMES", q8_dot_vnni_v2))
        return 3;

    fill_random();

    double avx[ROUNDS], vnni[ROUNDS];
    uint64_t ca = 0, cv = 0;

    for (int r = 0; r < ROUNDS; r++) {
        if (r & 1) {
            vnni[r] = benchmark(q8_dot_vnni_v2, &cv);
            avx[r] = benchmark(q8_dot_avx2_v2, &ca);
        } else {
            avx[r] = benchmark(q8_dot_avx2_v2, &ca);
            vnni[r] = benchmark(q8_dot_vnni_v2, &cv);
        }
    }

    for (int r = 0; r < ROUNDS; r++)
        printf("ROUND_%d AVX2_NS=%.2f VNNI_NS=%.2f\n",
               r + 1, avx[r], vnni[r]);

    /* Ordenar cinco mediciones para obtener la mediana. */
    for (int i = 0; i < ROUNDS; i++)
        for (int j = i + 1; j < ROUNDS; j++) {
            if (avx[j] < avx[i]) {
                double t = avx[i]; avx[i] = avx[j]; avx[j] = t;
            }
            if (vnni[j] < vnni[i]) {
                double t = vnni[i]; vnni[i] = vnni[j]; vnni[j] = t;
            }
        }

    double speedup = avx[ROUNDS / 2] / vnni[ROUNDS / 2];

    printf("AVX2_MEDIAN_NS=%.2f\n", avx[ROUNDS / 2]);
    printf("VNNI_MEDIAN_NS=%.2f\n", vnni[ROUNDS / 2]);
    printf("VNNI_SPEEDUP=%.4fx\n", speedup);
    printf("CHECKSUM_AVX2=%" PRIu64 "\n", ca);
    printf("CHECKSUM_VNNI=%" PRIu64 "\n", cv);
    printf("RESULT=PASS\n");
    return 0;
}
