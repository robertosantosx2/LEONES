// SPDX-License-Identifier: Apache-2.0
// Host-only ownership/failure model for mapped-pinned KVarN canonical resources.
#pragma once

#include "kvarn_qsa_canonical_store.hpp"

#include <cstddef>
#include <cstdint>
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

inline bool backend_complete(const BackendOps& ops) {
    return static_cast<bool>(ops.cuda_host_alloc_mapped) &&
           static_cast<bool>(ops.cuda_free_host) &&
           static_cast<bool>(ops.anonymous_map) &&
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
    if (!bytes || !backend_complete(ops)) return std::nullopt;
    if (preference == Preference::host_alloc_only)
        return try_cuda_host_alloc(ops, bytes);
    if (preference == Preference::register_first) {
        if (auto allocation = try_registered_mapping(ops, bytes)) return allocation;
        return try_cuda_host_alloc(ops, bytes);
    }
    if (auto allocation = try_cuda_host_alloc(ops, bytes)) return allocation;
    return try_registered_mapping(ops, bytes);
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
            allocation_ = std::exchange(other.allocation_, {});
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
    PinnedRegion sink;
    PinnedRegion fp16_tail;
    PinnedRegion canonical_records;
    std::size_t record_capacity = 0;
};

class SessionResources {
public:
    SessionResources() = default;
    SessionResources(const SessionResources&) = delete;
    SessionResources& operator=(const SessionResources&) = delete;
    SessionResources(SessionResources&&) noexcept = default;
    SessionResources& operator=(SessionResources&&) noexcept = default;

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
        candidate.reserve(geometry.qsa_layers);
        for (std::size_t layer = 0; layer < geometry.qsa_layers; ++layer) {
            auto sink = PinnedRegion::create(ops, plan.sink_bytes_per_layer, preference);
            if (!sink) return false;
            auto tail = PinnedRegion::create(ops, plan.tail_capacity_bytes_per_layer, preference);
            if (!tail) return false;
            auto records = PinnedRegion::create(ops, record_capacity, preference);
            if (!records) return false;
            LayerResources resources;
            resources.sink = std::move(*sink);
            resources.fp16_tail = std::move(*tail);
            resources.canonical_records = std::move(*records);
            resources.record_capacity = max_tiles;
            candidate.push_back(std::move(resources));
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
