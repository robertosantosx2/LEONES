// SPDX-License-Identifier: Apache-2.0
#include "kvarn_cuda_qsa_event_chain.cuh"

namespace leones::kvarn::cuda {
namespace {
constexpr unsigned kEventFlags = cudaEventDisableTiming;
}

QsaEventChain::~QsaEventChain() {
    // CUDA defers reclamation of in-use event resources, but callers must still
    // drain before destroying the chain and its associated pinned owners.
    if (attention_done_) cudaEventDestroy(attention_done_);
    if (page_table_visible_) cudaEventDestroy(page_table_visible_);
    if (refill_done_) cudaEventDestroy(refill_done_);
    if (canonical_published_) cudaEventDestroy(canonical_published_);
    if (encode_done_) cudaEventDestroy(encode_done_);
}

cudaError_t QsaEventChain::initialize() {
    if (initialized_ || encode_done_ || canonical_published_ || refill_done_ ||
        page_table_visible_ || attention_done_)
        return cudaErrorInvalidResourceHandle;
    cudaError_t status = cudaEventCreateWithFlags(&encode_done_, kEventFlags);
    if (status != cudaSuccess) return status;
    status = cudaEventCreateWithFlags(&canonical_published_, kEventFlags);
    if (status != cudaSuccess) return status;
    status = cudaEventCreateWithFlags(&refill_done_, kEventFlags);
    if (status != cudaSuccess) return status;
    status = cudaEventCreateWithFlags(&page_table_visible_, kEventFlags);
    if (status != cudaSuccess) return status;
    status = cudaEventCreateWithFlags(&attention_done_, kEventFlags);
    if (status != cudaSuccess) return status;
    initialized_ = true;
    return cudaSuccess;
}

cudaError_t QsaEventChain::record_encode_done(cudaStream_t stream) {
    if (!initialized_ || encode_recorded_) return cudaErrorInvalidResourceHandle;
    const cudaError_t status = cudaEventRecord(encode_done_, stream);
    if (status == cudaSuccess) encode_recorded_ = true;
    return status;
}

cudaError_t QsaEventChain::synchronize_encode_done() {
    if (!encode_recorded_) return cudaErrorInvalidResourceHandle;
    const cudaError_t status = cudaEventSynchronize(encode_done_);
    if (status == cudaSuccess) encode_synchronized_ = true;
    return status;
}

cudaError_t QsaEventChain::record_canonical_published(cudaStream_t stream) {
    if (!encode_synchronized_ || canonical_recorded_)
        return cudaErrorNotReady;
    const cudaError_t status = cudaEventRecord(canonical_published_, stream);
    if (status == cudaSuccess) canonical_recorded_ = true;
    return status;
}

cudaError_t QsaEventChain::wait_canonical_published(cudaStream_t stream) {
    if (!canonical_recorded_ || canonical_wait_queued_)
        return cudaErrorNotReady;
    const cudaError_t status = cudaStreamWaitEvent(stream, canonical_published_, 0);
    if (status == cudaSuccess) { canonical_wait_queued_ = true; refill_stream_ = stream; }
    return status;
}

cudaError_t QsaEventChain::record_refill_done(cudaStream_t stream) {
    if (!canonical_wait_queued_ || refill_recorded_ || stream != refill_stream_)
        return cudaErrorNotReady;
    const cudaError_t status = cudaEventRecord(refill_done_, stream);
    if (status == cudaSuccess) refill_recorded_ = true;
    return status;
}

cudaError_t QsaEventChain::wait_refill_done(cudaStream_t stream) {
    if (!refill_recorded_ || refill_wait_queued_)
        return cudaErrorNotReady;
    const cudaError_t status = cudaStreamWaitEvent(stream, refill_done_, 0);
    if (status == cudaSuccess) { refill_wait_queued_ = true; page_table_stream_ = stream; }
    return status;
}

cudaError_t QsaEventChain::synchronize_refill_done() {
    if (!refill_recorded_) return cudaErrorInvalidResourceHandle;
    const cudaError_t status = cudaEventSynchronize(refill_done_);
    if (status == cudaSuccess) refill_synchronized_ = true;
    return status;
}

cudaError_t QsaEventChain::record_page_table_visible(cudaStream_t stream) {
    if ((!refill_wait_queued_ && !refill_synchronized_) || page_table_recorded_ ||
        (refill_wait_queued_ && stream != page_table_stream_))
        return cudaErrorNotReady;
    const cudaError_t status = cudaEventRecord(page_table_visible_, stream);
    if (status == cudaSuccess) page_table_recorded_ = true;
    return status;
}

cudaError_t QsaEventChain::wait_page_table_visible(cudaStream_t stream) {
    if (!page_table_recorded_ || page_table_wait_queued_)
        return cudaErrorNotReady;
    const cudaError_t status = cudaStreamWaitEvent(stream, page_table_visible_, 0);
    if (status == cudaSuccess) { page_table_wait_queued_ = true; attention_stream_ = stream; }
    return status;
}

cudaError_t QsaEventChain::record_attention_done(cudaStream_t stream) {
    if (!page_table_wait_queued_ || attention_recorded_ || stream != attention_stream_)
        return cudaErrorNotReady;
    const cudaError_t status = cudaEventRecord(attention_done_, stream);
    if (status == cudaSuccess) attention_recorded_ = true;
    return status;
}

cudaError_t QsaEventChain::synchronize_attention_done() {
    if (!attention_recorded_) return cudaErrorInvalidResourceHandle;
    return cudaEventSynchronize(attention_done_);
}

cudaError_t QsaEventChain::drain() {
    if (!initialized_) return cudaErrorInvalidResourceHandle;
    // Prefer the furthest downstream stream that has already accepted a wait.
    // This also drains work submitted after that wait if recording its completion
    // event failed or cancellation arrived between launch and event record.
    if (attention_recorded_) return cudaEventSynchronize(attention_done_);
    if (page_table_wait_queued_) return cudaStreamSynchronize(attention_stream_);
    if (page_table_recorded_) return cudaEventSynchronize(page_table_visible_);
    if (refill_wait_queued_) return cudaStreamSynchronize(page_table_stream_);
    if (refill_recorded_) return cudaEventSynchronize(refill_done_);
    if (canonical_wait_queued_) return cudaStreamSynchronize(refill_stream_);
    if (canonical_recorded_) return cudaEventSynchronize(canonical_published_);
    if (encode_recorded_) return cudaEventSynchronize(encode_done_);
    return cudaSuccess;
}

} // namespace leones::kvarn::cuda
