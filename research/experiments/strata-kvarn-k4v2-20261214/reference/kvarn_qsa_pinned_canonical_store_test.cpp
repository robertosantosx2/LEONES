// SPDX-License-Identifier: Apache-2.0
#include "kvarn_qsa_pinned_canonical_store.hpp"

#include <cstdlib>
#include <cstdint>
#include <iostream>
#include <memory>
#include <vector>

using namespace leones::kvarn::qsa;
using namespace leones::kvarn::qsa::pinned;

#define CHECK(expr) do { if (!(expr)) { \
    std::cerr << "CHECK failed: " #expr << " at " << __FILE__ << ':' << __LINE__ << '\n'; \
    std::abort(); \
} } while (false)

static std::shared_ptr<BackendOps> fake_ops() {
    auto ops = std::make_shared<BackendOps>();
    ops->cuda_host_alloc_mapped = [](std::size_t n) -> void* { return new std::uint8_t[n]; };
    ops->cuda_free_host = [](void* p) { delete[] static_cast<std::uint8_t*>(p); };
    ops->cuda_host_get_device_pointer = [](void* p) -> void* { return p; };
    return ops;
}

static void test_pinned_backing_and_per_layer_generations() {
    SessionResources resources;
    CanonicalGeometry geometry;
    CHECK(resources.create(geometry, 3, fake_ops(), Preference::host_alloc_only));
    {
        CanonicalPinnedStore store(resources);
        CHECK(store.layer_count() == 10);
        auto& layer0 = store.layer(0);
        auto& layer1 = store.layer(1);
        CHECK(layer0.tile_count() == 0 && layer0.tail_tokens() == 0);

        const std::vector<std::uint8_t> sink_patch(32, 0x5a);
        layer0.write_sink(16, sink_patch);
        CHECK(layer0.sink_data()[16] == 0x5a);
        CHECK(layer0.sink_data()[47] == 0x5a);

        const std::vector<std::uint8_t> tail(127 * 2048, 0x31);
        layer0.replace_tail(tail, 127);
        CHECK(layer0.tail_tokens() == 127);
        CHECK(layer0.tail_data()[0] == 0x31);
        CHECK(layer0.tail_data()[tail.size() - 1] == 0x31);
        layer0.replace_tail({}, 0);
        CHECK(layer0.tail_tokens() == 0);

        const std::vector<std::uint8_t> first(65536, 0xa5);
        CHECK(layer0.publish_tile(0, first) == 1);
        auto view = layer0.tile(0);
        CHECK(view.bytes == 65536 && view.generation == 1);
        CHECK(view.data[0] == 0xa5 && view.data[view.bytes - 1] == 0xa5);
        const auto* expected_base =
            static_cast<const std::uint8_t*>(resources.layer(0).allocation.cpu()) +
            resources.layer(0).canonical_records_offset;
        CHECK(view.data == expected_base);

        const std::vector<std::uint8_t> second(65536, 0x3c);
        CHECK(layer0.publish_tile(1, second) == 1);
        CHECK(layer0.tile_count() == 2);
        CHECK(layer0.tile(1).data[0] == 0x3c);

        const std::vector<std::uint8_t> replacement(65536, 0x7e);
        CHECK(layer0.publish_tile(0, replacement) == 2);
        view = layer0.tile(0);
        CHECK(view.generation == 2 && view.data[0] == 0x7e);
        CHECK(layer1.tile_count() == 0);

        bool bad_size = false;
        try { layer0.publish_tile(2, std::vector<std::uint8_t>(65535, 0)); }
        catch (const std::invalid_argument&) { bad_size = true; }
        CHECK(bad_size && layer0.tile_count() == 2);

        bool gap = false;
        try { layer0.publish_tile(3, replacement); }
        catch (const std::out_of_range&) { gap = true; }
        CHECK(gap && layer0.tile_count() == 2);

        bool bad_tail = false;
        try { layer0.replace_tail(std::vector<std::uint8_t>(2047, 0), 1); }
        catch (const std::invalid_argument&) { bad_tail = true; }
        CHECK(bad_tail && layer0.tail_tokens() == 127);
    }
    resources.release_after_external_drain();
    CHECK(resources.layer_count() == 0);
}

static void test_fixed_capacity_and_layer_bounds() {
    SessionResources resources;
    CanonicalGeometry geometry;
    CHECK(resources.create(geometry, 1, fake_ops(), Preference::host_alloc_only));
    {
        CanonicalPinnedStore store(resources);
        auto& layer = store.layer(0);
        const std::vector<std::uint8_t> record(65536, 0x42);
        CHECK(layer.publish_tile(0, record) == 1);
        bool full = false;
        try { layer.publish_tile(1, record); }
        catch (const std::out_of_range&) { full = true; }
        CHECK(full && layer.tile_count() == 1);

        bool bad_layer = false;
        try { (void)store.layer(10); }
        catch (const std::out_of_range&) { bad_layer = true; }
        CHECK(bad_layer);
    }
    resources.release_after_external_drain();
}

int main() {
    test_pinned_backing_and_per_layer_generations();
    test_fixed_capacity_and_layer_bounds();
    std::cout << "KVarN pinned canonical store: PASS\n";
    return 0;
}
