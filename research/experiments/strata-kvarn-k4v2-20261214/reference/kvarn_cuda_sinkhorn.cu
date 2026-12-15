// SPDX-License-Identifier: Apache-2.0
// Fixed-profile CUDA log-domain variance normalization, D=256/G=128.
// Deliberately favors deterministic, auditable reductions over throughput.
#include <cuda_runtime.h>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace leones::kvarn::cuda {
constexpr int kRows = 256;
constexpr int kCols = 128;
constexpr float kStdMin = 1.0e-3f;
constexpr float kStdMax = 1.0e3f;
constexpr float kLogMin = -0.3f;
constexpr float kLogMax = 10.0f;

struct SinkhornWorkspace {
    float *cur, *log_col, *log_row, *best_col, *best_row;
    float *col_std, *row_std, *best_imbalance;
};

__device__ float sample_std_serial(const float* x, int begin, int stride, int n) {
    float mean = 0.0f, m2 = 0.0f;
    for (int i = 0; i < n; ++i) {
        const float value = x[begin + i * stride];
        const float delta = value - mean;
        mean += delta / static_cast<float>(i + 1);
        const float delta2 = value - mean;
        m2 += delta * delta2;
    }
    return sqrtf(fmaxf(0.0f, m2 / static_cast<float>(n - 1)));
}
__global__ void initialize(const float* input, float* cur, float* lc, float* lr,
                           float* bc, float* br, float* best_imb) {
    const int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i < kRows * kCols) cur[i] = input[i];
    if (i < kCols) { lc[i] = 0.0f; bc[i] = 1.0f; }
    if (i < kRows) { lr[i] = 0.0f; br[i] = 1.0f; }
    if (i == 0) *best_imb = CUDART_INF_F;
}
__global__ void column_std(const float* cur, float* out) {
    const int c = blockIdx.x * blockDim.x + threadIdx.x;
    if (c < kCols) out[c] = sample_std_serial(cur, c, kCols, kRows);
}
__global__ void row_std(const float* cur, float* out) {
    const int r = blockIdx.x * blockDim.x + threadIdx.x;
    if (r < kRows) out[r] = sample_std_serial(cur, r * kCols, 1, kCols);
}
__global__ void update_column_logs(const float* stds, float* logs) {
    const int c = blockIdx.x * blockDim.x + threadIdx.x;
    if (c < kCols) {
        const float s = fminf(kStdMax, fmaxf(kStdMin, stds[c]));
        logs[c] = fminf(kLogMax, fmaxf(kLogMin, logs[c] + logf(s)));
    }
}
__global__ void update_row_logs(const float* stds, float* logs) {
    const int r = blockIdx.x * blockDim.x + threadIdx.x;
    if (r < kRows) {
        const float s = fminf(kStdMax, fmaxf(kStdMin, stds[r]));
        logs[r] = fminf(kLogMax, fmaxf(kLogMin, logs[r] + logf(s)));
    }
}
__global__ void recompute(const float* input, const float* lc, const float* lr,
                          float* cur) {
    const int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i < kRows * kCols) {
        const int r = i / kCols, c = i % kCols;
        cur[i] = input[i] / expf(lc[c]) / expf(lr[r]);
    }
}
__global__ void choose_best(const float* cs, const float* rs,
                            const float* lc, const float* lr,
                            float* bc, float* br, float* best_imb) {
    if (blockIdx.x || threadIdx.x) return;
    float cmin = CUDART_INF_F, cmax = 0.0f;
    float rmin = CUDART_INF_F, rmax = 0.0f;
    for (int c=0;c<kCols;++c) { cmin=fminf(cmin,cs[c]); cmax=fmaxf(cmax,cs[c]); }
    for (int r=0;r<kRows;++r) { rmin=fminf(rmin,rs[r]); rmax=fmaxf(rmax,rs[r]); }
    const float imb = cmax/fmaxf(cmin,1.0e-8f) + rmax/fmaxf(rmin,1.0e-8f);
    if (imb <= *best_imb) {
        *best_imb = imb;
        for (int c=0;c<kCols;++c) bc[c]=expf(lc[c]);
        for (int r=0;r<kRows;++r) br[r]=expf(lr[r]);
    }
}
__global__ void finalize_balanced(const float* input, const float* bc,
                                  const float* br, float* balanced) {
    const int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i < kRows*kCols) {
        const int r=i/kCols, c=i%kCols;
        balanced[i] = input[i] / bc[c] / br[r];
    }
}
cudaError_t launch_kvarn_sinkhorn_256x128(const float* input, float* balanced,
    float* s_col, float* s_row, SinkhornWorkspace w, unsigned iterations,
    cudaStream_t stream) {
    if (!input || !balanced || !s_col || !s_row || !w.cur || !w.log_col ||
        !w.log_row || !w.best_col || !w.best_row || !w.col_std ||
        !w.row_std || !w.best_imbalance || iterations > 128)
        return cudaErrorInvalidValue;
    constexpr int vec = 128;
    initialize<<<(kRows*kCols+vec-1)/vec,vec,0,stream>>>(
        input,w.cur,w.log_col,w.log_row,w.best_col,w.best_row,w.best_imbalance);
    cudaError_t e=cudaGetLastError(); if(e!=cudaSuccess)return e;
    column_std<<<1,vec,0,stream>>>(w.cur,w.col_std);
    e=cudaGetLastError(); if(e!=cudaSuccess)return e;
    row_std<<<2,vec,0,stream>>>(w.cur,w.row_std);
    e=cudaGetLastError(); if(e!=cudaSuccess)return e;
    choose_best<<<1,1,0,stream>>>(w.col_std,w.row_std,w.log_col,w.log_row,
        w.best_col,w.best_row,w.best_imbalance);
    e=cudaGetLastError(); if(e!=cudaSuccess)return e;
    for(unsigned it=0;it<iterations;++it) {
        column_std<<<1,vec,0,stream>>>(w.cur,w.col_std);
        update_column_logs<<<1,vec,0,stream>>>(w.col_std,w.log_col);
        recompute<<<(kRows*kCols+vec-1)/vec,vec,0,stream>>>(
            input,w.log_col,w.log_row,w.cur);
        row_std<<<2,vec,0,stream>>>(w.cur,w.row_std);
        update_row_logs<<<2,vec,0,stream>>>(w.row_std,w.log_row);
        recompute<<<(kRows*kCols+vec-1)/vec,vec,0,stream>>>(
            input,w.log_col,w.log_row,w.cur);
        column_std<<<1,vec,0,stream>>>(w.cur,w.col_std);
        row_std<<<2,vec,0,stream>>>(w.cur,w.row_std);
        choose_best<<<1,1,0,stream>>>(w.col_std,w.row_std,w.log_col,w.log_row,
            w.best_col,w.best_row,w.best_imbalance);
        e=cudaGetLastError(); if(e!=cudaSuccess)return e;
    }
    finalize_balanced<<<(kRows*kCols+vec-1)/vec,vec,0,stream>>>(
        input,w.best_col,w.best_row,balanced);
    e=cudaGetLastError(); if(e!=cudaSuccess)return e;
    // K uses [D,G]: s_col has G entries and s_row has D entries.
    // V uses [G,D]: caller swaps the semantic output pointers.
    // This generic routine always returns axis-1 then axis-0 scales.
    // Output buffers are sized to max(D,G); only the first C/R entries are written.
    cudaMemcpyAsync(s_col,w.best_col,kCols*sizeof(float),cudaMemcpyDeviceToDevice,stream);
    return cudaMemcpyAsync(s_row,w.best_row,kRows*sizeof(float),cudaMemcpyDeviceToDevice,stream);
}
} // namespace leones::kvarn::cuda
