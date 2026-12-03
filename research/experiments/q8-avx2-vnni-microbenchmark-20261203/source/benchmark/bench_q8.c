/*
 * Isolated caller for the production matmul_q8_0_range kernel.
 * Data generation, activation quantization and format selection are outside
 * the timed region. The measured operation is the public range wrapper plus
 * its real per-row AVX2/AVX-VNNI Q8_0 dot-product path.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifndef BENCH_VNNI
#define BENCH_VNNI 0
#endif

extern void quantize_x_q8_0(const float *, uint64_t);
extern void matmul_set_fp16(uint64_t);
extern void matmul_set_wq4(uint64_t);
extern void matmul_q8_0_range(const void *, const float *, float *,
                              uint64_t, uint64_t, uint64_t);
#if BENCH_VNNI
extern uint64_t matmul_init_cpu_features(void);
#endif

static uint32_t rng_state = 0x6d2b79f5u;
static uint32_t rnd(void) {
    uint32_t x = rng_state;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return rng_state = x;
}
static uint16_t f32_to_f16(float f) {
    uint32_t x; memcpy(&x, &f, 4);
    uint32_t sign=(x>>16)&0x8000u, mant=x&0x7fffffu;
    int exp=(int)((x>>23)&0xffu)-127+15;
    if (exp<=0) {
        if (exp < -10) return (uint16_t)sign;
        mant=(mant|0x800000u)>>(1-exp);
        return (uint16_t)(sign+((mant+0x1000u)>>13));
    }
    if (exp>=31) return (uint16_t)(sign|0x7c00u);
    return (uint16_t)(sign|((uint32_t)exp<<10)|((mant+0x1000u)>>13));
}
static uint64_t now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC_RAW, &ts)) {
        perror("clock_gettime"); exit(2);
    }
    return (uint64_t)ts.tv_sec*1000000000ull+(uint64_t)ts.tv_nsec;
}
static void *aligned(size_t n) {
    void *p=NULL;
    if (posix_memalign(&p,64,n)) { perror("posix_memalign"); exit(2); }
    memset(p,0,n); return p;
}
int main(int argc,char **argv) {
    if (argc!=6) {
        fprintf(stderr,"usage: %s K ROWS WARMUPS SAMPLES ITERATIONS\n",argv[0]);
        return 2;
    }
    const size_t K=strtoul(argv[1],0,10), rows=strtoul(argv[2],0,10);
    const size_t warm=strtoul(argv[3],0,10), samples=strtoul(argv[4],0,10);
    const size_t iters=strtoul(argv[5],0,10);
    if (!K || K>16384 || K%32 || !rows || rows>512 || !samples || !iters) return 2;
#if BENCH_VNNI
    if (!matmul_init_cpu_features()) {
        fprintf(stderr,"ERROR: AVX-VNNI dispatch unavailable on this CPU\n");
        return 3;
    }
#endif
    float *x=aligned(K*sizeof(float)), *out=aligned(rows*sizeof(float));
    size_t nb=K/32, stride1=K+nb*4, stride2=K+nb*2;
    uint8_t *w1=aligned(rows*stride1), *w2=aligned(rows*stride2);
    for(size_t i=0;i<K;i++) x[i]=((int)(rnd()%2001)-1000)/1000.0f;
    for(size_t r=0;r<rows;r++) {
        for(size_t b=0;b<nb;b++) {
            float scale=0.0005f+(rnd()%1000)/100000.0f;
            for(size_t j=0;j<32;j++) {
                int8_t q=(int8_t)((int)(rnd()%255)-127);
                w1[r*stride1+b*32+j]=(uint8_t)q;
                w2[r*stride2+b*32+j]=(uint8_t)q;
            }
            memcpy(w1+r*stride1+K+b*4,&scale,4);
            uint16_t h=f32_to_f16(scale);
            memcpy(w2+r*stride2+K+b*2,&h,2);
        }
    }
    quantize_x_q8_0(x,K);
    matmul_set_wq4(0);
    printf("variant,K,rows,format,sample,iterations,elapsed_ns,ns_per_row,rows_per_s,checksum\n");
    for(unsigned fmt=0;fmt<2;fmt++) {
        matmul_set_fp16(fmt);
        const void *W=fmt?(const void*)w2:(const void*)w1;
        for(size_t i=0;i<warm;i++) matmul_q8_0_range(W,x,out,K,0,rows);
        for(size_t s=0;s<samples;s++) {
            uint64_t t0=now_ns();
            for(size_t i=0;i<iters;i++) matmul_q8_0_range(W,x,out,K,0,rows);
            uint64_t dt=now_ns()-t0;
            double sum=0;
            for(size_t r=0;r<rows;r++) sum+=(double)out[r]*(double)(r+1);
            printf("%s,%zu,%zu,%s,%zu,%zu,%" PRIu64 ",%.3f,%.3f,%.9g\n",
                   BENCH_VNNI?"avx_vnni":"avx2",K,rows,fmt?"q8_v2_fp16":"q8_v1_fp32",
                   s,iters,dt,(double)dt/(double)(iters*rows),
                   (double)(iters*rows)*1e9/(double)dt,sum);
        }
    }
    free(x); free(out); free(w1); free(w2);
    return 0;
}
