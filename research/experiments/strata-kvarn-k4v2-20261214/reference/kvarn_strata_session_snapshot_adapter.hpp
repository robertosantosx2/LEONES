// SPDX-License-Identifier: Apache-2.0
// Host-only adapter between aggregate ten-layer KVarN state and Strata's
// vector<ConversationKv>: one five-part ConversationKv envelope per QSA layer.
#pragma once

#include "kvarn_qsa_session_lifecycle.hpp"
#include "kvarn_strata_snapshot_adapter.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace leones::kvarn::strata_session_snapshot {

namespace qsa = leones::kvarn::qsa::session;
namespace parts = leones::kvarn::strata_snapshot;

inline constexpr std::size_t kQsaLayers = qsa::kDefaultLayers;
inline constexpr std::size_t kLayerTileBytes = qsa::kLayerTileBytes;
inline constexpr std::size_t kAggregateTileBytes = qsa::kAggregateTileBytes;

template <std::size_t Layers>
using LayerBytesT = std::array<std::vector<std::uint8_t>, Layers>;
using LayerBytes = LayerBytesT<kQsaLayers>;

template <std::size_t Layers>
struct SessionPartsT {
    // Matches SavedConversation::kv: main QSA layers in model order. The
    // initial Qwen4 target has no MTP/draft K/V in this vector.
    std::uint64_t committed_tokens = 0; // includes the fixed FP16 sink
    std::vector<parts::ConversationKvParts> qsa_layers;
};

using SessionParts = SessionPartsT<kQsaLayers>;

using PrefixTileDecoder = std::function<bool(
    std::size_t layer, const std::uint8_t* tile_records, std::size_t tile_bytes,
    std::uint64_t leading_tokens, std::vector<std::uint8_t>& fp16_tail)>;

template <std::size_t Layers>
inline bool valid_post_sink_snapshot(const qsa::SnapshotT<Layers>& source,
                                     std::uint64_t committed_tokens,
                                     const parts::Geometry& geometry,
                                     bool include_indexer,
                                     parts::Layout& layout) {
    if (committed_tokens < parts::kSinkTokens ||
        committed_tokens > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) ||
        source.accepted_tokens != committed_tokens - parts::kSinkTokens ||
        !parts::calculate_layout(committed_tokens, geometry, include_indexer, layout) ||
        source.complete_tiles != layout.complete_tiles ||
        source.complete_tiles > std::numeric_limits<std::size_t>::max() / qsa::kAggregateTileBytesFor<Layers> ||
        source.tail.size() != layout.tail_tokens ||
        source.aggregate_records.size() != source.complete_tiles * qsa::kAggregateTileBytesFor<Layers>)
        return false;
    for (std::size_t layer = 0; layer < Layers; ++layer) {
        if (source.fp16_tail_by_layer[layer].size() !=
            layout.tail_tokens * qsa::kFp16BytesPerTokenPerLayer) return false;
    }
    return true;
}

template <std::size_t Layers>
inline bool validate(const SessionPartsT<Layers>& image, std::uint64_t committed_tokens,
                     const parts::Geometry& geometry, bool include_indexer,
                     parts::Layout* result = nullptr) {
    if (image.committed_tokens != committed_tokens ||
        image.qsa_layers.size() != Layers) return false;
    parts::Layout layout;
    if (!parts::calculate_layout(committed_tokens, geometry, include_indexer, layout))
        return false;
    for (const auto& layer : image.qsa_layers) {
        if (!parts::validate(layer, committed_tokens, geometry, include_indexer))
            return false;
    }
    if (result) *result = layout;
    return true;
}

// Convert [tile][layer][KV head][record] into one ConversationKv five-part
// envelope per QSA layer. Sink and pooled/indexer bytes are supplied by their
// existing per-layer owners; this adapter never fabricates those payloads.
template <std::size_t Layers>
inline bool export_parts(SessionPartsT<Layers>& destination,
                         const qsa::SnapshotT<Layers>& source,
                         std::uint64_t committed_tokens,
                         const LayerBytesT<Layers>& fp16_sink_by_layer,
                         const LayerBytesT<Layers>& pooled_by_layer,
                         const parts::Geometry& geometry,
                         bool include_indexer) {
    parts::Layout layout;
    if (!valid_post_sink_snapshot(source, committed_tokens, geometry,
                                  include_indexer, layout)) return false;

    const std::uint64_t sink_bytes64 =
        parts::kSinkTokens * geometry.heads * 2 * geometry.head_dim * parts::kFp16Bytes;
    if (sink_bytes64 > std::numeric_limits<std::size_t>::max()) return false;
    const std::size_t sink_bytes = static_cast<std::size_t>(sink_bytes64);

    SessionPartsT<Layers> candidate;
    candidate.committed_tokens = committed_tokens;
    candidate.qsa_layers.resize(Layers);
    for (std::size_t layer = 0; layer < Layers; ++layer) {
        if (fp16_sink_by_layer[layer].size() != sink_bytes ||
            pooled_by_layer[layer].size() != layout.pooled_bytes) return false;

        std::vector<std::uint8_t> packed(layout.packed_bytes);
        for (std::size_t tile = 0; tile < layout.complete_tiles; ++tile) {
            const std::size_t aggregate_offset =
                tile * qsa::kAggregateTileBytesFor<Layers> + layer * kLayerTileBytes;
            const std::size_t layer_offset = tile * kLayerTileBytes;
            std::copy(source.aggregate_records.begin() +
                          static_cast<std::ptrdiff_t>(aggregate_offset),
                      source.aggregate_records.begin() +
                          static_cast<std::ptrdiff_t>(aggregate_offset + kLayerTileBytes),
                      packed.begin() + static_cast<std::ptrdiff_t>(layer_offset));
        }

        std::vector<std::uint8_t> staging(layout.staging_bytes);
        std::copy(fp16_sink_by_layer[layer].begin(), fp16_sink_by_layer[layer].end(),
                  staging.begin());
        const std::size_t tail_bytes =
            source.fp16_tail_by_layer[layer].size();
        if (tail_bytes != 0)
            std::copy(source.fp16_tail_by_layer[layer].begin(),
                      source.fp16_tail_by_layer[layer].end(),
                      staging.begin() + static_cast<std::ptrdiff_t>(sink_bytes));

        if (!parts::describe(candidate.qsa_layers[layer], layout, geometry,
                             std::move(packed), std::move(staging),
                             pooled_by_layer[layer])) return false;
    }
    destination = std::move(candidate);
    return true;
}

