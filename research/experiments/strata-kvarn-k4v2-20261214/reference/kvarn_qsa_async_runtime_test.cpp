// SPDX-License-Identifier: Apache-2.0
#include "kvarn_qsa_async_runtime.hpp"

#include <cstdlib>
#include <iostream>
#include <stdexcept>

using namespace leones::kvarn::qsa::async_runtime;

#define CHECK(expr) do { if (!(expr)) { \
    std::cerr << "CHECK failed: " #expr << " at " << __FILE__ << ':' << __LINE__ << std::endl; \
    std::abort(); \
} } while (false)

template<class F> static void throws(F&& f) {
    bool failed = false;
    try { f(); } catch (const std::exception&) { failed = true; }
    CHECK(failed);
}

static void finish(RuntimeCoordinator& c, const OperationKey& k) {
    c.encode_done(k);
    c.canonical_publish(k);
    c.begin_refill(k);
    c.refill_done(k);
    c.page_table_visible(k);
    throws([&] { c.abort(k); });
    c.attention_begin(k);
    c.attention_done(k);
    c.release_reader(k);
}

static void test_per_layer_streams_are_independent() {
    RuntimeCoordinator c;
    const auto a = c.begin_encode(0, 3, 1);
    const auto b = c.begin_encode(1, 3, 1);
    c.encode_done(a);
    c.canonical_publish(a);
    c.begin_refill(a);
    c.refill_done(a);
    c.page_table_visible(a);
    c.attention_begin(a);
    const auto replacement = c.begin_encode(0, 3, 2);
    c.encode_done(replacement);
    throws([&] { c.canonical_publish(replacement); });
    // Layer 1 can continue encoding/publication while layer 0 has a reader.
    c.encode_done(b);
    c.canonical_publish(b);
    c.begin_refill(b);
    c.refill_done(b);
    c.page_table_visible(b);
    c.attention_begin(b);
    CHECK(c.active_readers() == 2);
    CHECK(!c.try_begin_maintenance().active());
    c.attention_done(a);
    c.release_reader(a);
    c.canonical_publish(replacement);
    c.begin_refill(replacement);
    c.refill_done(replacement);
    c.page_table_visible(replacement);
    c.attention_begin(replacement);
    c.attention_done(replacement);
    c.release_reader(replacement);
    c.attention_done(b);
    c.release_reader(b);
    CHECK(c.inflight_operations() == 0);
    auto maintenance = c.try_begin_maintenance();
    CHECK(maintenance.active());
    throws([&] { (void)c.begin_encode(2, 3, 1); });
    maintenance.release();
    finish(c, c.begin_encode(2, 3, 1));
}

static void test_dependencies_and_failure_recovery() {
    RuntimeCoordinator c;
    const auto k = c.begin_encode(4, 8, 2);
    throws([&] { c.canonical_publish(k); });
    c.encode_done(k, false);
    CHECK(c.stage(k) == Stage::failed);
    CHECK(c.inflight_operations() == 0);

    const auto retry = c.begin_encode(4, 8, 3);
    c.encode_done(retry);
    c.canonical_publish(retry);
    c.begin_refill(retry);
    c.refill_done(retry, false);
    CHECK(c.stage(retry) == Stage::refill_failed);
    CHECK(c.inflight_operations() == 0);
    // A failed refill retains its canonical lease until retry drains it;
    // maintenance must not begin merely because the failed attempt left inflight.
    CHECK(!c.try_begin_maintenance().active());
    c.retry_refill(retry);
    c.refill_done(retry);
    c.page_table_visible(retry);
    c.attention_begin(retry);
    c.attention_done(retry);
    c.release_reader(retry);
    auto maintenance = c.try_begin_maintenance();
    CHECK(maintenance.active());
    maintenance.release();
}

