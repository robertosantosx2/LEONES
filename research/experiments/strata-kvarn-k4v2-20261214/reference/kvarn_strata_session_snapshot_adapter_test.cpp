// SPDX-License-Identifier: Apache-2.0
#include "kvarn_strata_session_snapshot_adapter.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace leones::kvarn::strata_session_snapshot;
namespace qsa = leones::kvarn::qsa::session;
namespace parts = leones::kvarn::strata_snapshot;

#define CHECK(expr) do { if (!(expr)) { \
    std::cerr << "CHECK failed: " #expr << " at " << __FILE__ << ':' << __LINE__ << '\n'; \
    std::abort(); \
} } while (false)

static std::vector<std::uint8_t> pattern(std::size_t n, std::uint8_t value) {
    return std::vector<std::uint8_t>(n, value);
}

static qsa::Snapshot fixture_snapshot(std::size_t post_sink_tokens) {
    qsa::Snapshot out;
    out.accepted_tokens = post_sink_tokens;
    out.complete_tiles = post_sink_tokens / qsa::kGroupTokens;
    out.tail = qsa::Tokens(post_sink_tokens % qsa::kGroupTokens, 77);
    out.aggregate_records.resize(out.complete_tiles * kAggregateTileBytes);
    for (std::size_t tile = 0; tile < out.complete_tiles; ++tile) {
        for (std::size_t layer = 0; layer < kQsaLayers; ++layer) {
            const std::size_t offset = tile * kAggregateTileBytes + layer * kLayerTileBytes;
            const auto value = static_cast<std::uint8_t>(tile * kQsaLayers + layer + 1);
            std::fill(out.aggregate_records.begin() + static_cast<std::ptrdiff_t>(offset),
                      out.aggregate_records.begin() +
                          static_cast<std::ptrdiff_t>(offset + kLayerTileBytes), value);
        }
    }
    for (std::size_t layer = 0; layer < kQsaLayers; ++layer)
        out.fp16_tail_by_layer[layer] =
            pattern(out.tail.size() * qsa::kFp16BytesPerTokenPerLayer,
                    static_cast<std::uint8_t>(layer + 31));
    return out;
}

static LayerBytes sink_fixture() {
    LayerBytes out;
    const std::size_t bytes = parts::kSinkTokens * parts::kKvHeads *
                              2 * parts::kHeadDim * parts::kFp16Bytes;
    for (std::size_t layer = 0; layer < kQsaLayers; ++layer)
        out[layer] = pattern(bytes, static_cast<std::uint8_t>(layer + 101));
    return out;
}

static LayerBytes pooled_fixture(const parts::Layout& layout) {
    LayerBytes out;
    for (std::size_t layer = 0; layer < kQsaLayers; ++layer)
        out[layer] = pattern(layout.pooled_bytes, static_cast<std::uint8_t>(layer + 151));
    return out;
}

static void test_export_import_round_trip() {
    parts::Geometry geometry;
    geometry.idx_dim = 64;
    constexpr std::uint64_t total_tokens = 385; // 128 sink + 256 packed + 1 FP16 tail
    const auto source = fixture_snapshot(total_tokens - parts::kSinkTokens);
    const auto sink = sink_fixture();
    parts::Layout layout;
    CHECK(parts::calculate_layout(total_tokens, geometry, true, layout));
    const auto pooled = pooled_fixture(layout);

    SessionParts image;
    CHECK(export_parts(image, source, total_tokens, sink, pooled, geometry, true));
    CHECK(image.committed_tokens == total_tokens);
    CHECK(image.qsa_layers.size() == kQsaLayers);
    for (std::size_t layer = 0; layer < kQsaLayers; ++layer) {
        const auto& p = image.qsa_layers[layer];
        CHECK(parts::validate(p, total_tokens, geometry, true));
        CHECK(p.k.size() == 2 * kLayerTileBytes);
        CHECK(p.v.size() == layout.staging_bytes);
        CHECK(p.k_scale.empty() && p.v_scale.empty());
        CHECK(p.k.front() == static_cast<std::uint8_t>(layer + 1));
        CHECK(p.k[kLayerTileBytes] == static_cast<std::uint8_t>(kQsaLayers + layer + 1));
        CHECK(p.v.front() == static_cast<std::uint8_t>(layer + 101));
        CHECK(p.v[p.v.size() - qsa::kFp16BytesPerTokenPerLayer] ==
              static_cast<std::uint8_t>(layer + 31));
        CHECK(p.pooled == pooled[layer]);
    }

    qsa::Snapshot restored;
    LayerBytes restored_sink, restored_pooled;
    CHECK(import_parts(image, total_tokens, source.tail, geometry, true,
                       restored, restored_sink, restored_pooled));
    CHECK(restored.accepted_tokens == source.accepted_tokens);
    CHECK(restored.complete_tiles == source.complete_tiles);
    CHECK(restored.tail == source.tail);
    CHECK(restored.aggregate_records == source.aggregate_records);
    CHECK(restored.fp16_tail_by_layer == source.fp16_tail_by_layer);
    CHECK(restored_sink == sink);
    CHECK(restored_pooled == pooled);
}

