// SPDX-License-Identifier: Apache-2.0
// Host-side KVarN tile <-> Strata QSA page mapping and commit-state reference.
#pragma once
#include <cstddef>
#include <cstdint>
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

inline void validate(const Geometry& g) {
    if (!g.group_tokens || !g.page_tokens || !g.sink_tokens ||
        g.group_tokens % g.page_tokens || g.sink_tokens % g.page_tokens ||
        !g.kv_heads || !g.head_dim || !g.qsa_layers || !g.record_bytes_per_head)
        throw std::invalid_argument("invalid KVarN/QSA page geometry");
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
    return g.page_tokens * g.kv_heads * g.head_dim * sizeof(std::uint16_t) * 2;
}

inline std::size_t q4_0_page_bytes(const Geometry& g = {}) {
    validate(g);
    // ggml block_q4_0 = 18 bytes for each 32 values, for both K and V.
    return g.page_tokens * g.kv_heads * (g.head_dim / 32) * 18 * 2;
}

inline std::size_t canonical_tile_bytes_per_layer(const Geometry& g = {}) {
    validate(g);
    return g.kv_heads * g.record_bytes_per_head;
}

inline std::size_t canonical_bytes_per_token(const Geometry& g = {}) {
    validate(g);
    return g.qsa_layers * canonical_tile_bytes_per_layer(g) / g.group_tokens;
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
