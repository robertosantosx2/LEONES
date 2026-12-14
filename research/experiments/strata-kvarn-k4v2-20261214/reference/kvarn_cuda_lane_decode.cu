// SPDX-License-Identifier: Apache-2.0
// Standalone CUDA selected-lane K4V2 decoder for four-token QSA pages.
// Input records are canonical per-head KVarN aligned records; outputs are FP16.
#include <cuda_fp16.h>
#include <cuda_runtime.h>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace leones::kvarn::cuda {

struct K4V2RecordLayout {
    std::size_t k_packed;
    std::size_t k_s_col;
    std::size_t k_zp;
    std::size_t k_s_row;
    std::size_t v_packed;
    std::size_t v_s_col;
    std::size_t v_s_row;
    std::size_t v_zp;
    std::size_t record_bytes;
};

__device__ __forceinline__ float load_half(const std::uint8_t* p,
                                            std::size_t offset) {
    const auto* h = reinterpret_cast<const half*>(p + offset);
    return __half2float(*h);
}

__global__ void decode_k4v2_qsa_lane_kernel(
    const std::uint8_t* __restrict__ records,
    std::size_t record_stride,
    K4V2RecordLayout layout,
    half* __restrict__ out_k,
    half* __restrict__ out_v,
    unsigned head_dim,
    unsigned group_tokens,
    unsigned kv_heads,
    unsigned page_offset,
    unsigned page_tokens) {
    const unsigned head = blockIdx.y;
    const std::size_t element =
        static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    const std::size_t page_elements =
        static_cast<std::size_t>(page_tokens) * head_dim;
    if (head >= kv_heads || element >= page_elements) return;

    const unsigned token = page_offset + static_cast<unsigned>(element / head_dim);
    const unsigned channel = static_cast<unsigned>(element % head_dim);
    if (token >= group_tokens) return;

    const std::uint8_t* record = records + static_cast<std::size_t>(head) * record_stride;
    const std::size_t k_index =
        layout.k_packed + static_cast<std::size_t>(channel) * (group_tokens / 2) + token / 2;
    const unsigned k_byte = record[k_index];
    const unsigned k_code = (token & 1U) ? (k_byte >> 4U) : (k_byte & 0x0fU);
    const float k_scale = load_half(record, layout.k_s_col + channel * 2U);
    const float k_zero = load_half(record, layout.k_zp + channel * 2U);
    const float k_row = load_half(record, layout.k_s_row + token * 2U);
    const float k_value = (static_cast<float>(k_code) * k_scale + k_zero) * k_row;

    const std::size_t v_index =
        layout.v_packed + static_cast<std::size_t>(token) * (head_dim / 4) + channel / 4;
    const unsigned v_code = (record[v_index] >> ((channel & 3U) * 2U)) & 0x03U;
    const float v_row = load_half(record, layout.v_s_row + token * 2U);
    const float v_zero = load_half(record, layout.v_zp + token * 2U);
    const float v_scale = load_half(record, layout.v_s_col + channel * 2U);
    const float v_value = (static_cast<float>(v_code) * v_row + v_zero) * v_scale;

    const std::size_t output =
        static_cast<std::size_t>(head) * page_elements + element;
    out_k[output] = __float2half_rn(k_value);
    out_v[output] = __float2half_rn(v_value);
}

// Host launch helper. Geometry is deliberately constrained to the audited
// K4V2/G128, D%4==0, one-to-four-token QSA page contract.
cudaError_t launch_decode_k4v2_qsa_lane(
    const std::uint8_t* records, std::size_t record_stride,
    K4V2RecordLayout layout, half* out_k, half* out_v,
    unsigned head_dim, unsigned group_tokens, unsigned kv_heads,
    unsigned page_offset, unsigned page_tokens, cudaStream_t stream) {
    if (!records || !out_k || !out_v || head_dim != 256 ||
        group_tokens != 128 || kv_heads == 0 || page_tokens == 0 ||
        page_tokens > 4 || page_offset > group_tokens ||
        page_tokens > group_tokens - page_offset ||
        layout.record_bytes == 0 || record_stride < layout.record_bytes)
        return cudaErrorInvalidValue;

    const auto fits = [&layout](std::size_t offset, std::size_t bytes) {
        return offset <= layout.record_bytes &&
               bytes <= layout.record_bytes - offset;
    };
    constexpr std::size_t d = 256;
    constexpr std::size_t g = 128;
    constexpr std::size_t half = sizeof(std::uint16_t);
    if (!fits(layout.k_packed, d * (g / 2)) ||
        !fits(layout.k_s_col, d * half) ||
        !fits(layout.k_zp, d * half) ||
        !fits(layout.k_s_row, g * half) ||
        !fits(layout.v_packed, g * (d / 4)) ||
        !fits(layout.v_s_col, d * half) ||
        !fits(layout.v_s_row, g * half) ||
        !fits(layout.v_zp, g * half))
        return cudaErrorInvalidValue;

    const std::size_t elements = static_cast<std::size_t>(head_dim) * page_tokens;
    constexpr unsigned threads = 256;
    const dim3 blocks(static_cast<unsigned>((elements + threads - 1) / threads), kv_heads);
    decode_k4v2_qsa_lane_kernel<<<blocks, threads, 0, stream>>>(
        records, record_stride, layout, out_k, out_v, head_dim,
        group_tokens, kv_heads, page_offset, page_tokens);
    return cudaGetLastError();
}

} // namespace leones::kvarn::cuda
