// SPDX-License-Identifier: Apache-2.0
// Host-side KVarN tile <-> Strata QSA page mapping and commit-state reference.
// All byte accounting is checked and the declared stride is derived from K4V2 geometry.
#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace leones::kvarn::qsa {

struct Geometry {
    std::size_t group_tokens = 128;
    std::size_t page_tokens = 4;
    std::size_t sink_tokens = 128;
    std::size_t kv_heads = 2;
    std::size_t head_dim = 256;
    std::size_t qsa_layers = 10;
    std::size_t record_bytes_per_head = 32768;
};

struct PageLocation {
    bool sink = false;
    std::size_t page_id = 0;
    std::size_t tile_id = 0;
    std::size_t lane_offset = 0;  // first token within the 128-token tile
};

inline std::size_t mapping_checked_mul(std::size_t a, std::size_t b) {
    if (a && b > std::numeric_limits<std::size_t>::max() / a)
        throw std::length_error("KVarN/QSA geometry byte count overflow");
    return a * b;
}
inline std::size_t mapping_checked_add(std::size_t a, std::size_t b) {
    if (b > std::numeric_limits<std::size_t>::max() - a)
        throw std::length_error("KVarN/QSA geometry byte count overflow");
    return a + b;
}
inline std::size_t expected_k4v2_record_bytes(const Geometry& g) {
    if (g.head_dim % 4 || g.group_tokens % 2)
        throw std::invalid_argument("K4V2 geometry is not byte aligned");
    const auto matrix = mapping_checked_mul(g.head_dim, g.group_tokens);
    const auto packed = mapping_checked_add(matrix / 2, matrix / 4);
    const auto metadata = mapping_checked_mul(
        mapping_checked_mul(mapping_checked_add(g.head_dim, g.group_tokens), 3), 2);
    const auto raw = mapping_checked_add(packed, metadata);
    if (g.head_dim < 256)
        return mapping_checked_mul(mapping_checked_add(raw, 7) / 8, 8);
    const auto slot = mapping_checked_add(raw, g.group_tokens - 1) / g.group_tokens;
    std::size_t power = 1;
    while (power < slot) {
        if (power > std::numeric_limits<std::size_t>::max() / 2)
            throw std::length_error("KVarN/QSA aligned record size overflow");
        power *= 2;
    }
    return mapping_checked_mul(power, g.group_tokens);
}
inline void validate(const Geometry& g) {
    if (!g.group_tokens || !g.page_tokens || !g.sink_tokens ||
        g.group_tokens % g.page_tokens || g.sink_tokens % g.page_tokens ||
        !g.kv_heads || !g.head_dim || !g.qsa_layers || !g.record_bytes_per_head)
        throw std::invalid_argument("invalid KVarN/QSA page geometry");
    if (g.record_bytes_per_head != expected_k4v2_record_bytes(g))
        throw std::invalid_argument("record stride disagrees with K4V2 geometry");
}
inline PageLocation map_page(std::size_t page_id, const Geometry& g = {}) {
    validate(g);
    const std::size_t sink_pages = g.sink_tokens / g.page_tokens;
    PageLocation out;
    out.page_id = page_id;
    if (page_id < sink_pages) {
        out.sink = true;
        return out;
    }
    const std::size_t relative_page = page_id - sink_pages;
    const std::size_t pages_per_tile = g.group_tokens / g.page_tokens;
    out.tile_id = relative_page / pages_per_tile;
    out.lane_offset = (relative_page % pages_per_tile) * g.page_tokens;
    return out;
}

inline PageLocation map_cell(std::size_t cell, const Geometry& g = {}) {
    validate(g);
    return map_page(cell / g.page_tokens, g);
}

inline std::size_t resident_fp16_page_bytes(const Geometry& g = {}) {
    validate(g);
    return mapping_checked_mul(mapping_checked_mul(mapping_checked_mul(
        g.page_tokens, g.kv_heads), g.head_dim), std::size_t{4});
}

inline std::size_t q4_0_page_bytes(const Geometry& g = {}) {
    validate(g);
    // ggml block_q4_0 = 18 bytes for each 32 values, for both K and V.
    if (g.head_dim % 32)
        throw std::invalid_argument("Q4_0 page head_dim must be divisible by 32");
    return mapping_checked_mul(mapping_checked_mul(mapping_checked_mul(
        g.page_tokens, g.kv_heads), g.head_dim / 32), std::size_t{36});
}

inline std::size_t canonical_tile_bytes_per_layer(const Geometry& g = {}) {
    validate(g);
    return mapping_checked_mul(g.kv_heads, g.record_bytes_per_head);
}

inline std::size_t canonical_bytes_per_token(const Geometry& g = {}) {
    validate(g);
    const auto total = mapping_checked_mul(g.qsa_layers, canonical_tile_bytes_per_layer(g));
    if (total % g.group_tokens)
        throw std::invalid_argument("canonical KVarN bytes are not integral per token");
    return total / g.group_tokens;
}

// Models committed-token publication. Draft writes are pending until accepted;
// only a complete 128-token group may be published as a KVarN record.
class TileLifecycle {
public:
    explicit TileLifecycle(const Geometry& g = {}) : g_(g) { validate(g_); }

    void append_draft(std::size_t tokens) {
        if (tokens > static_cast<std::size_t>(-1) - pending_)
            throw std::overflow_error("pending token count overflow");
        pending_ += tokens;
    }

    std::size_t accept_pending() {
        const std::size_t before = committed_after_sink_ / g_.group_tokens;
        if (pending_ > static_cast<std::size_t>(-1) - committed_after_sink_)
            throw std::overflow_error("committed token count overflow");
        committed_after_sink_ += pending_;
        pending_ = 0;
        const std::size_t after = committed_after_sink_ / g_.group_tokens;
        return after - before;  // number of complete tiles newly publishable
    }

    void reject_pending() { pending_ = 0; }

    std::size_t committed_after_sink() const { return committed_after_sink_; }
    std::size_t pending_tokens() const { return pending_; }
    std::size_t published_tiles() const { return committed_after_sink_ / g_.group_tokens; }
    std::size_t staging_tokens() const { return committed_after_sink_ % g_.group_tokens; }
    bool tail_is_partial() const { return staging_tokens() != 0; }

private:
    Geometry g_;
    std::size_t committed_after_sink_ = 0;
    std::size_t pending_ = 0;
};

}  // namespace leones::kvarn::qsa
