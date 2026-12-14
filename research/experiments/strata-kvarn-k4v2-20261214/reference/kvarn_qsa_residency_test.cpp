// SPDX-License-Identifier: Apache-2.0
#include "kvarn_qsa_residency.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
using namespace leones::kvarn::qsa;

static void require(bool value, const std::string& message) {
    if (!value) throw std::runtime_error(message);
}
template <typename F> static void require_throws(F fn, const std::string& message) {
    bool threw = false;
    try { fn(); } catch (const std::exception&) { threw = true; }
    require(threw, message);
}

int main() {
    try {
        ResidencyModel model;
        const std::vector<std::uint8_t> encoded_v1{1, 2, 3, 4};
        const std::vector<std::uint8_t> encoded_v2{5, 6, 7, 8};
        const std::vector<std::uint8_t> lane_a{10, 11, 12};
        const std::vector<std::uint8_t> lane_b{20, 21, 22};

        require_throws([&] { (void)model.read(0, 0); },
                       "unpublished tile cannot be read");
        require(model.publish(0, encoded_v1), "first publication succeeds");
        require(model.generation(0) == 1, "first generation is one");
        model.refill(0, 0, lane_a);
        model.refill(0, 31, lane_b);
        require(model.read(0, 0) == lane_a && model.read(0, 31) == lane_b,
                "resident lanes read at current generation");
        require(model.resident_pages(0) == 2, "two pages resident");

        // A failed encode must not publish bytes or advance the generation.
        require(!model.publish(0, encoded_v2, false), "failed encode is rejected");
        require(model.generation(0) == 1 && model.canonical_record(0) == encoded_v1,
                "failed encode preserves canonical generation and bytes");
        require(model.read(0, 0) == lane_a, "old resident remains readable after failed encode");

        // Successful publication makes all old resident pages stale atomically.
        require(model.publish(0, encoded_v2), "second publication succeeds");
        require(model.generation(0) == 2 && model.canonical_record(0) == encoded_v2,
                "new canonical generation is visible");
        require(!model.is_current(0, 0) && !model.is_current(0, 31),
                "all old resident lanes become stale");
        require_throws([&] { (void)model.read(0, 0); }, "stale page cannot be read");
        require_throws([&] { (void)model.read(0, 31); }, "second stale page cannot be read");

        // Refill only the selected lane; unrelated stale lanes remain unreadable.
        model.refill(0, 0, lane_b);
        require(model.read(0, 0) == lane_b, "selected lane refills from generation two");
        require_throws([&] { (void)model.read(0, 31); },
                       "unselected stale lane remains unreadable");

        // Eviction drops only residency; canonical bytes survive and refill is deterministic.
        model.evict(0, 0);
        require_throws([&] { (void)model.read(0, 0); }, "evicted page is absent");
        require(model.canonical_record(0) == encoded_v2, "eviction preserves canonical record");
        model.refill(0, 0, lane_b);
        require(model.read(0, 0) == lane_b, "evicted page refills identically");

        require_throws([&] { model.refill(0, 32, lane_a); },
                       "page index 32 is outside one KVarN tile");
        require_throws([&] { model.publish(1, {}); }, "empty canonical record rejected");

        // A different tile has independent generation and residency.
        require(model.publish(1, encoded_v1), "second tile publication succeeds");
        require(model.generation(1) == 1 && model.generation(0) == 2,
                "tile generations are independent");
        require(model.resident_pages(1) == 0, "new tile has no resident pages");

        std::cout << "KVarN QSA residency coherence: PASS\n"
                  << "tile0_generation=" << model.generation(0) << "\n"
                  << "tile0_resident_pages=" << model.resident_pages(0) << "\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "KVarN QSA residency coherence: FAIL: " << error.what() << "\n";
        return 1;
    }
}