static void test_terminal_refill_failure_requires_explicit_drain() {
    RuntimeCoordinator c;
    const auto failed = c.begin_encode(4, 9, 1);
    c.encode_done(failed);
    c.canonical_publish(failed);
    c.begin_refill(failed);
    c.refill_done(failed, false);
    CHECK(c.stage(failed) == Stage::refill_failed);
    CHECK(c.inflight_operations() == 0);
    CHECK(!c.try_begin_maintenance().active());

    // Repeated failed retries retain the same canonical lease.
    c.retry_refill(failed);
    c.refill_done(failed, false);
    CHECK(c.stage(failed) == Stage::refill_failed);
    CHECK(c.inflight_operations() == 0);
    c.retry_refill(failed);
    c.refill_done(failed, false);
    CHECK(c.stage(failed) == Stage::refill_failed);
    CHECK(c.inflight_operations() == 0);

    // A replacement cannot publish while the failed generation is not drained.
    const auto replacement = c.begin_encode(4, 9, 2);
    c.encode_done(replacement);
    throws([&] { c.canonical_publish(replacement); });
    CHECK(!c.try_begin_maintenance().active());

    // Terminal retirement is explicit and represents a caller-confirmed
    // CUDA synchronization/drain; a failed status alone cannot release a lease.
    c.retire_failed_refill_after_drain(failed);
    CHECK(c.stage(failed) == Stage::failed);
    throws([&] { c.retire_failed_refill_after_drain(failed); });

    // The replacement can publish only after retirement of the drained generation.
    c.canonical_publish(replacement);
    c.begin_refill(replacement);
    c.refill_done(replacement);
    c.page_table_visible(replacement);
    c.attention_begin(replacement);
    c.attention_done(replacement);
    c.release_reader(replacement);
    CHECK(c.inflight_operations() == 0);

    auto maintenance = c.try_begin_maintenance();
    CHECK(maintenance.active());
    maintenance.release();
}

static void test_canonical_lease_covers_refill_and_attention() {
    RuntimeCoordinator c;
    const auto first = c.begin_encode(2, 5, 1);
    c.encode_done(first);
    c.canonical_publish(first);
    c.begin_refill(first);

    // A new generation for the same layer/tile is blocked from canonical
    // publication onward, not merely after attention starts reading.
    const auto replacement = c.begin_encode(2, 5, 2);
    c.encode_done(replacement);
    throws([&] { c.canonical_publish(replacement); });

    // Independent tiles and layers retain forward progress during the lease.
    const auto other_tile = c.begin_encode(2, 6, 1);
    c.encode_done(other_tile);
    c.canonical_publish(other_tile);
    c.begin_refill(other_tile);
    c.refill_done(other_tile);
    c.page_table_visible(other_tile);
    c.attention_begin(other_tile);
    c.attention_done(other_tile);
    c.release_reader(other_tile);

    c.refill_done(first);
    c.page_table_visible(first);
    c.attention_begin(first);
    c.attention_done(first);
    c.release_reader(first);

    // The blocked generation can publish only after the prior lease releases.
    c.canonical_publish(replacement);
    c.begin_refill(replacement);
    c.refill_done(replacement);
    c.page_table_visible(replacement);
    c.attention_begin(replacement);
    c.attention_done(replacement);
    c.release_reader(replacement);
    CHECK(c.inflight_operations() == 0);
}

static void test_visibility_and_reader_lifetime() {
    RuntimeCoordinator c;
    const auto k = c.begin_encode(9, 0, 1);
    c.encode_done(k);
    c.canonical_publish(k);
    c.begin_refill(k);
    throws([&] { c.page_table_visible(k); });
    c.refill_done(k);
    c.page_table_visible(k);
    c.attention_begin(k);
    throws([&] { c.release_reader(k); });
    CHECK(c.active_readers() == 1);
    c.attention_done(k);
    CHECK(c.active_readers() == 0);
    c.release_reader(k);
    CHECK(c.inflight_operations() == 0);
}

static void test_abort_and_global_drain() {
    RuntimeCoordinator c;
    const auto k = c.begin_encode(0, 0, 1);
    CHECK(!c.try_begin_maintenance().active());
    c.abort(k);
    CHECK(c.inflight_operations() == 0);
    auto m = c.try_begin_maintenance();
    CHECK(m.active());
    m.release();
}

static void test_generation_publication_is_monotonic() {
    RuntimeCoordinator c;
    const auto first = c.begin_encode(3, 7, 4);
    finish(c, first);

    const auto stale = c.begin_encode(3, 7, 3);
    c.encode_done(stale);
    throws([&] { c.canonical_publish(stale); });
    c.abort(stale);
    CHECK(c.inflight_operations() == 0);

    // Operation keys are unique for the coordinator lifetime, so the same
    // generation cannot be reintroduced after its original operation retires.
    throws([&] { (void)c.begin_encode(3, 7, 4); });

    const auto newer = c.begin_encode(3, 7, 5);
    finish(c, newer);
    CHECK(c.inflight_operations() == 0);
}

int main() {
    test_per_layer_streams_are_independent();
    test_dependencies_and_failure_recovery();
    test_canonical_lease_covers_refill_and_attention();
    test_terminal_refill_failure_requires_explicit_drain();
    test_generation_publication_is_monotonic();
    test_visibility_and_reader_lifetime();
    test_abort_and_global_drain();
    std::cout << "KVarN per-layer async runtime coordinator: PASS" << std::endl;
    return 0;
}