static void test_prefix_restore_across_all_layers() {
    parts::Geometry geometry;
    geometry.idx_dim = 64;
    constexpr std::uint64_t captured = 385;
    const auto source = fixture_snapshot(captured - parts::kSinkTokens);
    const auto sink = sink_fixture();
    parts::Layout layout;
    CHECK(parts::calculate_layout(captured, geometry, true, layout));
    const auto pooled = pooled_fixture(layout);
    SessionParts image;
    CHECK(export_parts(image, source, captured, sink, pooled, geometry, true));

    const std::uint64_t prefixes[] = {128, 129, 255, 256, 257, 384, 385};
    for (const auto requested : prefixes) {
        SessionParts restored;
        std::size_t decoded = 0;
        const bool ok = restore_prefix(
            restored, image, captured, requested, geometry, true,
            [&decoded, requested](std::size_t layer, const std::uint8_t* bytes, std::size_t size,
                                  std::uint64_t leading, std::vector<std::uint8_t>& fp16) {
                CHECK(size == kLayerTileBytes);
                CHECK(leading > 0 && leading < parts::kGroupTokens);
                ++decoded;
                fp16 = pattern(leading * qsa::kFp16BytesPerTokenPerLayer,
                               static_cast<std::uint8_t>(layer + 1));
                const std::uint64_t boundary_tile =
                    (requested - parts::kSinkTokens) / parts::kGroupTokens;
                CHECK(bytes[0] == static_cast<std::uint8_t>(boundary_tile * kQsaLayers + layer + 1));
                return true;
            });
        CHECK(ok);
        CHECK(restored.committed_tokens == requested);
        CHECK(restored.qsa_layers.size() == kQsaLayers);
        const std::uint64_t after_sink = requested - parts::kSinkTokens;
        const std::size_t expected_tiles = static_cast<std::size_t>(after_sink / parts::kGroupTokens);
        const std::size_t expected_tail = static_cast<std::size_t>(after_sink % parts::kGroupTokens);
        const bool needs_decode = expected_tail != 0 && expected_tiles < 2;
        CHECK(decoded == (needs_decode ? kQsaLayers : 0));
        for (const auto& layer : restored.qsa_layers) {
            parts::Layout prefix_layout;
            CHECK(parts::calculate_layout(requested, geometry, true, prefix_layout));
            CHECK(parts::validate(layer, requested, geometry, true));
            CHECK(layer.k.size() == prefix_layout.packed_bytes);
            CHECK(layer.v.size() == prefix_layout.staging_bytes);
        }
    }
}

