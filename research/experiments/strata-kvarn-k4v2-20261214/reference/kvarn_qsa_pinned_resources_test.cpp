// SPDX-License-Identifier: Apache-2.0
#include "kvarn_qsa_pinned_resources.hpp"

#include <cstdlib>
#include <cstdint>
#include <iostream>
#include <memory>
#include <set>
#include <vector>

using namespace leones::kvarn::qsa;
using namespace leones::kvarn::qsa::pinned;

#define CHECK(expr) do { if (!(expr)) { \
    std::cerr << "CHECK failed: " #expr << " at " << __FILE__ << ':' << __LINE__ << '\n'; \
    std::abort(); \
} } while (false)

struct FakeState {
    int alloc_calls = 0;
    int free_calls = 0;
    int map_calls = 0;
    int unmap_calls = 0;
    int register_calls = 0;
    int unregister_calls = 0;
    int get_calls = 0;
    std::set<int> fail_alloc;
    std::set<int> fail_map;
    std::set<int> fail_register;
    std::set<int> fail_get;
};

static std::shared_ptr<BackendOps> fake_ops(const std::shared_ptr<FakeState>& state) {
    auto ops = std::make_shared<BackendOps>();
    ops->cuda_host_alloc_mapped = [state](std::size_t n) -> void* {
        const int call = ++state->alloc_calls;
        if (state->fail_alloc.count(call)) return nullptr;
        return new std::uint8_t[n];
    };
    ops->cuda_free_host = [state](void* p) {
        ++state->free_calls;
        delete[] static_cast<std::uint8_t*>(p);
    };
    ops->anonymous_map = [state](std::size_t n) -> void* {
        const int call = ++state->map_calls;
        if (state->fail_map.count(call)) return nullptr;
        return new std::uint8_t[n];
    };
    ops->cuda_host_register_mapped = [state](void*, std::size_t) {
        const int call = ++state->register_calls;
        return state->fail_register.count(call) == 0;
    };
    ops->cuda_host_unregister = [state](void*, std::size_t) {
        ++state->unregister_calls;
    };
    ops->anonymous_unmap = [state](void* p, std::size_t) {
        ++state->unmap_calls;
        delete[] static_cast<std::uint8_t*>(p);
    };
    ops->cuda_host_get_device_pointer = [state](void* p) -> void* {
        const int call = ++state->get_calls;
        return state->fail_get.count(call) ? nullptr : p;
    };
    return ops;
}

static void test_cuda_host_alloc_first_and_release() {
    auto state = std::make_shared<FakeState>();
    {
        auto region = PinnedRegion::create(fake_ops(state), 4096, Preference::host_alloc_first);
        CHECK(region.has_value());
        CHECK(region->backing() == Backing::cuda_host_alloc);
        CHECK(region->bytes() == 4096);
        CHECK(region->cpu() != nullptr && region->device() == region->cpu());
        CHECK(state->alloc_calls == 1 && state->get_calls == 1);
        CHECK(state->map_calls == 0 && state->register_calls == 0);
    }
    CHECK(state->free_calls == 1);
    CHECK(state->unregister_calls == 0 && state->unmap_calls == 0);
}

static void test_register_fallback_and_register_first() {
    {
        auto state = std::make_shared<FakeState>();
        state->fail_alloc.insert(1);
        {
            auto region = PinnedRegion::create(fake_ops(state), 8192, Preference::host_alloc_first);
            CHECK(region.has_value() && region->backing() == Backing::mmap_registered);
            CHECK(state->alloc_calls == 1 && state->map_calls == 1);
            CHECK(state->register_calls == 1 && state->get_calls == 1);
        }
        CHECK(state->unregister_calls == 1 && state->unmap_calls == 1);
    }
    {
        auto state = std::make_shared<FakeState>();
        state->fail_register.insert(1);
        {
            auto region = PinnedRegion::create(fake_ops(state), 1024, Preference::register_first);
            CHECK(region.has_value() && region->backing() == Backing::cuda_host_alloc);
            CHECK(state->map_calls == 1 && state->register_calls == 1);
            CHECK(state->unmap_calls == 1);
            CHECK(state->alloc_calls == 1);
        }
        CHECK(state->free_calls == 1);
    }
}

