// SPDX-License-Identifier: Apache-2.0
// Deterministic host contract for per-layer asynchronous KVarN/QSA orchestration.
// This models dependency tokens; it does not execute CUDA or prove GPU visibility.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace leones::kvarn::qsa::async_runtime {

enum class Stage : std::uint8_t {
    encoding, encoded, canonical_published, refilling, resident_refilled,
    page_table_visible, attention_reading, attention_done, released, refill_failed, superseded, failed
};

struct OperationKey {
    std::size_t layer = 0;
    std::size_t tile = 0;
    std::uint64_t generation = 0;
    friend bool operator<(const OperationKey& a, const OperationKey& b) noexcept {
        return std::tie(a.layer, a.tile, a.generation) <
               std::tie(b.layer, b.tile, b.generation);
    }
};

class RuntimeCoordinator {
public:
    RuntimeCoordinator() = default;
    RuntimeCoordinator(const RuntimeCoordinator&) = delete;
    RuntimeCoordinator& operator=(const RuntimeCoordinator&) = delete;
    RuntimeCoordinator(RuntimeCoordinator&&) = delete;
    RuntimeCoordinator& operator=(RuntimeCoordinator&&) = delete;

    static constexpr std::size_t kLayers = 10;

    class MaintenanceLease {
    public:
        MaintenanceLease() = default;
        MaintenanceLease(const MaintenanceLease&) = delete;
        MaintenanceLease& operator=(const MaintenanceLease&) = delete;
        MaintenanceLease(MaintenanceLease&& other) noexcept
            : owner_(std::exchange(other.owner_, nullptr)) {}
        MaintenanceLease& operator=(MaintenanceLease&& other) noexcept {
            if (this != &other) { release(); owner_ = std::exchange(other.owner_, nullptr); }
            return *this;
        }
        ~MaintenanceLease() { release(); }
        bool active() const noexcept { return owner_ != nullptr; }
        void release() noexcept {
            if (owner_) { owner_->maintenance_ = false; owner_ = nullptr; }
        }
    private:
        friend class RuntimeCoordinator;
        explicit MaintenanceLease(RuntimeCoordinator* owner) : owner_(owner) {}
        RuntimeCoordinator* owner_ = nullptr;
    };

    OperationKey begin_encode(std::size_t layer, std::size_t tile,
                              std::uint64_t generation) {
        check_layer(layer);
        check_open();
        if (generation == 0) throw std::invalid_argument("generation zero is reserved");
        OperationKey key{layer, tile, generation};
        if (operations_.count(key) != 0)
            throw std::logic_error("duplicate layer/tile/generation operation");
        operations_.emplace(key, Operation{});
        ++inflight_;
        return key;
    }

    void encode_done(const OperationKey& key, bool success = true) {
        auto& op = require(key, Stage::encoding);
        if (!success) { op.stage = Stage::failed; --inflight_; return; }
        op.stage = Stage::encoded;
    }

    // Canonical publication is tile/layer scoped; other layer streams proceed independently.
    void canonical_publish(const OperationKey& key) {
        auto& op = require(key, Stage::encoded);
        const auto tile = std::make_pair(key.layer, key.tile);
        const auto readers = tile_readers_.find(tile);
        if (readers != tile_readers_.end() && readers->second != 0)
            throw std::logic_error("active readers block replacement of this layer/tile");
        for (const auto& entry : operations_) {
            if (entry.first.layer == key.layer && entry.first.tile == key.tile &&
                entry.first.generation != key.generation &&
                entry.second.stage == Stage::refilling)
                throw std::logic_error("an earlier generation is still refilling this layer/tile");
        }
        const auto published = published_generation_.find(tile);
        if (published != published_generation_.end() &&
            key.generation <= published->second)
            throw std::logic_error("canonical generation must increase monotonically");
        published_generation_[tile] = key.generation;
        op.stage = Stage::canonical_published;
    }

    void begin_refill(const OperationKey& key) {
        auto& op = require(key, Stage::canonical_published);
        require_current_generation(key);
        op.stage = Stage::refilling;
    }

    void refill_done(const OperationKey& key, bool success = true) {
        auto& op = require(key, Stage::refilling);
        if (!success) { op.stage = Stage::refill_failed; --inflight_; return; }
        op.stage = Stage::resident_refilled;
    }

    // Retry a failed lane refill from the already-published canonical generation.
    void retry_refill(const OperationKey& key) {
        auto& op = require(key, Stage::refill_failed);
        check_open();
        require_current_generation(key);
        op.stage = Stage::refilling;
        ++inflight_;
    }

