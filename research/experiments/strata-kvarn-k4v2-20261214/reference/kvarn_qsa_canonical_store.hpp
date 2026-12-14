// SPDX-License-Identifier: Apache-2.0
// Host-only canonical KVarN tile storage and checked allocator contract.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

namespace leones::kvarn::qsa {

struct CanonicalGeometry {
    std::size_t qsa_layers = 10;
    std::size_t kv_heads = 2;
    std::size_t head_dim = 256;
    std::size_t sink_tokens = 128;
    std::size_t group_tokens = 128;
    std::size_t max_tail_tokens = 127;
    std::size_t record_bytes_per_head = 32768;
    std::size_t fp16_element_bytes = 2;
};

struct CanonicalBytePlan {
    std::size_t bytes_per_token_per_layer = 0;
    std::size_t sink_bytes_per_layer = 0;
    std::size_t tail_capacity_bytes_per_layer = 0;
    std::size_t record_bytes_per_layer = 0;
    std::size_t sink_bytes_all_layers = 0;
    std::size_t tail_capacity_bytes_all_layers = 0;
    std::size_t record_bytes_all_layers = 0;
};

inline std::size_t canonical_checked_mul(std::size_t a, std::size_t b) {
    if (a != 0 && b > std::numeric_limits<std::size_t>::max() / a)
        throw std::length_error("KVarN canonical allocation size overflow");
    return a * b;
}

inline std::size_t canonical_checked_add(std::size_t a, std::size_t b) {
    if (b > std::numeric_limits<std::size_t>::max() - a)
        throw std::length_error("KVarN canonical allocation total overflow");
    return a + b;
}

inline std::size_t canonical_align_record_bytes(std::size_t raw, std::size_t group,
                                                   std::size_t head_dim) {
    if (head_dim < 256) return canonical_checked_mul(
        canonical_checked_add(raw, std::size_t{7}) / 8, std::size_t{8});
    const std::size_t slot = canonical_checked_add(raw, group - 1) / group;
    if (slot <= 1) return group;
    std::size_t power = 1;
    while (power < slot) {
        if (power > std::numeric_limits<std::size_t>::max() / 2)
            throw std::length_error("KVarN aligned record size overflow");
        power *= 2;
    }
    return canonical_checked_mul(power, group);
}

inline CanonicalBytePlan make_canonical_byte_plan(const CanonicalGeometry& g = {}) {
    if (!g.qsa_layers || !g.kv_heads || !g.head_dim || !g.sink_tokens ||
        !g.group_tokens || !g.record_bytes_per_head || g.fp16_element_bytes != 2 ||
        g.max_tail_tokens >= g.group_tokens || g.group_tokens % 2 != 0 ||
        g.head_dim % 4 != 0)
        throw std::invalid_argument("invalid KVarN K4V2 canonical geometry");
    // Match the reference K4/V2 record: packed K (4b), packed V (2b),
    // six FP16 metadata vectors, then the upstream per-token alignment.
    const auto matrix = canonical_checked_mul(g.head_dim, g.group_tokens);
    const auto k_bytes = matrix / 2;
    const auto v_bytes = matrix / 4;
    const auto metadata_elements = canonical_checked_mul(
        canonical_checked_add(canonical_checked_mul(g.head_dim, std::size_t{3}),
                              canonical_checked_mul(g.group_tokens, std::size_t{3})),
        std::size_t{2});
    const auto raw = canonical_checked_add(canonical_checked_add(k_bytes, v_bytes), metadata_elements);
    const auto expected_record = canonical_align_record_bytes(raw, g.group_tokens, g.head_dim);
    if (g.record_bytes_per_head != expected_record)
        throw std::invalid_argument("KVarN record_bytes_per_head disagrees with K4V2 geometry");

    CanonicalBytePlan p;
    p.bytes_per_token_per_layer = canonical_checked_mul(
        canonical_checked_mul(g.kv_heads, g.head_dim),
        canonical_checked_mul(g.fp16_element_bytes, std::size_t{2}));
    p.sink_bytes_per_layer = canonical_checked_mul(g.sink_tokens, p.bytes_per_token_per_layer);
    p.tail_capacity_bytes_per_layer = canonical_checked_mul(g.max_tail_tokens, p.bytes_per_token_per_layer);
    p.record_bytes_per_layer = canonical_checked_mul(g.kv_heads, expected_record);
    p.sink_bytes_all_layers = canonical_checked_mul(g.qsa_layers, p.sink_bytes_per_layer);
    p.tail_capacity_bytes_all_layers = canonical_checked_mul(g.qsa_layers, p.tail_capacity_bytes_per_layer);
    p.record_bytes_all_layers = canonical_checked_mul(g.qsa_layers, p.record_bytes_per_layer);
    return p;
}

class CanonicalLayerStore {
public:
    struct Tile {
        std::uint64_t generation = 0;
        std::vector<std::uint8_t> record;
    };

