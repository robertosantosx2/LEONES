// SPDX-License-Identifier: Apache-2.0
// Selected four-token QSA lane decoder for canonical KVarN K4V2 tiles.
#pragma once
#include "kvarn_k4v2_reference.hpp"
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <vector>

namespace leones::kvarn::qsa {

inline std::size_t lane_checked_mul(std::size_t a, std::size_t b) {
    if (a != 0 && b > std::numeric_limits<std::size_t>::max() / a)
        throw std::length_error("KVarN lane output extent overflow");
    return a * b;
}

struct DecodedLane {
    std::size_t token_count = 0;
    std::size_t head_dim = 0;
    // QSA resident-page order: [token][head_dim], one vector per K/V.
    std::vector<float> k;
    std::vector<float> v;
};

inline DecodedLane decode_selected_lane(const EncodedTile& tile,
                                        std::size_t lane_offset,
                                        std::size_t lane_tokens = 4) {
    const auto& c = tile.config;
    const auto& l = tile.layout;
    const std::size_t D = c.head_dim, G = c.group;
    if (c.key_bits != 4 || c.value_bits != 2)
        throw std::invalid_argument("selected-lane decoder supports K4V2 only");
    const Layout expected = make_layout(c);
    if (l.k_packed != expected.k_packed || l.k_s_col != expected.k_s_col ||
        l.k_zp != expected.k_zp || l.k_s_row != expected.k_s_row ||
        l.v_packed != expected.v_packed || l.v_s_col != expected.v_s_col ||
        l.v_s_row != expected.v_s_row || l.v_zp != expected.v_zp ||
        l.raw_bytes != expected.raw_bytes || l.aligned_bytes != expected.aligned_bytes)
        throw std::invalid_argument("canonical KVarN layout offsets disagree with tile geometry");
    if (tile.bytes.size() != expected.aligned_bytes || expected.aligned_bytes == 0)
        throw std::invalid_argument("invalid canonical KVarN record size");
    if (lane_tokens == 0 || lane_offset > G || lane_tokens > G - lane_offset)
        throw std::out_of_range("selected KVarN lane outside tile");

    const auto lane_elements = lane_checked_mul(lane_tokens, D);
    DecodedLane out{lane_tokens, D,
                    std::vector<float>(lane_elements),
                    std::vector<float>(lane_elements)};
    for (std::size_t local = 0; local < lane_tokens; ++local) {
        const std::size_t token = lane_offset + local;
        for (std::size_t d = 0; d < D; ++d) {
            const float k_sc = get_half(tile.bytes, l.k_s_col + d * 2);
            const float k_zp = get_half(tile.bytes, l.k_zp + d * 2);
            const float k_sr = get_half(tile.bytes, l.k_s_row + token * 2);
            const auto kq = read_packed(tile.bytes, l.k_packed, d, token, G, 4);
            out.k[local * D + d] = (static_cast<float>(kq) * k_sc + k_zp) * k_sr;

            const float v_sr = get_half(tile.bytes, l.v_s_row + token * 2);
            const float v_zp = get_half(tile.bytes, l.v_zp + token * 2);
            const float v_sc = get_half(tile.bytes, l.v_s_col + d * 2);
            const auto vq = read_packed(tile.bytes, l.v_packed, token, d, D, 2);
            out.v[local * D + d] = (static_cast<float>(vq) * v_sr + v_zp) * v_sc;
        }
    }
    return out;
}

struct ResidentPage {
    std::size_t kv_heads = 0;
    std::size_t token_count = 0;
    std::size_t head_dim = 0;
    // [kv_head][token][head_dim], matching the page gather's contiguous K/V scratch.
    std::vector<float> k;
    std::vector<float> v;
};

inline ResidentPage decode_qsa_page(const std::vector<EncodedTile>& head_tiles,
                                    std::size_t tile_page,
                                    std::size_t page_tokens = 4) {
    if (head_tiles.empty()) throw std::invalid_argument("no KV-head tile records supplied");
    if (page_tokens == 0) throw std::invalid_argument("QSA page size must be nonzero");
    const auto D = head_tiles.front().config.head_dim;
    const auto G = head_tiles.front().config.group;
    if (tile_page > G / page_tokens || page_tokens > G - tile_page * page_tokens)
        throw std::out_of_range("QSA page outside KVarN tile");
    const auto page_elements = lane_checked_mul(
        lane_checked_mul(head_tiles.size(), page_tokens), D);
    ResidentPage out{head_tiles.size(), page_tokens, D,
        std::vector<float>(page_elements),
        std::vector<float>(page_elements)};
    for (std::size_t h = 0; h < head_tiles.size(); ++h) {
        if (head_tiles[h].config.head_dim != D || head_tiles[h].config.group != G ||
            head_tiles[h].config.key_bits != head_tiles.front().config.key_bits ||
            head_tiles[h].config.value_bits != head_tiles.front().config.value_bits)
            throw std::invalid_argument("KV-head tile geometry/bit-width mismatch");
        const auto lane = decode_selected_lane(head_tiles[h], tile_page * page_tokens, page_tokens);
        const auto base = h * page_tokens * D;
        std::copy(lane.k.begin(), lane.k.end(), out.k.begin() + static_cast<std::ptrdiff_t>(base));
        std::copy(lane.v.begin(), lane.v.end(), out.v.begin() + static_cast<std::ptrdiff_t>(base));
    }
    return out;
}

} // namespace leones::kvarn::qsa