static void test_device_alias_failure_rolls_back_before_fallback() {
    auto state = std::make_shared<FakeState>();
    state->fail_get.insert(1);
    {
        auto region = PinnedRegion::create(fake_ops(state), 2048, Preference::host_alloc_first);
        CHECK(region.has_value() && region->backing() == Backing::mmap_registered);
        CHECK(state->free_calls == 1);
        CHECK(state->register_calls == 1 && state->get_calls == 2);
    }
    CHECK(state->unregister_calls == 1 && state->unmap_calls == 1);

    auto failed = std::make_shared<FakeState>();
    failed->fail_get.insert(1);
    failed->fail_get.insert(2);
    const auto none = PinnedRegion::create(fake_ops(failed), 2048, Preference::host_alloc_first);
    CHECK(!none.has_value());
    CHECK(failed->free_calls == 1);
    CHECK(failed->unregister_calls == 1 && failed->unmap_calls == 1);
}

static void test_ten_layer_resource_plan_and_release() {
    auto state = std::make_shared<FakeState>();
    SessionResources resources;
    CanonicalGeometry geometry;
    CHECK(resources.create(geometry, 2, fake_ops(state), Preference::host_alloc_only));
    CHECK(resources.layer_count() == 10 && resources.max_tiles() == 2);
    CHECK(resources.layer(0).allocation.bytes() == 653312);
    CHECK(resources.layer(0).sink_bytes == 262144);
    CHECK(resources.layer(0).fp16_tail_bytes == 260096);
    CHECK(resources.layer(0).canonical_records_bytes == 131072);
    CHECK(resources.layer(0).sink_offset == 0);
    CHECK(resources.layer(0).fp16_tail_offset == 262144);
    CHECK(resources.layer(0).canonical_records_offset == 522240);
    CHECK(resources.layer(0).sink_cpu() == resources.layer(0).allocation.cpu());
    CHECK(resources.layer(0).canonical_records_device() ==
          static_cast<std::uint8_t*>(resources.layer(0).allocation.device()) + 522240);
    CHECK(resources.allocated_bytes() == 6533120);
    CHECK(state->alloc_calls == 10 && state->get_calls == 10);
    CHECK(state->map_calls == 0 && state->register_calls == 0);

    // Reinitialization cannot silently free an active set; the owner must
    // explicitly drain and release before creating a replacement.
    CHECK(!resources.create(geometry, 1, fake_ops(state), Preference::host_alloc_only));
    CHECK(resources.layer_count() == 10 && resources.allocated_bytes() == 6533120);
    resources.release_after_external_drain();
    CHECK(resources.layer_count() == 0 && resources.allocated_bytes() == 0);
    CHECK(state->free_calls == 10);
    resources.release_after_external_drain();
    CHECK(state->free_calls == 10);
}

static void test_partial_session_construction_rolls_back() {
    auto state = std::make_shared<FakeState>();
    state->fail_alloc.insert(6); // five layer allocations succeed; the sixth fails
    SessionResources resources;
    CanonicalGeometry geometry;
    CHECK(!resources.create(geometry, 2, fake_ops(state), Preference::host_alloc_only));
    CHECK(resources.layer_count() == 0);
    CHECK(resources.allocated_bytes() == 0);
    CHECK(state->alloc_calls == 6);
    CHECK(state->free_calls == 5);
    CHECK(state->map_calls == 0 && state->register_calls == 0);
}


static void test_platform_specific_backend_surface() {
    int frees = 0;
    auto ops = std::make_shared<BackendOps>();
    ops->cuda_host_alloc_mapped = [](std::size_t n) -> void* { return new std::uint8_t[n]; };
    ops->cuda_free_host = [&frees](void* p) {
        ++frees;
        delete[] static_cast<std::uint8_t*>(p);
    };
    ops->cuda_host_get_device_pointer = [](void* p) -> void* { return p; };
    {
        auto region = PinnedRegion::create(ops, 512, Preference::host_alloc_only);
        CHECK(region.has_value() && region->bytes() == 512);
    }
    CHECK(frees == 1);
}

static void test_invalid_geometry_and_overflow_fail_before_allocation() {
    auto state = std::make_shared<FakeState>();
    SessionResources resources;
    CanonicalGeometry geometry;
    geometry.head_dim = 258;
    CHECK(!resources.create(geometry, 2, fake_ops(state), Preference::host_alloc_only));
    CHECK(state->alloc_calls == 0);
    geometry = CanonicalGeometry{};
    CHECK(!resources.create(geometry, static_cast<std::size_t>(-1),
                            fake_ops(state), Preference::host_alloc_only));
    CHECK(state->alloc_calls == 0);
}

int main() {
    test_cuda_host_alloc_first_and_release();
    test_register_fallback_and_register_first();
    test_device_alias_failure_rolls_back_before_fallback();
    test_ten_layer_resource_plan_and_release();
    test_partial_session_construction_rolls_back();
    test_platform_specific_backend_surface();
    test_invalid_geometry_and_overflow_fail_before_allocation();
    std::cout << "KVarN mapped-pinned resource lifecycle: PASS\n";
    return 0;
}
