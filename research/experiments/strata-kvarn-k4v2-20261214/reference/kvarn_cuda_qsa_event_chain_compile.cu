// SPDX-License-Identifier: Apache-2.0
// Compile/link smoke only. Running this executable requires a CUDA device.
#include "kvarn_cuda_qsa_event_chain.cuh"

int main() {
    leones::kvarn::cuda::QsaEventChain chain;
    return chain.initialized() ? 1 : 0;
}