    // This is the only transition that makes the candidate page-table mapping readable.
    void page_table_visible(const OperationKey& key) {
        auto& op = require(key, Stage::resident_refilled);
        require_current_generation(key);
        op.stage = Stage::page_table_visible;
    }

    void attention_begin(const OperationKey& key) {
        auto& op = require(key, Stage::page_table_visible);
        require_current_generation(key);
        op.stage = Stage::attention_reading;
        ++readers_;
        ++tile_readers_[{key.layer, key.tile}];
    }

    void attention_done(const OperationKey& key) {
        auto& op = require(key, Stage::attention_reading);
        if (readers_ == 0) throw std::logic_error("reader count underflow");
        const auto it = tile_readers_.find({key.layer, key.tile});
        if (it == tile_readers_.end() || it->second == 0)
            throw std::logic_error("tile reader count underflow");
        if (--it->second == 0) tile_readers_.erase(it);
        --readers_;
        op.stage = Stage::attention_done;
    }

    void release_reader(const OperationKey& key) {
        auto& op = require(key, Stage::attention_done);
        op.stage = Stage::released;
        if (inflight_ == 0) throw std::logic_error("in-flight count underflow");
        --inflight_;
    }

    // Retire work whose canonical generation has been superseded before it acquired a reader.
    void retire_superseded(const OperationKey& key) {
        auto it = operations_.find(key);
        if (it == operations_.end()) throw std::out_of_range("unknown async operation");
        const auto current = published_generation_.find({key.layer, key.tile});
        if (current == published_generation_.end() || current->second == key.generation)
            throw std::logic_error("operation is not superseded");
        const auto stage = it->second.stage;
        if (stage != Stage::canonical_published && stage != Stage::resident_refilled &&
            stage != Stage::page_table_visible && stage != Stage::refill_failed)
            throw std::logic_error("operation stage cannot be retired as superseded");
        if (stage != Stage::refill_failed) {
            if (inflight_ == 0) throw std::logic_error("in-flight count underflow");
            --inflight_;
        }
        it->second.stage = Stage::superseded;
    }

    // A failed producer can be retired only before attention can observe its generation.
    void abort(const OperationKey& key) {
        auto it = operations_.find(key);
        if (it == operations_.end()) throw std::out_of_range("unknown async operation");
        if (it->second.stage != Stage::encoding && it->second.stage != Stage::encoded)
            throw std::logic_error("abort is only safe before canonical publication");
        it->second.stage = Stage::failed;
        if (inflight_ == 0) throw std::logic_error("in-flight count underflow");
        --inflight_;
    }

    MaintenanceLease try_begin_maintenance() {
        if (maintenance_ || inflight_ != 0 || readers_ != 0) return {};
        maintenance_ = true;
        return MaintenanceLease(this);
    }

    std::size_t inflight_operations() const noexcept { return inflight_; }
    std::size_t active_readers() const noexcept { return readers_; }
    bool maintenance_active() const noexcept { return maintenance_; }
    Stage stage(const OperationKey& key) const {
        const auto it = operations_.find(key);
        if (it == operations_.end()) throw std::out_of_range("unknown async operation");
        return it->second.stage;
    }

private:
    struct Operation { Stage stage = Stage::encoding; };
    static void check_layer(std::size_t layer) {
        if (layer >= kLayers) throw std::out_of_range("QSA layer index out of range");
    }
    void check_open() const {
        if (maintenance_) throw std::logic_error("session maintenance blocks new async work");
    }
    void require_current_generation(const OperationKey& key) const {
        const auto it = published_generation_.find({key.layer, key.tile});
        if (it == published_generation_.end() || it->second != key.generation)
            throw std::logic_error("operation generation is stale for this layer/tile");
    }
    Operation& require(const OperationKey& key, Stage expected) {
        check_layer(key.layer);
        auto it = operations_.find(key);
        if (it == operations_.end()) throw std::out_of_range("unknown async operation");
        if (it->second.stage != expected)
            throw std::logic_error("async KVarN/QSA dependency is not satisfied");
        return it->second;
    }

    std::map<OperationKey, Operation> operations_;
    std::map<std::pair<std::size_t, std::size_t>, std::size_t> tile_readers_;
    std::map<std::pair<std::size_t, std::size_t>, std::uint64_t> published_generation_;
    std::size_t inflight_ = 0;
    std::size_t readers_ = 0;
    bool maintenance_ = false;
};

} // namespace leones::kvarn::qsa::async_runtime
