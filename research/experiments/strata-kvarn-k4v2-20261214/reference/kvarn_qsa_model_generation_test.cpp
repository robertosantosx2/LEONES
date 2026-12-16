// SPDX-License-Identifier: Apache-2.0
#include "kvarn_qsa_model_generation.hpp"

#include <cstdlib>
#include <iostream>
#include <stdexcept>

using leones::kvarn::qsa::generation::ModelGenerationCommit;

#define CHECK(expr) do { if (!(expr)) { \
    std::cerr << "CHECK failed: " #expr << " at " << __FILE__ << ':' << __LINE__ << '\n'; \
    std::abort(); \
} } while (false)

template <typename F>
static void throws(F&& fn) {
    bool did_throw = false;
    try { fn(); } catch (const std::exception&) { did_throw = true; }
    CHECK(did_throw);
}

template <std::size_t Layers>
static void test_commit_requires_every_layer() {
    ModelGenerationCommit<Layers> tx;
    tx.begin(1);
    CHECK(tx.active_generation() == 0);
    CHECK(!tx.visible(1));
    CHECK(!tx.candidate_visible());

    for (std::size_t layer = 0; layer < Layers; ++layer) {
        tx.mark_submitted(layer);
        tx.mark_prepared(layer);
        tx.mark_completed(layer);
    }
    tx.commit();
    CHECK(tx.state() == ModelGenerationCommit<Layers>::State::committed);
    CHECK(tx.active_generation() == 1);
    CHECK(tx.visible(1));
    CHECK(tx.candidate_generation() == 0);
}

static void test_partial_prepare_and_completion_never_publish() {
    ModelGenerationCommit<12> tx;
    tx.begin(1);
    for (std::size_t layer = 0; layer < 11; ++layer) {
        tx.mark_submitted(layer);
        tx.mark_prepared(layer);
        tx.mark_completed(layer);
    }
    throws([&] { tx.commit(); });
    CHECK(tx.active_generation() == 0);
    CHECK(!tx.visible(1));
    tx.mark_submitted(11);
    tx.mark_prepared(11);
    throws([&] { tx.commit(); });
    CHECK(tx.active_generation() == 0);
    tx.mark_completed(11);
    tx.commit();
    CHECK(tx.active_generation() == 1);
}

static void test_failed_candidate_requires_full_drain_before_abort() {
    ModelGenerationCommit<10> tx;
    tx.begin(1);
    for (std::size_t layer = 0; layer < 10; ++layer)
        tx.mark_submitted(layer);
    for (std::size_t layer = 0; layer < 9; ++layer) {
        tx.mark_prepared(layer);
        tx.mark_completed(layer);
    }
    tx.mark_failed(9);
    throws([&] { tx.commit(); });
    throws([&] { tx.abort_after_drain(); });
    CHECK(tx.active_generation() == 0);
    CHECK(!tx.visible(1));

    for (std::size_t layer = 0; layer < 10; ++layer)
        tx.mark_drained(layer);
    tx.abort_after_drain();
    CHECK(tx.state() == ModelGenerationCommit<10>::State::aborted);
    CHECK(tx.active_generation() == 0);
    CHECK(!tx.visible(1));

    // The failed candidate generation can be retried after every submitted
    // operation from the previous attempt has been drained.
    tx.begin(1);
    for (std::size_t layer = 0; layer < 10; ++layer) {
        tx.mark_submitted(layer);
        tx.mark_prepared(layer);
        tx.mark_completed(layer);
    }
    tx.commit();
    CHECK(tx.active_generation() == 1);
}

static void test_invalid_transitions_and_layer_bounds() {
    ModelGenerationCommit<2> tx;
    throws([&] { tx.mark_submitted(0); });
    throws([&] { tx.begin(2); });
    tx.begin(1);
    throws([&] { tx.begin(1); });
    throws([&] { tx.mark_submitted(2); });
    tx.mark_submitted(0);
    throws([&] { tx.mark_completed(0); });
    tx.mark_prepared(0);
    tx.mark_completed(0);
    tx.mark_submitted(1);
    tx.mark_prepared(1);
    tx.mark_completed(1);
    tx.commit();
    throws([&] { tx.mark_drained(0); });
    throws([&] { tx.begin(3); });
    CHECK(tx.visible(1));
    CHECK(!tx.visible(2));
}

int main() {
    test_commit_requires_every_layer<1>();
    test_commit_requires_every_layer<2>();
    test_commit_requires_every_layer<10>();
    test_commit_requires_every_layer<12>();
    test_partial_prepare_and_completion_never_publish();
    test_failed_candidate_requires_full_drain_before_abort();
    test_invalid_transitions_and_layer_bounds();
    std::cout << "KVarN model-generation transaction: PASS\n";
    return 0;
}
