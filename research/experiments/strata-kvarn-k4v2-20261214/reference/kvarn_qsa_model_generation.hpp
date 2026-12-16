// SPDX-License-Identifier: Apache-2.0
// Host-only model of the asynchronous model-level KVarN generation barrier.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace leones::kvarn::qsa::generation {

template <std::size_t Layers>
class ModelGenerationCommit {
    static_assert(Layers > 0, "a model generation requires at least one QSA layer");

public:
    enum class State { idle, preparing, committed, aborted };

    void begin(std::uint64_t candidate_generation) {
        if (state_ == State::preparing)
            throw std::logic_error("a model generation transaction is already active");
        if (active_generation_ == std::numeric_limits<std::uint64_t>::max() ||
            candidate_generation != active_generation_ + 1)
            throw std::invalid_argument("candidate generation must immediately follow active generation");
        layers_ = {};
        candidate_generation_ = candidate_generation;
        failed_ = false;
        state_ = State::preparing;
    }

    void mark_submitted(std::size_t layer) {
        require_preparing();
        auto& item = at(layer);
        if (item.submitted) throw std::logic_error("layer operation submitted twice");
        item.submitted = true;
    }

    void mark_prepared(std::size_t layer) {
        require_preparing();
        auto& item = at(layer);
        if (!item.submitted || item.failed)
            throw std::logic_error("only a healthy submitted layer can become prepared");
        item.prepared = true;
    }

    void mark_completed(std::size_t layer) {
        require_preparing();
        auto& item = at(layer);
        if (!item.prepared || item.failed)
            throw std::logic_error("layer completion requires successful preparation");
        item.completed = true;
    }

    void mark_failed(std::size_t layer) {
        require_preparing();
        auto& item = at(layer);
        if (!item.submitted || item.completed)
            throw std::logic_error("failure must identify an in-flight submitted layer");
        item.failed = true;
        failed_ = true;
    }

    // Completion/drain is a separate fact from failure or preparation.
    // The caller must report every submitted CUDA operation as drained before
    // candidate buffers can be reclaimed after an aborted transaction.
    void mark_drained(std::size_t layer) {
        require_preparing();
        auto& item = at(layer);
        if (!item.submitted) throw std::logic_error("cannot drain a layer that was not submitted");
        item.drained = true;
    }

    void commit() {
        require_preparing();
        if (failed_) throw std::logic_error("failed candidate generation cannot commit");
        for (const auto& item : layers_) {
            if (!item.submitted || !item.prepared || !item.completed)
                throw std::logic_error("model generation commit requires every QSA layer to complete");
        }
        active_generation_ = candidate_generation_;
        candidate_generation_ = 0;
        state_ = State::committed;
    }

    void abort_after_drain() {
        require_preparing();
        for (const auto& item : layers_) {
            if (item.submitted && !item.drained)
                throw std::logic_error("candidate generation cannot retire before every submitted layer drains");
        }
        candidate_generation_ = 0;
        state_ = State::aborted;
    }

    std::uint64_t active_generation() const noexcept { return active_generation_; }
    std::uint64_t candidate_generation() const noexcept { return candidate_generation_; }
    State state() const noexcept { return state_; }
    bool visible(std::uint64_t generation) const noexcept {
        return generation != 0 && generation <= active_generation_;
    }
    bool candidate_visible() const noexcept {
        return candidate_generation_ != 0 && visible(candidate_generation_);
    }
    bool layer_drained(std::size_t layer) const { return at(layer).drained; }

private:
    struct LayerState {
        bool submitted = false;
        bool prepared = false;
        bool completed = false;
        bool failed = false;
        bool drained = false;
    };

    void require_preparing() const {
        if (state_ != State::preparing)
            throw std::logic_error("no active model generation transaction");
    }

    LayerState& at(std::size_t layer) {
        if (layer >= Layers) throw std::out_of_range("QSA layer outside model geometry");
        return layers_[layer];
    }
    const LayerState& at(std::size_t layer) const {
        if (layer >= Layers) throw std::out_of_range("QSA layer outside model geometry");
        return layers_[layer];
    }

    std::array<LayerState, Layers> layers_{};
    std::uint64_t active_generation_ = 0;
    std::uint64_t candidate_generation_ = 0;
    State state_ = State::idle;
    bool failed_ = false;
};

} // namespace leones::kvarn::qsa::generation
