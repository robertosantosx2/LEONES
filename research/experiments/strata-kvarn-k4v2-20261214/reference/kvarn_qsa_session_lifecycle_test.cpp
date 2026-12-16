// SPDX-License-Identifier: Apache-2.0
#include "kvarn_qsa_session_lifecycle.hpp"
#include "kvarn_strata_session_snapshot_adapter.hpp"

#include <cstdlib>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <tuple>
#include <vector>

using namespace leones::kvarn::qsa::session;

static_assert(std::tuple_size<
    leones::kvarn::strata_session_snapshot::LayerBytesT<12>>::value == 12,
    "snapshot adapter layer extent must follow the selected QSA geometry");

#define CHECK(expr) do { if (!(expr)) { \
    std::cerr << "CHECK failed: " #expr << " at " << __FILE__ << ':' << __LINE__ << '\n'; \
    std::abort(); \
} } while (false)

static Tokens sequence(std::size_t begin, std::size_t count) {
    Tokens out;
    for (std::size_t i = 0; i < count; ++i) out.push_back(begin + i);
    return out;
}

static LayerEncoder encoder(bool fail_last = false) {
    return [fail_last](std::size_t layer, std::size_t tile,
                       const Tokens& tokens, Record& out) {
        if (fail_last && layer == kLayers - 1) return false;
        if (tokens.size() != kGroupTokens) return false;
        out.assign(kLayerTileBytes,
                   static_cast<std::uint8_t>((layer * 17 + tile) & 0xff));
        return true;
    };
}

static void append(SessionLifecycleModel& model, std::size_t start, std::size_t count) {
    model.append_draft(sequence(start, count));
    model.accept_pending(encoder());
}

static void test_rejected_draft_and_chunk_partitions() {
    {
        SessionLifecycleModel m;
        m.append_draft(sequence(0, 127));
        m.reject_pending();
        CHECK(m.accepted_tokens() == 0 && m.pending_tokens() == 0);
        append(m, 0, 127);
        CHECK(m.complete_tiles() == 0 && m.tail_tokens() == 127);
        append(m, 127, 1);
        CHECK(m.complete_tiles() == 1 && m.tail_tokens() == 0);
    }
    {
        SessionLifecycleModel m;
        append(m, 0, 64);
        append(m, 64, 64);
        CHECK(m.complete_tiles() == 1 && m.accepted_tokens() == 128);
    }
    {
        SessionLifecycleModel m;
        append(m, 0, 129);
        append(m, 129, 127);
        CHECK(m.complete_tiles() == 2 && m.accepted_tokens() == 256);
    }
    {
        SessionLifecycleModel m;
        append(m, 0, 400);
        CHECK(m.complete_tiles() == 3 && m.tail_tokens() == 16);
        CHECK(m.accepted_tokens() == 400);
    }
}

static void test_late_layer_failure_is_atomic_and_retryable() {
    SessionLifecycleModel m;
    m.append_draft(sequence(0, 256));
    bool failed = false;
    try {
        m.accept_pending(encoder(true));
    } catch (const std::runtime_error&) {
        failed = true;
    }
    CHECK(failed);
    CHECK(m.accepted_tokens() == 0);
    CHECK(m.complete_tiles() == 0);
    CHECK(m.tail_tokens() == 0);
    CHECK(m.pending_tokens() == 256);
    for (std::size_t layer = 0; layer < kLayers; ++layer) {
        bool missing = false;
        try { (void)m.generation(layer, 0); }
        catch (const std::out_of_range&) { missing = true; }
        CHECK(missing);
    }
    m.accept_pending(encoder());
    CHECK(m.accepted_tokens() == 256 && m.complete_tiles() == 2);
    for (std::size_t layer = 0; layer < kLayers; ++layer) {
        CHECK(m.generation(layer, 0) == 1);
        CHECK(m.generation(layer, 1) == 1);
    }
}

