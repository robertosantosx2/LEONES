// SPDX-License-Identifier: Apache-2.0
#include "kvarn_qsa_canonical_store.hpp"
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace leones::kvarn::qsa;

static void require(bool value, const std::string& message) {
    if (!value) throw std::runtime_error(message);
}
template<class F> static void require_throws(F fn, const std::string& message) {
    bool thrown = false;
    try { fn(); } catch (const std::exception&) { thrown = true; }
    require(thrown, message);
}

int main() {
    try {
        CanonicalGeometry g;
        const auto p = make_canonical_byte_plan(g);
        require(p.bytes_per_token_per_layer == 2048, "FP16 K/V bytes per token/layer");
        require(p.sink_bytes_per_layer == 262144, "sink bytes/layer");
        require(p.tail_capacity_bytes_per_layer == 260096, "127-token tail capacity/layer");
        require(p.record_bytes_per_layer == 65536, "canonical record bytes/layer");
        require(p.sink_bytes_all_layers == 2621440, "all-layer sink bytes");
        require(p.tail_capacity_bytes_all_layers == 2600960, "all-layer tail capacity");
        require(p.record_bytes_all_layers == 655360, "one complete model tile across layers");

        CanonicalStore store(g);
        require(store.layer_count() == 10, "QSA layer count");
        require(store.allocated_sink_bytes() == 2621440, "allocated sink accounting");
        require(store.reserved_tail_bytes() == 2600960, "reserved tail accounting");
        require(store.record_bytes_per_complete_model_tile() == 655360, "record accounting");
        require(store.layer(0).sink_size() == 262144, "sink allocated per layer");
        require(store.layer(0).tail_capacity_bytes() == 260096, "tail capacity per layer");

        std::vector<std::uint8_t> sink_patch(16, 0x5a);
        store.layer(0).write_sink(8, sink_patch);
        require(store.layer(0).sink()[8] == 0x5a && store.layer(0).sink()[23] == 0x5a,
                "sink write range");
        require_throws([&] { store.layer(0).write_sink(262140, sink_patch); },
                       "sink write rejects overflow");

        std::vector<std::uint8_t> tail(2048 * 127, 0x31);
        store.layer(0).replace_tail(tail);
        require(store.layer(0).tail_size() == tail.size(), "tail replacement");
        require_throws([&] { store.layer(0).replace_tail(std::vector<std::uint8_t>(260097, 0)); },
                       "tail rejects capacity overflow");
        require(store.layer(0).tail_size() == tail.size() && store.layer(0).tail()[0] == 0x31,
                "failed tail replacement preserves old staging");
        store.layer(0).replace_tail({});
        require(store.layer(0).tail_size() == 0, "tail can be cleared");

        std::vector<std::uint8_t> record(65536, 0xa5);
        require(store.layer(0).publish_tile(7, record) == 1, "first tile generation");
        require(store.layer(0).tile(7).record == record, "published record bytes");
        auto replacement = std::vector<std::uint8_t>(65536, 0x3c);
        require_throws([&] { store.layer(0).publish_tile(7, std::vector<std::uint8_t>(65535)); },
                       "reject malformed record size");
        require(store.layer(0).tile(7).generation == 1 &&
                store.layer(0).tile(7).record == record,
                "failed publication preserves canonical record");
        require(store.layer(0).publish_tile(7, replacement) == 2, "republish increments generation");
        require(store.layer(0).tile(7).record == replacement, "republish swaps complete record");
        require(store.layer(1).tile_count() == 0, "layers have independent tile maps");
        require_throws([&] { (void)store.layer(10); }, "reject invalid layer index");
        require_throws([&] { (void)store.layer(0).tile(99); }, "reject missing tile");

        CanonicalGeometry invalid = g;
        invalid.group_tokens = 0;
        require_throws([&] { (void)make_canonical_byte_plan(invalid); },
                       "reject zero group geometry");
        invalid = g;
        invalid.max_tail_tokens = invalid.group_tokens;
        require_throws([&] { (void)make_canonical_byte_plan(invalid); },
                       "tail must remain shorter than tile");
        invalid = g;
        invalid.record_bytes_per_head = 32769;
        require_throws([&] { (void)make_canonical_byte_plan(invalid); },
                       "reject record size inconsistent with K4V2 geometry");
        invalid = g;
        invalid.fp16_element_bytes = 4;
        require_throws([&] { (void)make_canonical_byte_plan(invalid); },
                       "reject non-FP16 staging element size");
        invalid = g;
        invalid.head_dim = 258;
        require_throws([&] { (void)make_canonical_byte_plan(invalid); },
                       "reject K4V2 dimension not divisible by V packing width");
        invalid = g;
        invalid.qsa_layers = std::numeric_limits<std::size_t>::max();
        require_throws([&] { (void)make_canonical_byte_plan(invalid); },
                       "reject size overflow");

        std::cout << "KVarN canonical store allocator: PASS\n"
                  << "sink_bytes_all_layers=" << store.allocated_sink_bytes() << "\n"
                  << "tail_capacity_all_layers=" << store.reserved_tail_bytes() << "\n"
                  << "record_bytes_per_model_tile=" << store.record_bytes_per_complete_model_tile() << "\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "KVarN canonical store allocator: FAIL: " << e.what() << "\n";
        return 1;
    }
}
