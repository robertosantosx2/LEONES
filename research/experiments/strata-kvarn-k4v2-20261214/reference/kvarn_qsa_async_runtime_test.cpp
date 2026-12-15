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

static void test_stale_generation_cannot_become_visible_or_readable() {
    RuntimeCoordinator c;
    const auto old_visible = c.begin_encode(2, 5, 10);
    c.encode_done(old_visible);
    c.canonical_publish(old_visible);
    c.begin_refill(old_visible);
    c.refill_done(old_visible);
    c.page_table_visible(old_visible);

    const auto current = c.begin_encode(2, 5, 11);
    c.encode_done(current);
    c.canonical_publish(current);
    c.begin_refill(current);
    c.refill_done(current);
    c.page_table_visible(current);
    throws([&] { c.attention_begin(old_visible); });
    c.attention_begin(current);
    c.attention_done(current);
    c.release_reader(current);
    c.retire_superseded(old_visible);
    CHECK(c.inflight_operations() == 0);

    const auto old_refilled = c.begin_encode(2, 5, 12);
    c.encode_done(old_refilled);
    c.canonical_publish(old_refilled);
    c.begin_refill(old_refilled);
    c.refill_done(old_refilled);
    const auto newest = c.begin_encode(2, 5, 13);
    c.encode_done(newest);
    c.canonical_publish(newest);
    throws([&] { c.page_table_visible(old_refilled); });
    c.begin_refill(newest);
    c.refill_done(newest);
    c.page_table_visible(newest);
    c.attention_begin(newest);
    c.attention_done(newest);
    c.release_reader(newest);
    c.retire_superseded(old_refilled);
    CHECK(c.inflight_operations() == 0);
    auto maintenance = c.try_begin_maintenance();
    CHECK(maintenance.active());
}

static void test_generation_publication_is_monotonic_and_refill_is_exclusive() {
    RuntimeCoordinator c;
    const auto first = c.begin_encode(3, 7, 4);
    c.encode_done(first);
    c.canonical_publish(first);
    c.begin_refill(first);

    const auto second = c.begin_encode(3, 7, 5);
    c.encode_done(second);
    throws([&] { c.canonical_publish(second); });
    c.refill_done(first);
    c.canonical_publish(second);
    c.begin_refill(second);
    c.refill_done(second);
    throws([&] { c.page_table_visible(first); });
    c.retire_superseded(first);
    c.page_table_visible(second);
    c.attention_begin(second);
    c.attention_done(second);
    c.release_reader(second);

    const auto stale = c.begin_encode(3, 7, 3);
    c.encode_done(stale);
    throws([&] { c.canonical_publish(stale); });
    c.abort(stale);
    CHECK(c.inflight_operations() == 0);
}

int main() {
    test_per_layer_streams_are_independent();
    test_dependencies_and_failure_recovery();
    test_visibility_and_reader_lifetime();
    test_abort_and_global_drain();
    test_stale_generation_cannot_become_visible_or_readable();
    test_generation_publication_is_monotonic_and_refill_is_exclusive();
    std::cout << "KVarN per-layer async runtime coordinator: PASS" << std::endl;
    return 0;
}
