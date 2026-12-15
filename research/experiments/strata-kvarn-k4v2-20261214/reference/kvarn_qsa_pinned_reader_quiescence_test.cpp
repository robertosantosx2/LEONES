// SPDX-License-Identifier: Apache-2.0
#include "kvarn_qsa_pinned_reader_quiescence.hpp"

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

static void test_tile_scoped_readers_and_generation_visibility() {
    SessionResources resources;
    CanonicalGeometry geometry;
    CHECK(resources.create(geometry, 2, fake_ops(), Preference::host_alloc_only));
    {
        QuiescentCanonicalStore store(resources);
        CHECK(store.layer_count() == 10);
        const std::vector<std::uint8_t> record0(65536, 0x11);
        const std::vector<std::uint8_t> record1(65536, 0x22);
        CHECK(store.try_publish(0, 0, record0));
        CHECK(store.try_publish(0, 1, record1));
        CHECK(store.try_publish(9, 0, record0));

        auto first = store.begin_read(0, 0);
        auto second = store.begin_read(0, 0);
        CHECK(first.generation() == 1 && second.generation() == 1);
        CHECK(store.active_readers_total() == 2);
        CHECK(store.active_readers(0, 0) == 2);
        const auto pinned = store.read(first);
        CHECK(pinned.generation == 1 && pinned.data[0] == 0x11);

        CHECK(!store.try_publish(0, 0, record1));
        CHECK(store.try_publish(0, 1, record0)); // unrelated tile remains independent
        CHECK(store.try_publish(1, 0, record1)); // unrelated layer remains independent
        CHECK(!store.try_begin_maintenance().active());

        auto moved = std::move(first);
        CHECK(!first.active() && moved.active());
        moved.release();
        CHECK(store.active_readers(0, 0) == 1);
        CHECK(!store.try_publish(0, 0, record1));
        second.release();
        CHECK(store.active_readers_total() == 0);
        CHECK(store.try_publish(0, 0, record1));
        auto next = store.begin_read(0, 0);
        const auto current = store.read(next);
        CHECK(current.generation == 2 && current.data[0] == 0x22);
        next.release();
    }
    resources.release_after_external_drain();
}

static void test_global_maintenance_blocks_all_layers() {
    SessionResources resources;
    CanonicalGeometry geometry;
    CHECK(resources.create(geometry, 1, fake_ops(), Preference::host_alloc_only));
    {
        QuiescentCanonicalStore store(resources);
        const std::vector<std::uint8_t> record(65536, 0x5a);
        CHECK(store.try_publish(9, 0, record));
        auto lease = store.begin_read(9, 0);
        auto blocked = store.try_begin_maintenance();
        CHECK(!blocked.active());
        lease.release();

        auto maintenance = store.try_begin_maintenance();
        CHECK(maintenance.active());
        CHECK(store.maintenance_active());
        CHECK(!store.try_publish(0, 0, record));
        bool read_blocked = false;
        try { (void)store.begin_read(9, 0); }
        catch (const std::logic_error&) { read_blocked = true; }
        CHECK(read_blocked);
        maintenance.release();
        CHECK(!store.maintenance_active());
        CHECK(store.try_publish(0, 0, record));
    }
    resources.release_after_external_drain();
}

static void test_lease_generation_and_owner_validation() {
    SessionResources resources;
    CanonicalGeometry geometry;
    CHECK(resources.create(geometry, 1, fake_ops(), Preference::host_alloc_only));
    {
        QuiescentCanonicalStore store(resources);
        const std::vector<std::uint8_t> record(65536, 0x33);
        CHECK(store.try_publish(2, 0, record));
        auto lease = store.begin_read(2, 0);
        bool foreign = false;
        {
            SessionResources other_resources;
            CHECK(other_resources.create(geometry, 1, fake_ops(), Preference::host_alloc_only));
            {
                QuiescentCanonicalStore other(other_resources);
                try { (void)other.read(lease); }
                catch (const std::invalid_argument&) { foreign = true; }
            }
            other_resources.release_after_external_drain();
        }
        CHECK(foreign);
        lease.release();
    }
    resources.release_after_external_drain();
}

int main() {
    test_tile_scoped_readers_and_generation_visibility();
    test_global_maintenance_blocks_all_layers();
    test_lease_generation_and_owner_validation();
    std::cout << "KVarN pinned canonical reader quiescence: PASS\n";
    return 0;
}
