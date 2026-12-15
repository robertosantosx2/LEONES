// SPDX-License-Identifier: Apache-2.0
// Per-operation CUDA event chain for the eager KVarN/QSA path.
// Event objects must be created before graph capture; v1 deliberately does not
// support CUDA Graph capture or implicit reader-lease management.
#pragma once

#include <cuda_runtime_api.h>

namespace leones::kvarn::cuda {

class QsaEventChain {
public:
    QsaEventChain() = default;
    QsaEventChain(const QsaEventChain&) = delete;
    QsaEventChain& operator=(const QsaEventChain&) = delete;
    QsaEventChain(QsaEventChain&&) = delete;
    QsaEventChain& operator=(QsaEventChain&&) = delete;
    ~QsaEventChain();

    // Call once per (layer,tile,generation), before submitting any work.
    cudaError_t initialize();

    // Encoder stream -> host-side pinned canonical publication.
    cudaError_t record_encode_done(cudaStream_t encoder_stream);
    cudaError_t synchronize_encode_done();

    // Call only after the CPU has committed the canonical bytes and generation.
    cudaError_t record_canonical_published(cudaStream_t publication_stream);
    cudaError_t wait_canonical_published(cudaStream_t refill_stream);

    // Refill stream -> page-table update/visibility stream.
    cudaError_t record_refill_done(cudaStream_t refill_stream);
    cudaError_t wait_refill_done(cudaStream_t page_table_stream);
    cudaError_t synchronize_refill_done();

    // Record after the page-table mapping is fully installed and visible.
    cudaError_t record_page_table_visible(cudaStream_t page_table_stream);
    cudaError_t wait_page_table_visible(cudaStream_t attention_stream);

    // Reader lease may be released only after this event has completed.
    cudaError_t record_attention_done(cudaStream_t attention_stream);
    cudaError_t synchronize_attention_done();

    // Synchronizes the latest recorded stage. Required before destroying the
    // chain or releasing any pinned buffer/event-dependent owner.
    cudaError_t drain();
    bool initialized() const noexcept { return initialized_; }

private:
    cudaEvent_t encode_done_ = nullptr;
    cudaEvent_t canonical_published_ = nullptr;
    cudaEvent_t refill_done_ = nullptr;
    cudaEvent_t page_table_visible_ = nullptr;
    cudaEvent_t attention_done_ = nullptr;

    cudaStream_t refill_stream_ = nullptr;
    cudaStream_t page_table_stream_ = nullptr;
    cudaStream_t attention_stream_ = nullptr;

    bool initialized_ = false;
    bool encode_recorded_ = false;
    bool encode_synchronized_ = false;
    bool canonical_recorded_ = false;
    bool canonical_wait_queued_ = false;
    bool refill_recorded_ = false;
    bool refill_wait_queued_ = false;
    bool refill_synchronized_ = false;
    bool page_table_recorded_ = false;
    bool page_table_wait_queued_ = false;
    bool attention_recorded_ = false;
};

} // namespace leones::kvarn::cuda
