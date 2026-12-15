// SPDX-License-Identifier: Apache-2.0
// Compile/link smoke only. Running this executable requires a CUDA device.
#include "kvarn_cuda_qsa_event_chain.cuh"

#include <type_traits>

static_assert(std::is_default_constructible<leones::kvarn::cuda::QsaEventChain>::value,
              "event chain must be constructible");
static_assert(!std::is_copy_constructible<leones::kvarn::cuda::QsaEventChain>::value,
              "event chain owns unique CUDA event handles");
static_assert(!std::is_move_constructible<leones::kvarn::cuda::QsaEventChain>::value,
              "event chain address and event ownership remain stable");

int main() {
    leones::kvarn::cuda::QsaEventChain chain;
    return chain.initialized() ? 1 : 0;
}