static void test_aggregate_layout_and_layer_residency() {
    SessionLifecycleModel m;
    append(m, 0, 128);
    append(m, 128, 128);
    for (std::size_t layer = 0; layer < kLayers; ++layer) {
        m.refill(layer, 0, 3, [](std::size_t l, const Record& canonical,
                                std::size_t page, Record& lane) {
            CHECK(canonical.size() == kLayerTileBytes && page == 3);
            lane.assign(16, static_cast<std::uint8_t>(l));
            return true;
        });
    }
    {
        auto lease = m.begin_read(9, 0);
        CHECK(m.read_resident(lease, 3).front() == 9);
        CHECK(m.active_readers() == 1);
        CHECK(!m.begin_maintenance());
    }
    CHECK(m.active_readers() == 0);
    CHECK(m.begin_maintenance());
    const Snapshot snap = m.capture();
    CHECK(snap.aggregate_records.size() == 2 * kAggregateTileBytes);
    CHECK(snap.aggregate_records.size() == 2 * 655360);
    for (std::size_t tile = 0; tile < 2; ++tile) {
        for (std::size_t layer = 0; layer < kLayers; ++layer) {
            const std::size_t offset = tile * kAggregateTileBytes + layer * kLayerTileBytes;
            CHECK(snap.aggregate_records[offset] ==
                   static_cast<std::uint8_t>((layer * 17 + tile) & 0xff));
        }
    }
    m.end_maintenance();
    // A speculative FP16 staging view for tile 2 must disappear when all
    // ten layer records for that tile are atomically published.
    append(m, 256, 127);
    for (std::size_t layer = 0; layer < kLayers; ++layer)
        m.cache_staging_lane(layer, 2, 3, Record(8, static_cast<std::uint8_t>(layer)));
    append(m, 383, 1);
    for (std::size_t layer = 0; layer < kLayers; ++layer)
        CHECK(m.resident_pages(layer, 2) == 0);
}

static Snapshot make_three_tile_snapshot() {
    SessionLifecycleModel source;
    append(source, 0, 384);
    CHECK(source.begin_maintenance());
    Snapshot snap = source.capture();
    source.end_maintenance();
    return snap;
}

static void test_snapshot_restore_and_prefix_boundaries() {
    const Snapshot snap = make_three_tile_snapshot();
    CHECK(snap.aggregate_records.size() == 3 * kAggregateTileBytes);

    const std::size_t prefixes[] = {127, 128, 129, 255, 256, 257};
    for (const std::size_t prefix_tokens : prefixes) {
        SessionLifecycleModel restored;
        CHECK(restored.begin_maintenance());
        std::size_t decoded_layers = 0;
        const bool ok = restored.restore_prefix(
            snap, prefix_tokens,
            [&decoded_layers](std::size_t layer, const Record& tile,
                              std::size_t leading, Record& fp16) {
                CHECK(tile.size() == kLayerTileBytes);
                CHECK(leading > 0 && leading < kGroupTokens);
                ++decoded_layers;
                fp16.assign(leading * kFp16BytesPerTokenPerLayer, static_cast<std::uint8_t>(layer));
                return true;
            });
        CHECK(ok);
        CHECK(restored.accepted_tokens() == prefix_tokens);
        CHECK(restored.complete_tiles() == prefix_tokens / kGroupTokens);
        CHECK(restored.tail_tokens() == prefix_tokens % kGroupTokens);
        const bool needs_decode = (prefix_tokens % kGroupTokens) != 0;
        CHECK(decoded_layers == (needs_decode ? kLayers : 0));
        restored.end_maintenance();
    }

    SessionLifecycleModel prefix_failure;
    append(prefix_failure, 0, 128);
    CHECK(prefix_failure.begin_maintenance());
    const bool prefix_ok = prefix_failure.restore_prefix(
        snap, 129,
        [](std::size_t layer, const Record&, std::size_t leading, Record& fp16) {
            if (layer == kLayers - 1) return false;
            fp16.assign(leading * kFp16BytesPerTokenPerLayer,
                        static_cast<std::uint8_t>(layer));
            return true;
        });
    CHECK(!prefix_ok);
    CHECK(prefix_failure.accepted_tokens() == 128);
    CHECK(prefix_failure.complete_tiles() == 1);
    CHECK(prefix_failure.generation(0, 0) == 1);
    prefix_failure.end_maintenance();

    SessionLifecycleModel target;
    append(target, 0, 128);
    const auto before = target.accepted_tokens();
    CHECK(target.begin_maintenance());
    Snapshot corrupt = snap;
    corrupt.aggregate_records.pop_back();
    CHECK(!target.restore(corrupt));
    CHECK(target.accepted_tokens() == before);
    CHECK(target.restore(snap));
    CHECK(target.accepted_tokens() == 384 && target.complete_tiles() == 3);
    for (std::size_t layer = 0; layer < kLayers; ++layer) {
        CHECK(target.generation(layer, 2) == 1);
        CHECK(target.resident_pages(layer, 0) == 0);
    }
    target.end_maintenance();
}