static void test_late_layer_failure_and_invalid_part_are_atomic() {
    parts::Geometry geometry;
    geometry.idx_dim = 64;
    constexpr std::uint64_t captured = 385;
    const auto source = fixture_snapshot(captured - parts::kSinkTokens);
    const auto sink = sink_fixture();
    parts::Layout layout;
    CHECK(parts::calculate_layout(captured, geometry, true, layout));
    const auto pooled = pooled_fixture(layout);
    SessionParts image;
    CHECK(export_parts(image, source, captured, sink, pooled, geometry, true));

    SessionParts destination = image;
    const SessionParts before = destination;
    const bool ok = restore_prefix(
        destination, image, captured, 129, geometry, true,
        [](std::size_t layer, const std::uint8_t*, std::size_t, std::uint64_t leading,
           std::vector<std::uint8_t>& fp16) {
            if (layer == kQsaLayers - 1) return false;
            fp16 = pattern(leading * qsa::kFp16BytesPerTokenPerLayer,
                           static_cast<std::uint8_t>(layer));
            return true;
        });
    CHECK(!ok);
    CHECK(destination.committed_tokens == before.committed_tokens);
    CHECK(destination.qsa_layers.size() == before.qsa_layers.size());
    for (std::size_t layer = 0; layer < kQsaLayers; ++layer)
        CHECK(destination.qsa_layers[layer].k == before.qsa_layers[layer].k);

    SessionParts corrupt = image;
    corrupt.qsa_layers[9].k.pop_back();
    qsa::Snapshot restored;
    LayerBytes sink_out, pooled_out;
    CHECK(!import_parts(corrupt, captured, source.tail, geometry, true,
                        restored, sink_out, pooled_out));
}

template <std::size_t Layers>
static void test_variable_layer_snapshot_adapter() {
    parts::Geometry geometry;
    geometry.idx_dim = 64;
    constexpr std::uint64_t total_tokens = 256;
    qsa::SnapshotT<Layers> source;
    source.accepted_tokens = total_tokens - parts::kSinkTokens;
    source.complete_tiles = 1;
    source.aggregate_records.resize(qsa::kAggregateTileBytesFor<Layers>);
    for (std::size_t layer = 0; layer < Layers; ++layer) {
        const auto value = static_cast<std::uint8_t>(layer + 17);
        const auto begin = source.aggregate_records.begin() +
                           static_cast<std::ptrdiff_t>(layer * qsa::kLayerTileBytes);
        std::fill(begin, begin + static_cast<std::ptrdiff_t>(qsa::kLayerTileBytes), value);
    }

    parts::Layout layout;
    CHECK(parts::calculate_layout(total_tokens, geometry, true, layout));
    LayerBytesT<Layers> sink;
    LayerBytesT<Layers> pooled;
    const std::size_t sink_bytes = static_cast<std::size_t>(
        parts::kSinkTokens * geometry.heads * 2 * geometry.head_dim * parts::kFp16Bytes);
    for (std::size_t layer = 0; layer < Layers; ++layer) {
        sink[layer] = pattern(sink_bytes, static_cast<std::uint8_t>(layer + 71));
        pooled[layer] = pattern(layout.pooled_bytes, static_cast<std::uint8_t>(layer + 91));
    }

    SessionPartsT<Layers> image;
    CHECK(export_parts(image, source, total_tokens, sink, pooled, geometry, true));
    CHECK(image.qsa_layers.size() == Layers);
    CHECK(validate(image, total_tokens, geometry, true));
    SessionPartsT<Layers> wrong_layer_count = image;
    wrong_layer_count.qsa_layers.pop_back();
    CHECK(!validate(wrong_layer_count, total_tokens, geometry, true));
    for (std::size_t layer = 0; layer < Layers; ++layer) {
        CHECK(image.qsa_layers[layer].k.size() == qsa::kLayerTileBytes);
        CHECK(image.qsa_layers[layer].k.front() == static_cast<std::uint8_t>(layer + 17));
    }

    qsa::SnapshotT<Layers> restored;
    LayerBytesT<Layers> restored_sink;
    LayerBytesT<Layers> restored_pooled;
    CHECK(import_parts(image, total_tokens, source.tail, geometry, true,
                       restored, restored_sink, restored_pooled));
    CHECK(restored.aggregate_records == source.aggregate_records);
    CHECK(restored_sink == sink);
    CHECK(restored_pooled == pooled);
}

int main() {
    test_variable_layer_snapshot_adapter<1>();
    test_variable_layer_snapshot_adapter<2>();
    test_variable_layer_snapshot_adapter<10>();
    test_variable_layer_snapshot_adapter<12>();
    test_export_import_round_trip();
    test_prefix_restore_across_all_layers();
    test_late_layer_failure_and_invalid_part_are_atomic();
    std::cout << "KVarN ten-layer ConversationKv session adapter: PASS\n";
    return 0;
}
