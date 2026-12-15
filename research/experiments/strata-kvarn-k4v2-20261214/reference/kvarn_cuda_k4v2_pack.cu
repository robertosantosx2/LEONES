// SPDX-License-Identifier: Apache-2.0
// Standalone CUDA K4V2 row-wise RTN packer.
// Inputs are the upstream Sinkhorn-balanced K[D,G]/V[G,D] matrices and
// their FP32 column/row factors. This stage deliberately does not implement
// FWHT or Sinkhorn; it packs their outputs into the canonical aligned record.
#include <cuda_fp16.h>
#include <cuda_runtime.h>
#include <cstddef>
#include <cstdint>
#include <cmath>

namespace leones::kvarn::cuda {

constexpr unsigned kD = 256;
constexpr unsigned kG = 128;
constexpr std::size_t kRecordBytes = 32768;

struct K4V2PackLayout {
    std::size_t k_packed = 0;
    std::size_t k_s_col = 16384;
    std::size_t k_zp = 16896;
    std::size_t k_s_row = 17408;
    std::size_t v_packed = 17664;
    std::size_t v_s_col = 25856;
    std::size_t v_s_row = 26368;
    std::size_t v_zp = 26624;
    std::size_t record_bytes = kRecordBytes;
};

__device__ __forceinline__ unsigned quantize_rtn(float x, float lo,
                                                  float scale, unsigned max_code) {
    const float normalized = fmaxf(0.0f, (x - lo) / scale);
    const unsigned q = __float2uint_rn(normalized);
    return q > max_code ? max_code : q;
}

__global__ void pack_k_rows(const float* __restrict__ balanced,
                            const float* __restrict__ s_col,
                            const float* __restrict__ s_row,
                            std::uint8_t* __restrict__ record,
                            K4V2PackLayout layout) {
    const unsigned row = blockIdx.x;
    if (row >= kD) return;
    __shared__ float mins[128];
    __shared__ float maxs[128];
    float lo = CUDART_INF_F, hi = -CUDART_INF_F;
    for (unsigned c = threadIdx.x; c < kG; c += blockDim.x) {
        const float x = balanced[static_cast<std::size_t>(row) * kG + c];
        lo = fminf(lo, x);
        hi = fmaxf(hi, x);
    }
    mins[threadIdx.x] = lo;
    maxs[threadIdx.x] = hi;
    __syncthreads();
    for (unsigned stride = blockDim.x / 2; stride; stride >>= 1) {
        if (threadIdx.x < stride) {
            mins[threadIdx.x] = fminf(mins[threadIdx.x], mins[threadIdx.x + stride]);
            maxs[threadIdx.x] = fmaxf(maxs[threadIdx.x], maxs[threadIdx.x + stride]);
        }
        __syncthreads();
    }
    lo = mins[0];
    hi = maxs[0];
    const float scale = fmaxf((hi - lo) / 15.0f, 1.0e-10f);
    if (threadIdx.x == 0) {
        reinterpret_cast<half*>(record + layout.k_s_col)[row] =
            __float2half_rn(s_row[row] * scale);
        reinterpret_cast<half*>(record + layout.k_zp)[row] =
            __float2half_rn(s_row[row] * lo);
    }
    for (unsigned byte = threadIdx.x; byte < kG / 2; byte += blockDim.x) {
        const unsigned t0 = byte * 2;
        const unsigned q0 = quantize_rtn(
            balanced[static_cast<std::size_t>(row) * kG + t0], lo, scale, 15);
        const unsigned q1 = quantize_rtn(
            balanced[static_cast<std::size_t>(row) * kG + t0 + 1], lo, scale, 15);
        record[layout.k_packed + static_cast<std::size_t>(row) * (kG / 2) + byte] =
            static_cast<std::uint8_t>(q0 | (q1 << 4));
    }
    if (row == 0) {
        for (unsigned t = threadIdx.x; t < kG; t += blockDim.x)
            reinterpret_cast<half*>(record + layout.k_s_row)[t] =
                __float2half_rn(s_col[t]);
    }
}

__global__ void pack_v_rows(const float* __restrict__ balanced,
                            const float* __restrict__ s_col,
                            const float* __restrict__ s_row,
                            std::uint8_t* __restrict__ record,
                            K4V2PackLayout layout) {
    const unsigned row = blockIdx.x;
    if (row >= kG) return;
    __shared__ float mins[128];
    __shared__ float maxs[128];
    float lo = CUDART_INF_F, hi = -CUDART_INF_F;
    for (unsigned c = threadIdx.x; c < kD; c += blockDim.x) {
        const float x = balanced[static_cast<std::size_t>(row) * kD + c];
        lo = fminf(lo, x);
        hi = fmaxf(hi, x);
    }
    mins[threadIdx.x] = lo;
    maxs[threadIdx.x] = hi;
    __syncthreads();
    for (unsigned stride = blockDim.x / 2; stride; stride >>= 1) {
        if (threadIdx.x < stride) {
            mins[threadIdx.x] = fminf(mins[threadIdx.x], mins[threadIdx.x + stride]);
            maxs[threadIdx.x] = fmaxf(maxs[threadIdx.x], maxs[threadIdx.x + stride]);
        }
        __syncthreads();
    }
    lo = mins[0];
    hi = maxs[0];
    const float scale = fmaxf((hi - lo) / 3.0f, 1.0e-10f);
    if (threadIdx.x == 0) {
        reinterpret_cast<half*>(record + layout.v_s_row)[row] =
            __float2half_rn(s_row[row] * scale);
        reinterpret_cast<half*>(record + layout.v_zp)[row] =
            __float2half_rn(s_row[row] * lo);
    }
    for (unsigned byte = threadIdx.x; byte < kD / 4; byte += blockDim.x) {
        const unsigned d0 = byte * 4;
        unsigned packed = 0;
        #pragma unroll
        for (unsigned i = 0; i < 4; ++i) {
            const unsigned q = quantize_rtn(
                balanced[static_cast<std::size_t>(row) * kD + d0 + i],
                lo, scale, 3);
            packed |= q << (i * 2);
        }
        record[layout.v_packed + static_cast<std::size_t>(row) * (kD / 4) + byte] =
            static_cast<std::uint8_t>(packed);
    }
    if (row == 0) {
        for (unsigned d = threadIdx.x; d < kD; d += blockDim.x)
            reinterpret_cast<half*>(record + layout.v_s_col)[d] =
                __float2half_rn(s_col[d]);
    }
}

cudaError_t launch_pack_k4v2_tile(
    const float* k_balanced, const float* k_s_col, const float* k_s_row,
    const float* v_balanced, const float* v_s_col, const float* v_s_row,
    std::uint8_t* record, K4V2PackLayout layout, cudaStream_t stream) {
    if (!k_balanced || !k_s_col || !k_s_row || !v_balanced || !v_s_col ||
        !v_s_row || !record || layout.record_bytes != kRecordBytes ||
        layout.k_packed != 0 || layout.k_s_col != 16384 ||
        layout.k_zp != 16896 || layout.k_s_row != 17408 ||
        layout.v_packed != 17664 || layout.v_s_col != 25856 ||
        layout.v_s_row != 26368 || layout.v_zp != 26624)
        return cudaErrorInvalidValue;

    cudaError_t status = cudaMemsetAsync(record, 0, layout.record_bytes, stream);
    if (status != cudaSuccess) return status;
    pack_k_rows<<<kD, 128, 0, stream>>>(k_balanced, k_s_col, k_s_row, record, layout);
    status = cudaGetLastError();
    if (status != cudaSuccess) return status;
    pack_v_rows<<<kG, 128, 0, stream>>>(v_balanced, v_s_col, v_s_row, record, layout);
    return cudaGetLastError();
}

} // namespace leones::kvarn::cuda
