#pragma once

// Host-only model of the existing Strata ConversationKv / session-file v1 envelope.
// This is a proposed adapter contract, not Strata runtime code.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <utility>
#include <vector>

namespace leones::kvarn::strata_snapshot {

inline constexpr int kFormatK4V2G128V1 = 0x4B563201; // reserved KVarN format tag; not an upstream Strata ID
inline constexpr std::uint64_t kSinkTokens = 128;
inline constexpr std::uint64_t kGroupTokens = 128;
inline constexpr std::uint64_t kKvHeads = 2;
inline constexpr std::uint64_t kHeadDim = 256;
inline constexpr std::uint64_t kQsaPageSize = 4;
inline constexpr std::uint64_t kRecordBytesPerHead = 32768;
inline constexpr std::uint64_t kFp16Bytes = 2;

// ConversationKv's five parts are treated as opaque byte strings for this format:
//   part 0 / k: complete aligned K4V2 records, [tile][kv_head][32768-byte record]
//   part 1 / v: FP16 sink followed by FP16 incomplete tail; each token is [head][K then V][D]
//   parts 2/3 / k_scale,v_scale: empty (all quantization metadata is inside each aligned record)
//   part 4 / pooled: unchanged QSA indexer pooled rows.
// The names are inherited from ConversationKv and do not imply ordinary QSA page layout.
struct Geometry {
    std::uint64_t heads = kKvHeads;
    std::uint64_t head_dim = kHeadDim;
    std::uint64_t page_size = kQsaPageSize;
    std::uint64_t indexer_block = kQsaPageSize;
    std::uint64_t idx_dim = 0;
};

struct Layout {
    std::uint64_t committed_tokens = 0;
    std::uint64_t cells = 0;
    std::uint64_t complete_tiles = 0;
    std::uint64_t tail_tokens = 0;
    std::uint64_t pooled_rows = 0;
    std::size_t packed_bytes = 0;
    std::size_t staging_bytes = 0;
    std::size_t pooled_bytes = 0;
};

struct ConversationKvParts {
    int format = 0;
    std::int64_t cells = 0;
    std::int64_t heads = 0;
    std::int64_t head_dim = 0;
    std::int64_t page_size = 0;
    std::int64_t pooled_rows = 0;
    std::int64_t idx_dim = 0;
    std::vector<std::uint8_t> k;
    std::vector<std::uint8_t> v;
    std::vector<std::uint8_t> k_scale;
    std::vector<std::uint8_t> v_scale;
    std::vector<std::uint8_t> pooled;
};

inline bool checked_mul(std::uint64_t a, std::uint64_t b, std::uint64_t& out) {
    if (a != 0 && b > std::numeric_limits<std::uint64_t>::max() / a) return false;
    out = a * b;
    return true;
}

inline bool to_size(std::uint64_t n, std::size_t& out) {
    if (n > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max())) return false;
    out = static_cast<std::size_t>(n);
    return true;
}

inline bool calculate_layout(std::uint64_t committed_tokens, const Geometry& g,
                             bool include_indexer, Layout& out) {
    if (committed_tokens < kSinkTokens ||
        committed_tokens > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) ||
        g.heads != kKvHeads || g.head_dim != kHeadDim || g.page_size != kQsaPageSize ||
        g.indexer_block == 0 || g.idx_dim == 0 ||
        g.idx_dim > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) return false;

    const std::uint64_t after_sink = committed_tokens - kSinkTokens;
    const std::uint64_t tiles = after_sink / kGroupTokens;
    const std::uint64_t tail = after_sink % kGroupTokens;
    if (committed_tokens > std::numeric_limits<std::uint64_t>::max() - (g.page_size - 1)) return false;
    const std::uint64_t cells = ((committed_tokens + g.page_size - 1) / g.page_size) * g.page_size;
    if (cells > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) return false;
    const std::uint64_t pooled_rows = include_indexer ? committed_tokens / g.indexer_block + 1 : 0;

    std::uint64_t packed = 0, staging_tokens = 0, staging = 0, pooled = 0, tmp = 0;
    if (!checked_mul(tiles, g.heads, tmp) ||
        !checked_mul(tmp, kRecordBytesPerHead, packed)) return false;
    if (kSinkTokens > std::numeric_limits<std::uint64_t>::max() - tail) return false;
    staging_tokens = kSinkTokens + tail;
    // [token][head][K,V][D], each element IEEE binary16.
    if (!checked_mul(staging_tokens, g.heads, tmp) ||
        !checked_mul(tmp, 2, tmp) ||
        !checked_mul(tmp, g.head_dim, tmp) ||
        !checked_mul(tmp, kFp16Bytes, staging)) return false;
    if (!checked_mul(pooled_rows, g.idx_dim, tmp) ||
        !checked_mul(tmp, sizeof(float), pooled)) return false;

    Layout candidate;
    candidate.committed_tokens = committed_tokens;
    candidate.cells = cells;
    candidate.complete_tiles = tiles;
    candidate.tail_tokens = tail;
    candidate.pooled_rows = pooled_rows;
    if (!to_size(packed, candidate.packed_bytes) ||
        !to_size(staging, candidate.staging_bytes) ||
        !to_size(pooled, candidate.pooled_bytes)) return false;
    out = candidate;
    return true;
}

