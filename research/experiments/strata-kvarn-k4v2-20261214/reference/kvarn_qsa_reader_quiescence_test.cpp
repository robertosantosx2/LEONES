#include "kvarn_qsa_reader_quiescence.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace leones::kvarn::qsa::quiescence;

namespace {
int checks = 0;
void check(bool value, const std::string& message) {
    ++checks;
    if (!value) throw std::runtime_error(message);
}
std::vector<std::uint8_t> bytes(std::uint8_t value) {
    return std::vector<std::uint8_t>(16, value);
}
}

int main() {
    try {
        ReaderQuiescenceModel model(16);
        check(model.try_publish(0, bytes(1)), "initial tile publication");
        check(model.generation(0) == 1, "initial generation starts at one");

        auto first = model.begin_read(0);
        auto second = model.begin_read(0);
        check(first.generation() == 1 && second.generation() == 1,
              "read leases pin the same published generation");
        check(model.active_readers(0) == 2, "both readers are tracked");
        check(model.record(first) == bytes(1), "reader observes pinned canonical bytes");

        check(!model.try_publish(0, bytes(2)),
              "publication is deferred while readers are active");
        check(model.generation(0) == 1 && model.record(second) == bytes(1),
              "deferred publication preserves generation and bytes");

        first.release();
        check(model.active_readers(0) == 1, "releasing one lease leaves the other reader pinned");
        check(!model.try_publish(0, bytes(2)),
              "publication remains blocked until the final reader exits");
        second.release();
        check(model.active_readers(0) == 0, "last reader release reaches quiescence");

        check(model.try_publish(0, bytes(2)), "publication succeeds after quiescence");
        check(model.generation(0) == 2, "successful publication advances generation");
        auto current = model.begin_read(0);
        check(current.generation() == 2 && model.record(current) == bytes(2),
              "new readers observe only the replacement generation");

        // A reader of tile zero must not stall publication of an unrelated tile.
        check(model.try_publish(1, bytes(3)), "independent tile initial publication");
        auto tile_zero_reader = model.begin_read(0);
        check(model.try_publish(1, bytes(4)),
              "tile-one publication is independent of tile-zero readers");
        check(model.generation(1) == 2, "independent tile generation advances");

        bool bad_size = false;
        try { (void)model.try_publish(1, std::vector<std::uint8_t>(15, 9)); }
        catch (const std::invalid_argument&) { bad_size = true; }
        check(bad_size && model.generation(1) == 2,
              "invalid candidate leaves the published generation unchanged");

        ReaderQuiescenceModel other(16);
        check(other.try_publish(99, bytes(5)), "second model publishes its own tile");
        auto foreign = other.begin_read(99);
        bool foreign_lease = false;
        try { (void)model.record(foreign); }
        catch (const std::invalid_argument&) { foreign_lease = true; }
        check(foreign_lease, "a model rejects a lease owned by another model");
        (void)tile_zero_reader;
        (void)current;
    } catch (const std::exception& e) {
        std::cerr << "kvarn_qsa_reader_quiescence_test: FAIL: " << e.what() << "\n";
        return 1;
    }

    std::cout << "kvarn_qsa_reader_quiescence_test: " << checks << " checks passed\n";
    return 0;
}