static void test_fp16_incomplete_tail_snapshot() {
    SessionLifecycleModel source;
    append(source, 0, 400);
    for (std::size_t layer = 0; layer < kLayers; ++layer)
        source.set_fp16_tail_payload(
            layer, Record(16 * kFp16BytesPerTokenPerLayer, static_cast<std::uint8_t>(layer)));
    CHECK(source.begin_maintenance());
    const Snapshot snap = source.capture();
    source.end_maintenance();
    CHECK(snap.tail.size() == 16);
    for (std::size_t layer = 0; layer < kLayers; ++layer)
        CHECK(snap.fp16_tail_by_layer[layer].size() == 16 * kFp16BytesPerTokenPerLayer);

    SessionLifecycleModel restored;
    CHECK(restored.begin_maintenance());
    CHECK(restored.restore_prefix(snap, 385, {}));
    CHECK(restored.accepted_tokens() == 385);
    CHECK(restored.tail_tokens() == 1);
    const Snapshot prefix = restored.capture();
    for (std::size_t layer = 0; layer < kLayers; ++layer)
        CHECK(prefix.fp16_tail_by_layer[layer].size() == kFp16BytesPerTokenPerLayer);
    restored.end_maintenance();
}

static void test_snapshot_blocked_by_any_layer_reader() {
    SessionLifecycleModel m;
    append(m, 0, 128);
    auto lease = m.begin_read(7, 0);
    CHECK(!m.begin_maintenance());
    m.append_draft(sequence(128, 128));
    bool publication_blocked = false;
    try { m.accept_pending(encoder()); }
    catch (const std::logic_error&) { publication_blocked = true; }
    CHECK(publication_blocked);
    CHECK(m.accepted_tokens() == 128 && m.pending_tokens() == 128);
    lease.release();
    CHECK(m.accept_pending(encoder()) == 1);
    CHECK(m.accepted_tokens() == 256);
    CHECK(m.begin_maintenance());
    const auto snap = m.capture();
    CHECK(snap.aggregate_records.size() == 2 * kAggregateTileBytes);
    m.end_maintenance();
}

template <std::size_t Layers>
static void test_parameterized_layer_geometry() {
    SessionLifecycleModelFor<Layers> model;
    model.append_draft(sequence(0, 256));
    const auto committed = model.accept_pending(
        [](std::size_t layer, std::size_t tile, const Tokens& tokens, Record& out) {
            if (tokens.size() != kGroupTokens) return false;
            out.assign(kLayerTileBytes,
                       static_cast<std::uint8_t>((layer * 13 + tile) & 0xff));
            return true;
        });
    CHECK(committed == 2);
    CHECK(model.complete_tiles() == 2);
    for (std::size_t layer = 0; layer < Layers; ++layer) {
        CHECK(model.generation(layer, 0) == 1);
        CHECK(model.generation(layer, 1) == 1);
    }
    CHECK(model.begin_maintenance());
    const SnapshotT<Layers> snapshot = model.capture();
    CHECK(snapshot.fp16_tail_by_layer.size() == Layers);
    CHECK(snapshot.aggregate_records.size() ==
          2 * kAggregateTileBytesFor<Layers>);
    model.end_maintenance();

    SessionLifecycleModelFor<Layers> restored;
    CHECK(restored.begin_maintenance());
    CHECK(restored.restore(snapshot));
    CHECK(restored.accepted_tokens() == 256);
    CHECK(restored.complete_tiles() == 2);
    for (std::size_t layer = 0; layer < Layers; ++layer)
        CHECK(restored.generation(layer, 1) == 1);
    restored.end_maintenance();
}

int main() {
    test_parameterized_layer_geometry<1>();
    test_parameterized_layer_geometry<2>();
    test_parameterized_layer_geometry<10>();
    test_parameterized_layer_geometry<12>();
    test_rejected_draft_and_chunk_partitions();
    test_late_layer_failure_is_atomic_and_retryable();
    test_aggregate_layout_and_layer_residency();
    test_snapshot_restore_and_prefix_boundaries();
    test_fp16_incomplete_tail_snapshot();
    test_snapshot_blocked_by_any_layer_reader();
    std::cout << "KVarN geometry-parameterized session lifecycle: PASS\n";
    return 0;
}
