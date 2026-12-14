// SPDX-License-Identifier: Apache-2.0
// Standalone CUDA normalized 256-point Sylvester FWHT primitive.
// This is a parity-gate kernel, not yet wired into Strata's attention path.
#include <cuda_fp16.h>
#include <cuda_runtime.h>
#include <cstddef>

namespace leones::kvarn::cuda {

constexpr unsigned kFwhtWidth = 256;

// One block transforms one contiguous 256-element vector. The butterfly order
// is the iterative Sylvester order; normalization is applied once at the end.
__global__ void fwht256_normalized_f16(const half* input, half* output,
                                       std::size_t vector_count) {
    const std::size_t vector = static_cast<std::size_t>(blockIdx.x);
    if (vector >= vector_count || threadIdx.x >= kFwhtWidth) return;

    __shared__ float values[kFwhtWidth];
    const unsigned lane = threadIdx.x;
    values[lane] = __half2float(input[vector * kFwhtWidth + lane]);
    __syncthreads();

    for (unsigned span = 1; span < kFwhtWidth; span <<= 1) {
        const unsigned group = lane / (span << 1);
        const unsigned offset = lane % span;
        const unsigned left = group * (span << 1) + offset;
        const unsigned right = left + span;
        const float a = values[left];
        const float b = values[right];
        __syncthreads();
        values[left] = a + b;
        values[right] = a - b;
        __syncthreads();
    }

    output[vector * kFwhtWidth + lane] = __float2half_rn(values[lane] * 0.0625f);
}

} // namespace leones::kvarn::cuda