inline bool describe(ConversationKvParts& out, const Layout& l, const Geometry& g,
                     std::vector<std::uint8_t> packed_records,
                     std::vector<std::uint8_t> fp16_sink_tail,
                     std::vector<std::uint8_t> pooled) {
    if (packed_records.size() != l.packed_bytes ||
        fp16_sink_tail.size() != l.staging_bytes ||
        pooled.size() != l.pooled_bytes) return false;
    if (l.cells > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) ||
        l.pooled_rows > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) ||
        g.idx_dim > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) return false;

    ConversationKvParts candidate;
    candidate.format = kFormatK4V2G128V1;
    candidate.cells = static_cast<std::int64_t>(l.cells);
    candidate.heads = static_cast<std::int64_t>(g.heads);
    candidate.head_dim = static_cast<std::int64_t>(g.head_dim);
    candidate.page_size = static_cast<std::int64_t>(g.page_size);
    candidate.pooled_rows = static_cast<std::int64_t>(l.pooled_rows);
    candidate.idx_dim = static_cast<std::int64_t>(g.idx_dim);
    candidate.k = std::move(packed_records);
    candidate.v = std::move(fp16_sink_tail);
    candidate.pooled = std::move(pooled);
    out = std::move(candidate);
    return true;
}

inline bool validate(const ConversationKvParts& parts, std::uint64_t committed_tokens,
                     const Geometry& g, bool include_indexer, Layout* result = nullptr) {
    Layout l;
    if (!calculate_layout(committed_tokens, g, include_indexer, l)) return false;
    if (parts.format != kFormatK4V2G128V1 ||
        parts.cells != static_cast<std::int64_t>(l.cells) ||
        parts.heads != static_cast<std::int64_t>(g.heads) ||
        parts.head_dim != static_cast<std::int64_t>(g.head_dim) ||
        parts.page_size != static_cast<std::int64_t>(g.page_size) ||
        parts.pooled_rows != static_cast<std::int64_t>(l.pooled_rows) ||
        parts.idx_dim != static_cast<std::int64_t>(g.idx_dim) ||
        parts.k.size() != l.packed_bytes || parts.v.size() != l.staging_bytes ||
        !parts.k_scale.empty() || !parts.v_scale.empty() ||
        parts.pooled.size() != l.pooled_bytes) return false;
    if (result) *result = l;
    return true;
}

// The decoder receives exactly one complete canonical tile (all KV heads) and
// must return the requested leading tokens in the FP16 staging layout above.
using PrefixTileDecoder = std::function<bool(const std::uint8_t* tile_records,
                                             std::size_t tile_bytes,
                                             std::uint64_t leading_tokens,
                                             std::vector<std::uint8_t>& fp16_tail)>;

inline bool restore_prefix(ConversationKvParts& destination,
                           const ConversationKvParts& source,
                           std::uint64_t captured_tokens,
                           std::uint64_t requested_tokens,
                           const Geometry& g,
                           bool include_indexer,
                           const PrefixTileDecoder& decode_boundary_tile) {
    if (!validate(source, captured_tokens, g, include_indexer) ||
        requested_tokens < kSinkTokens || requested_tokens > captured_tokens) return false;

    Layout target, captured;
    if (!calculate_layout(requested_tokens, g, include_indexer, target) ||
        !calculate_layout(captured_tokens, g, include_indexer, captured)) return false;

    ConversationKvParts candidate;
    candidate.format = kFormatK4V2G128V1;
    candidate.cells = static_cast<std::int64_t>(target.cells);
    candidate.heads = static_cast<std::int64_t>(g.heads);
    candidate.head_dim = static_cast<std::int64_t>(g.head_dim);
    candidate.page_size = static_cast<std::int64_t>(g.page_size);
    candidate.pooled_rows = static_cast<std::int64_t>(target.pooled_rows);
    candidate.idx_dim = static_cast<std::int64_t>(g.idx_dim);

    candidate.k.assign(source.k.begin(), source.k.begin() + static_cast<std::ptrdiff_t>(target.packed_bytes));

    const std::uint64_t sink_bytes64 = kSinkTokens * g.heads * 2 * g.head_dim * kFp16Bytes;
    std::size_t sink_bytes = 0;
    if (!to_size(sink_bytes64, sink_bytes) || sink_bytes > source.v.size() ||
        sink_bytes > target.staging_bytes) return false;
    candidate.v.resize(target.staging_bytes);
    std::memcpy(candidate.v.data(), source.v.data(), sink_bytes);

    if (target.tail_tokens != 0) {
        const std::size_t tail_bytes = target.staging_bytes - sink_bytes;
        if (target.complete_tiles == captured.complete_tiles) {
            // The requested prefix ends in the source's existing FP16 incomplete tail.
            if (tail_bytes > source.v.size() - sink_bytes) return false;
            std::memcpy(candidate.v.data() + sink_bytes, source.v.data() + sink_bytes, tail_bytes);
        } else {
            // The requested prefix ends inside a published packed tile: decode, never byte-slice it.
            if (!decode_boundary_tile) return false;
            const std::size_t tile_bytes = static_cast<std::size_t>(g.heads * kRecordBytesPerHead);
            const std::size_t tile_offset = static_cast<std::size_t>(target.complete_tiles) * tile_bytes;
            if (tile_offset > source.k.size() || tile_bytes > source.k.size() - tile_offset) return false;
            std::vector<std::uint8_t> decoded;
            if (!decode_boundary_tile(source.k.data() + tile_offset, tile_bytes,
                                      target.tail_tokens, decoded) || decoded.size() != tail_bytes) return false;
            std::memcpy(candidate.v.data() + sink_bytes, decoded.data(), tail_bytes);
        }
    }

    if (target.pooled_bytes > source.pooled.size()) return false;
    candidate.pooled.assign(source.pooled.begin(),
                            source.pooled.begin() + static_cast<std::ptrdiff_t>(target.pooled_bytes));
    if (!validate(candidate, requested_tokens, g, include_indexer)) return false;
    destination = std::move(candidate);
    return true;
}

} // namespace leones::kvarn::strata_snapshot
