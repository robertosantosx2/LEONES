// SPDX-License-Identifier: Apache-2.0
// Host-only ownership/failure model for mapped-pinned KVarN canonical resources.
#pragma once

#include "kvarn_qsa_canonical_store.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace leones::kvarn::qsa::pinned {

enum class Backing { cuda_host_alloc, mmap_registered };
enum class Preference { host_alloc_first, register_first, host_alloc_only };

struct BackendOps {
    // The CUDA-facing operations are injected. This header never calls CUDA.
    std::function<void*(std::size_t)> cuda_host_alloc_mapped;
    std::function<void(void*)> cuda_free_host;
    std::function<void*(std::size_t)> anonymous_map;
    std::function<bool(void*, std::size_t)> cuda_host_register_mapped;
    std::function<void(void*, std::size_t)> cuda_host_unregister;
    std::function<void(void*, std::size_t)> anonymous_unmap;
    std::function<void*(void*)> cuda_host_get_device_pointer;
};

struct Allocation {
    void* cpu = nullptr;
    void* device = nullptr;
    std::size_t bytes = 0;
    Backing backing = Backing::cuda_host_alloc;
};

inline bool can_cuda_host_alloc(const BackendOps& ops) {
    return static_cast<bool>(ops.cuda_host_alloc_mapped) &&
           static_cast<bool>(ops.cuda_free_host) &&
           static_cast<bool>(ops.cuda_host_get_device_pointer);
}
inline bool can_registered_mapping(const BackendOps& ops) {
    return static_cast<bool>(ops.anonymous_map) &&
           static_cast<bool>(ops.cuda_host_register_mapped) &&
           static_cast<bool>(ops.cuda_host_unregister) &&
           static_cast<bool>(ops.anonymous_unmap) &&
           static_cast<bool>(ops.cuda_host_get_device_pointer);
}

inline std::optional<Allocation> try_cuda_host_alloc(BackendOps& ops,
                                                      std::size_t bytes) {
    void* cpu = ops.cuda_host_alloc_mapped(bytes);
    if (!cpu) return std::nullopt;
    void* device = ops.cuda_host_get_device_pointer(cpu);
    if (!device) {
        ops.cuda_free_host(cpu);
        return std::nullopt;
    }
    return Allocation{cpu, device, bytes, Backing::cuda_host_alloc};
}

inline std::optional<Allocation> try_registered_mapping(BackendOps& ops,
                                                         std::size_t bytes) {
    void* cpu = ops.anonymous_map(bytes);
    if (!cpu) return std::nullopt;
    if (!ops.cuda_host_register_mapped(cpu, bytes)) {
        ops.anonymous_unmap(cpu, bytes);
        return std::nullopt;
    }
    void* device = ops.cuda_host_get_device_pointer(cpu);
    if (!device) {
        ops.cuda_host_unregister(cpu, bytes);
        ops.anonymous_unmap(cpu, bytes);
        return std::nullopt;
    }
    return Allocation{cpu, device, bytes, Backing::mmap_registered};
}

inline std::optional<Allocation> allocate_mapped(BackendOps& ops,
                                                  std::size_t bytes,
                                                  Preference preference) {
    if (!bytes) return std::nullopt;
    if (preference == Preference::host_alloc_only)
        return can_cuda_host_alloc(ops) ? try_cuda_host_alloc(ops, bytes) : std::nullopt;
    if (preference == Preference::register_first) {
        if (can_registered_mapping(ops))
            if (auto allocation = try_registered_mapping(ops, bytes)) return allocation;
        if (can_cuda_host_alloc(ops)) return try_cuda_host_alloc(ops, bytes);
        return std::nullopt;
    }
    if (can_cuda_host_alloc(ops))
        if (auto allocation = try_cuda_host_alloc(ops, bytes)) return allocation;
    if (can_registered_mapping(ops)) return try_registered_mapping(ops, bytes);
    return std::nullopt;
}

class PinnedRegion {
public:
    PinnedRegion() = default;
    PinnedRegion(const PinnedRegion&) = delete;
    PinnedRegion& operator=(const PinnedRegion&) = delete;
    PinnedRegion(PinnedRegion&& other) noexcept
        : ops_(std::move(other.ops_)), allocation_(std::exchange(other.allocation_, Allocation{})) {}
    PinnedRegion& operator=(PinnedRegion&& other) noexcept {
        if (this != &other) {
            reset();
            ops_ = std::move(other.ops_);
            allocation_ = std::exchange(other.allocation_, Allocation{});
        }
        return *this;
    }
    ~PinnedRegion() { reset(); }

    static std::optional<PinnedRegion> create(std::shared_ptr<BackendOps> ops,
                                               std::size_t bytes,
                                               Preference preference) {
        if (!ops) return std::nullopt;
        auto allocation = allocate_mapped(*ops, bytes, preference);
        if (!allocation) return std::nullopt;
        PinnedRegion out;
        out.ops_ = std::move(ops);
        out.allocation_ = *allocation;
        return out;
    }

    void reset() noexcept {
        if (!allocation_.cpu || !ops_) {
            allocation_ = {};
            ops_.reset();
            return;
        }
        if (allocation_.backing == Backing::cuda_host_alloc) {
            ops_->cuda_free_host(allocation_.cpu);
        } else {
            ops_->cuda_host_unregister(allocation_.cpu, allocation_.bytes);
            ops_->anonymous_unmap(allocation_.cpu, allocation_.bytes);
        }
        allocation_ = {};
        ops_.reset();
    }