    CanonicalLayerStore(std::size_t sink_bytes, std::size_t tail_capacity_bytes,
                        std::size_t record_bytes)
        : tail_capacity_bytes_(tail_capacity_bytes), record_bytes_(record_bytes),
          sink_(sink_bytes, 0) {
        tail_.reserve(tail_capacity_bytes_);
    }

    std::size_t sink_size() const noexcept { return sink_.size(); }
    const std::vector<std::uint8_t>& sink() const noexcept { return sink_; }
    std::size_t tail_size() const noexcept { return tail_.size(); }
    std::size_t tail_capacity_bytes() const noexcept { return tail_capacity_bytes_; }
    const std::vector<std::uint8_t>& tail() const noexcept { return tail_; }
    std::size_t record_bytes() const noexcept { return record_bytes_; }
    std::size_t tile_count() const noexcept { return tiles_.size(); }

    void write_sink(std::size_t offset, const std::vector<std::uint8_t>& bytes) {
        check_range(offset, bytes.size(), sink_.size(), "sink write outside allocation");
        std::copy(bytes.begin(), bytes.end(), sink_.begin() + static_cast<std::ptrdiff_t>(offset));
    }

    void replace_tail(const std::vector<std::uint8_t>& bytes) {
        if (bytes.size() > tail_capacity_bytes_)
            throw std::length_error("KVarN FP16 tail exceeds reserved capacity");
        std::vector<std::uint8_t> candidate(bytes);
        tail_.swap(candidate);
    }

    // Strong publication guarantee: build the replacement record before
    // changing the map. A failed allocation/copy leaves the old tile intact.
    std::uint64_t publish_tile(std::size_t tile_id, const std::vector<std::uint8_t>& record) {
        if (record.size() != record_bytes_)
            throw std::invalid_argument("KVarN canonical tile record has wrong byte size");
        const auto it = tiles_.find(tile_id);
        const std::uint64_t old_generation = it == tiles_.end() ? 0 : it->second.generation;
        if (old_generation == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("KVarN canonical tile generation overflow");
        Tile candidate;
        candidate.generation = old_generation + 1;
        candidate.record = record;
        if (it == tiles_.end()) tiles_.emplace(tile_id, std::move(candidate));
        else it->second = std::move(candidate);
        return old_generation + 1;
    }

    const Tile& tile(std::size_t tile_id) const {
        const auto it = tiles_.find(tile_id);
        if (it == tiles_.end()) throw std::out_of_range("KVarN canonical tile is not allocated");
        return it->second;
    }

private:
    static void check_range(std::size_t offset, std::size_t length,
                            std::size_t capacity, const char* message) {
        if (offset > capacity || length > capacity - offset)
            throw std::out_of_range(message);
    }

    std::size_t tail_capacity_bytes_;
    std::size_t record_bytes_;
    std::vector<std::uint8_t> sink_;
    std::vector<std::uint8_t> tail_;
    std::map<std::size_t, Tile> tiles_;
};

class CanonicalStore {
public:
    explicit CanonicalStore(const CanonicalGeometry& geometry = {})
        : geometry_(geometry), plan_(make_canonical_byte_plan(geometry)) {
        layers_.reserve(geometry_.qsa_layers);
        for (std::size_t i = 0; i < geometry_.qsa_layers; ++i)
            layers_.emplace_back(plan_.sink_bytes_per_layer,
                                 plan_.tail_capacity_bytes_per_layer,
                                 plan_.record_bytes_per_layer);
    }

    const CanonicalGeometry& geometry() const noexcept { return geometry_; }
    const CanonicalBytePlan& byte_plan() const noexcept { return plan_; }
    std::size_t layer_count() const noexcept { return layers_.size(); }

    CanonicalLayerStore& layer(std::size_t index) {
        if (index >= layers_.size()) throw std::out_of_range("KVarN canonical layer index out of range");
        return layers_[index];
    }
    const CanonicalLayerStore& layer(std::size_t index) const {
        if (index >= layers_.size()) throw std::out_of_range("KVarN canonical layer index out of range");
        return layers_[index];
    }

    std::size_t allocated_sink_bytes() const noexcept { return plan_.sink_bytes_all_layers; }
    std::size_t reserved_tail_bytes() const noexcept { return plan_.tail_capacity_bytes_all_layers; }
    std::size_t record_bytes_per_complete_model_tile() const noexcept {
        return plan_.record_bytes_all_layers;
    }

private:
    CanonicalGeometry geometry_;
    CanonicalBytePlan plan_;
    std::vector<CanonicalLayerStore> layers_;
};

} // namespace leones::kvarn::qsa