// Reverse export. Token IDs in the incomplete post-sink tail are supplied by
// the caller's session metadata; the ConversationKv K/V parts contain only
// FP16 values, not token IDs. All selected-geometry layer parts validate before outputs move.
template <std::size_t Layers>
inline bool import_parts(const SessionPartsT<Layers>& source,
                         std::uint64_t committed_tokens,
                         const qsa::Tokens& tail_token_markers,
                         const parts::Geometry& geometry,
                         bool include_indexer,
                         qsa::SnapshotT<Layers>& destination,
                         LayerBytesT<Layers>& fp16_sink_by_layer,
                         LayerBytesT<Layers>& pooled_by_layer) {
    parts::Layout layout;
    if (!validate(source, committed_tokens, geometry, include_indexer, &layout) ||
        tail_token_markers.size() != layout.tail_tokens) return false;

    const std::uint64_t sink_bytes64 =
        parts::kSinkTokens * geometry.heads * 2 * geometry.head_dim * parts::kFp16Bytes;
    if (sink_bytes64 > std::numeric_limits<std::size_t>::max()) return false;
    const std::size_t sink_bytes = static_cast<std::size_t>(sink_bytes64);
    const std::size_t tail_bytes =
        layout.tail_tokens * qsa::kFp16BytesPerTokenPerLayer;

    qsa::SnapshotT<Layers> candidate;
    candidate.accepted_tokens = committed_tokens - parts::kSinkTokens;
    candidate.complete_tiles = layout.complete_tiles;
    candidate.tail = tail_token_markers;
    candidate.aggregate_records.resize(layout.complete_tiles * qsa::kAggregateTileBytesFor<Layers>);
    LayerBytesT<Layers> sink_candidate;
    LayerBytesT<Layers> pooled_candidate;

    for (std::size_t layer = 0; layer < Layers; ++layer) {
        const auto& layer_parts = source.qsa_layers[layer];
        sink_candidate[layer].assign(layer_parts.v.begin(),
                                     layer_parts.v.begin() + static_cast<std::ptrdiff_t>(sink_bytes));
        candidate.fp16_tail_by_layer[layer].assign(
            layer_parts.v.begin() + static_cast<std::ptrdiff_t>(sink_bytes),
            layer_parts.v.begin() + static_cast<std::ptrdiff_t>(sink_bytes + tail_bytes));
        pooled_candidate[layer] = layer_parts.pooled;

        for (std::size_t tile = 0; tile < layout.complete_tiles; ++tile) {
            const std::size_t layer_offset = tile * kLayerTileBytes;
            const std::size_t aggregate_offset =
                tile * qsa::kAggregateTileBytesFor<Layers> + layer * kLayerTileBytes;
            std::copy(layer_parts.k.begin() + static_cast<std::ptrdiff_t>(layer_offset),
                      layer_parts.k.begin() +
                          static_cast<std::ptrdiff_t>(layer_offset + kLayerTileBytes),
                      candidate.aggregate_records.begin() +
                          static_cast<std::ptrdiff_t>(aggregate_offset));
        }
    }

    destination = std::move(candidate);
    fp16_sink_by_layer = std::move(sink_candidate);
    pooled_by_layer = std::move(pooled_candidate);
    return true;
}

// Prefix restore is transactional across all QSA layers. The underlying
// per-layer adapter performs sink/tail slicing and requires a decoder whenever
// the requested boundary cuts through a published KVarN tile.
template <std::size_t Layers>
inline bool restore_prefix(SessionPartsT<Layers>& destination,
                           const SessionPartsT<Layers>& source,
                           std::uint64_t captured_tokens,
                           std::uint64_t requested_tokens,
                           const parts::Geometry& geometry,
                           bool include_indexer,
                           const PrefixTileDecoder& decode_boundary_tile) {
    if (!validate(source, captured_tokens, geometry, include_indexer) ||
        requested_tokens < parts::kSinkTokens ||
        requested_tokens > captured_tokens) return false;

    SessionPartsT<Layers> candidate;
    candidate.committed_tokens = requested_tokens;
    candidate.qsa_layers.resize(Layers);
    for (std::size_t layer = 0; layer < Layers; ++layer) {
        parts::PrefixTileDecoder layer_decoder;
        if (decode_boundary_tile) {
            layer_decoder = [&, layer](const std::uint8_t* bytes, std::size_t size,
                                        std::uint64_t tokens,
                                        std::vector<std::uint8_t>& fp16) {
                return decode_boundary_tile(layer, bytes, size, tokens, fp16);
            };
        }
        if (!parts::restore_prefix(candidate.qsa_layers[layer], source.qsa_layers[layer],
                                   captured_tokens, requested_tokens, geometry,
                                   include_indexer, layer_decoder)) return false;
    }
    destination = std::move(candidate);
    return true;
}

} // namespace leones::kvarn::strata_session_snapshot
