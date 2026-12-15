// SPDX-License-Identifier: Apache-2.0
// Couples one pinned canonical generation/reader lease to its CUDA event chain.
// Eager-path adapter only; the store and pinned SessionResources must outlive it.
#pragma once

#include "kvarn_cuda_qsa_event_chain.cuh"
#include "kvarn_qsa_pinned_reader_quiescence.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <utility>
#include <vector>

namespace leones::kvarn::cuda {

class QsaCudaTileRead {
public:
    using Store = leones::kvarn::qsa::pinned::QuiescentCanonicalStore;
    using ReadLease = Store::ReadLease;
    using CanonicalTileView = leones::kvarn::qsa::pinned::CanonicalTileView;
    using CanonicalDeviceTileView = leones::kvarn::qsa::pinned::CanonicalDeviceTileView;

    QsaCudaTileRead() = default;
    QsaCudaTileRead(const QsaCudaTileRead&) = delete;
    QsaCudaTileRead& operator=(const QsaCudaTileRead&) = delete;
    QsaCudaTileRead(QsaCudaTileRead&&) = delete;
    QsaCudaTileRead& operator=(QsaCudaTileRead&&) = delete;

    ~QsaCudaTileRead() {
        // A live lease protects bytes that may still be read by the GPU.
        // Never silently release it from a destructor without an observed drain.
        if (lease_.active() || (initialized_ && !drained_)) std::terminate();
    }

    cudaError_t initialize() {
        if (initialized_) return cudaErrorInvalidResourceHandle;
        const cudaError_t status = events_.initialize();
        if (status == cudaSuccess) initialized_ = true;
        return status;
    }

    cudaError_t record_encode_done(cudaStream_t encoder_stream) {
        if (!initialized_ || drained_) return cudaErrorInvalidResourceHandle;
        return events_.record_encode_done(encoder_stream);
    }

    // Encoder completion is synchronized before the atomic host-side publish+
    // lease operation. The lease then protects canonical bytes through refill
    // and attention, not merely the final attention kernel.
    cudaError_t publish_and_acquire(Store& store, std::size_t layer,
                                    std::size_t tile,
                                    const std::vector<std::uint8_t>& record,
                                    cudaStream_t publication_stream) {
        if (!initialized_ || drained_ || lease_.active())
            return cudaErrorInvalidResourceHandle;
        const cudaError_t encoded = events_.synchronize_encode_done();
        if (encoded != cudaSuccess) return encoded;

        auto published = store.try_publish_and_begin_read(layer, tile, record);
        if (!published) return cudaErrorNotReady;

        view_ = published->view;
        lease_ = std::move(published->lease);
        device_view_ = store.device_read(lease_);
        return events_.record_canonical_published(publication_stream);
    }

    const CanonicalTileView* canonical_view() const noexcept {
        return lease_.active() ? &view_ : nullptr;
    }
    const CanonicalDeviceTileView* canonical_device_view() const noexcept {
        return lease_.active() ? &device_view_ : nullptr;
    }
    std::uint64_t generation() const noexcept {
        return lease_.active() ? lease_.generation() : 0;
    }
    bool lease_active() const noexcept { return lease_.active(); }

    cudaError_t wait_canonical_published(cudaStream_t refill_stream) {
        return events_.wait_canonical_published(refill_stream);
    }
    cudaError_t record_refill_done(cudaStream_t refill_stream) {
        return events_.record_refill_done(refill_stream);
    }
    cudaError_t wait_refill_done(cudaStream_t page_table_stream) {
        return events_.wait_refill_done(page_table_stream);
    }
    cudaError_t synchronize_refill_done() {
        return events_.synchronize_refill_done();
    }
    cudaError_t record_page_table_visible(cudaStream_t page_table_stream) {
        return events_.record_page_table_visible(page_table_stream);
    }
    cudaError_t wait_page_table_visible(cudaStream_t attention_stream) {
        return events_.wait_page_table_visible(attention_stream);
    }
    cudaError_t record_attention_done(cudaStream_t attention_stream) {
        return events_.record_attention_done(attention_stream);
    }

    // Preferred success path: only release after the actual attention event.
    cudaError_t complete_attention() {
        if (!lease_.active()) return cudaErrorInvalidResourceHandle;
        const cudaError_t status = events_.synchronize_attention_done();
        if (status == cudaSuccess) {
            lease_.release();
            drained_ = true;
        }
        return status;
    }

    // Failure/cancellation path. Drains the furthest downstream stream that
    // accepted work before releasing the canonical reader lease.
    cudaError_t drain_and_release() {
        if (!initialized_ || drained_) return cudaErrorInvalidResourceHandle;
        const cudaError_t status = events_.drain();
        if (status == cudaSuccess) {
            lease_.release();
            drained_ = true;
        }
        return status;
    }

private:
    QsaEventChain events_;
    ReadLease lease_;
    CanonicalTileView view_{};
    CanonicalDeviceTileView device_view_{};
    bool initialized_ = false;
    bool drained_ = false;
};

} // namespace leones::kvarn::cuda