    explicit operator bool() const noexcept { return allocation_.cpu != nullptr; }
    void* cpu() const noexcept { return allocation_.cpu; }
    void* device() const noexcept { return allocation_.device; }
    std::size_t bytes() const noexcept { return allocation_.bytes; }
    Backing backing() const noexcept { return allocation_.backing; }

private:
    std::shared_ptr<BackendOps> ops_;
    Allocation allocation_{};
};

struct LayerResources {
    // Mirrors QsaState's one mapped host allocation per QSA layer. The
    // canonical KVarN payload is partitioned by stable offsets inside it.
    PinnedRegion allocation;
    std::size_t sink_offset = 0, sink_bytes = 0;
    std::size_t fp16_tail_offset = 0, fp16_tail_bytes = 0;
    std::size_t canonical_records_offset = 0, canonical_records_bytes = 0;
    std::size_t record_capacity = 0;

    void* sink_cpu() const noexcept {
        return static_cast<std::uint8_t*>(allocation.cpu()) + sink_offset;
    }
    void* sink_device() const noexcept {
        return static_cast<std::uint8_t*>(allocation.device()) + sink_offset;
    }
    void* fp16_tail_cpu() const noexcept {
        return static_cast<std::uint8_t*>(allocation.cpu()) + fp16_tail_offset;
    }
    void* fp16_tail_device() const noexcept {
        return static_cast<std::uint8_t*>(allocation.device()) + fp16_tail_offset;
    }
    void* canonical_records_cpu() const noexcept {
        return static_cast<std::uint8_t*>(allocation.cpu()) + canonical_records_offset;
    }
    void* canonical_records_device() const noexcept {
        return static_cast<std::uint8_t*>(allocation.device()) + canonical_records_offset;
    }
};

class SessionResources {
public:
    SessionResources() = default;
    ~SessionResources() {
        // Never silently unpin storage that may still be visible to CUDA.
        if (!layers_.empty()) std::terminate();
    }
    SessionResources(const SessionResources&) = delete;
    SessionResources& operator=(const SessionResources&) = delete;
    SessionResources(SessionResources&&) = delete;
    SessionResources& operator=(SessionResources&&) = delete;

    // Candidate construction gives the whole ten-layer resource set a strong
    // failure guarantee: any failed region releases every earlier allocation.
    bool create(const CanonicalGeometry& geometry, std::size_t max_tiles,
                std::shared_ptr<BackendOps> ops, Preference preference) {
        if (!ops || !max_tiles || !layers_.empty()) return false;
        CanonicalBytePlan plan;
        try {
            plan = make_canonical_byte_plan(geometry);
        } catch (...) {
            return false;
        }
        std::size_t record_capacity = 0;
        std::size_t total_bytes = 0;
        try {
            record_capacity = canonical_checked_mul(max_tiles, plan.record_bytes_per_layer);
            const auto per_layer = canonical_checked_add(
                canonical_checked_add(plan.sink_bytes_per_layer,
                                      plan.tail_capacity_bytes_per_layer),
                record_capacity);
            total_bytes = canonical_checked_mul(geometry.qsa_layers, per_layer);
        } catch (...) {
            return false;
        }

        std::vector<LayerResources> candidate;
        try {
            candidate.reserve(geometry.qsa_layers);
            const std::size_t tail_offset = plan.sink_bytes_per_layer;
            const std::size_t records_offset = canonical_checked_add(
                tail_offset, plan.tail_capacity_bytes_per_layer);
            for (std::size_t layer = 0; layer < geometry.qsa_layers; ++layer) {
                auto allocation = PinnedRegion::create(ops, total_bytes / geometry.qsa_layers,
                                                       preference);
                if (!allocation) return false;
                LayerResources resources;
                resources.allocation = std::move(*allocation);
                resources.sink_offset = 0;
                resources.sink_bytes = plan.sink_bytes_per_layer;
                resources.fp16_tail_offset = tail_offset;
                resources.fp16_tail_bytes = plan.tail_capacity_bytes_per_layer;
                resources.canonical_records_offset = records_offset;
                resources.canonical_records_bytes = record_capacity;
                resources.record_capacity = max_tiles;
                candidate.push_back(std::move(resources));
            }
        } catch (...) {
            return false;
        }
        layers_.swap(candidate);
        plan_ = plan;
        max_tiles_ = max_tiles;
        allocated_bytes_ = total_bytes;
        return true;
    }

    void release_after_external_drain() noexcept {
        // Caller must stop submissions and drain every CUDA reader/DMA first.
        layers_.clear();
        max_tiles_ = 0;
        allocated_bytes_ = 0;
        plan_ = {};
    }

    std::size_t layer_count() const noexcept { return layers_.size(); }
    std::size_t max_tiles() const noexcept { return max_tiles_; }
    LayerResources& layer(std::size_t index) {
        if (index >= layers_.size()) throw std::out_of_range("pinned KVarN layer index out of range");
        return layers_[index];
    }
    const LayerResources& layer(std::size_t index) const {
        if (index >= layers_.size()) throw std::out_of_range("pinned KVarN layer index out of range");
        return layers_[index];
    }
    std::size_t allocated_bytes() const noexcept { return allocated_bytes_; }
    const CanonicalBytePlan& byte_plan() const noexcept { return plan_; }

private:
    std::vector<LayerResources> layers_;
    CanonicalBytePlan plan_{};
    std::size_t max_tiles_ = 0;
    std::size_t allocated_bytes_ = 0;
};

} // namespace leones::kvarn::qsa::pinned
