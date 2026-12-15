// SPDX-License-Identifier: Apache-2.0
#include "kvarn_qsa_snapshot_quiescence.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace leones::kvarn::qsa;
using namespace leones::kvarn::qsa::quiescence;

static void require(bool value, const std::string& message) {
    if (!value) throw std::runtime_error(message);
}
template<class F> static void throws(F&& f, const std::string& message) {
    bool did_throw = false;
    try { f(); } catch (const std::exception&) { did_throw = true; }
    require(did_throw, message);
}
static SnapshotState sink_only(std::uint8_t value) {
    SnapshotState state;
    state.committed_tokens = state.geometry.sink_tokens;
    state.sink.assign(static_cast<std::size_t>(state.geometry.sink_tokens) *
                      state.geometry.fp16_bytes_per_token, value);
    return state;
}
static std::vector<std::uint8_t> record(std::uint8_t value) {
    return std::vector<std::uint8_t>(655360, value);
}

int main() {
    try {
        ReaderQuiescenceModel readers(655360);
        require(readers.try_publish(0, record(1)), "publish tile for active QSA reader");
        require(readers.try_publish(1, record(2)), "publish second tile");
        require(readers.active_readers_total() == 0, "initial global reader count");

        auto state = sink_only(0x11);
        const auto wire = SnapshotCodec::encode(state);
        auto first = readers.begin_read(0);
        auto second = readers.begin_read(1);
        require(readers.active_readers_total() == 2, "global reader count spans independent tiles");

        throws([&] { (void)encode_snapshot_quiescent(state, readers); },
               "snapshot capture must reject active readers");
        throws([&] { restore_snapshot_quiescent(state, wire, readers); },
               "snapshot restore must reject active readers");
        require(state.sink.front() == 0x11, "rejected restore leaves destination untouched");

        first.release();
        require(readers.active_readers_total() == 1, "one remaining reader blocks maintenance");
        throws([&] { (void)encode_snapshot_quiescent(state, readers); },
               "one remaining reader still blocks snapshot");
        second.release();
        require(readers.active_readers_total() == 0, "final release reaches global quiescence");

        auto maintenance = readers.try_begin_maintenance();
        require(maintenance.active(), "exclusive maintenance lease acquired at quiescence");
        throws([&] { (void)readers.begin_read(0); },
               "new QSA reads are blocked during snapshot/restore");
        require(!readers.try_publish(2, record(3)),
                "canonical publication is blocked during snapshot/restore");
        auto nested = readers.try_begin_maintenance();
        require(!nested.active(), "nested maintenance lease is rejected");
        maintenance.release();

        const auto captured = encode_snapshot_quiescent(state, readers);
        SnapshotState destination = sink_only(0x22);
        restore_snapshot_quiescent(destination, captured, readers);
        require(destination.sink == state.sink && destination.committed_tokens == 128,
                "quiescent restore commits validated snapshot");

        const auto before = SnapshotCodec::encode(destination);
        auto corrupt = captured;
        corrupt.back() ^= 0x80;
        throws([&] { restore_snapshot_quiescent(destination, corrupt, readers); },
               "corrupt snapshot rejected while maintenance lease is held");
        require(SnapshotCodec::encode(destination) == before,
                "failed restore leaves destination transactionally unchanged");
        auto after_failure = readers.try_begin_maintenance();
        require(after_failure.active(),
                "maintenance lease is released after failed snapshot operation");
        after_failure.release();

        std::cout << "KVarN snapshot/QSA reader quiescence: PASS\n"
                  << "global_readers=2 maintenance_exclusion=PASS failed_restore_atomicity=PASS\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "KVarN snapshot/QSA reader quiescence: FAIL: "
                  << error.what() << "\n";
        return 1;
    }
}
