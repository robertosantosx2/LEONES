// SPDX-License-Identifier: Apache-2.0
// Host-only composition of KVarN snapshot codec and QSA reader quiescence.
#pragma once

#include "kvarn_qsa_reader_quiescence.hpp"
#include "kvarn_qsa_snapshot.hpp"

#include <stdexcept>
#include <utility>
#include <vector>

namespace leones::kvarn::qsa::quiescence {

// Snapshot capture and restore are exclusive session-maintenance operations.
// The lease blocks new QSA readers and canonical publications for the complete
// codec operation, not merely for a racy active-reader count check.
inline std::vector<std::uint8_t> encode_snapshot_quiescent(
    const SnapshotState& state, ReaderQuiescenceModel& readers) {
    auto maintenance = readers.try_begin_maintenance();
    if (!maintenance.active())
        throw std::logic_error("cannot capture KVarN snapshot before QSA reader quiescence");
    return SnapshotCodec::encode(state);
}

inline void restore_snapshot_quiescent(
    SnapshotState& destination, const std::vector<std::uint8_t>& wire,
    ReaderQuiescenceModel& readers, const SnapshotGeometry& expected = {}) {
    auto maintenance = readers.try_begin_maintenance();
    if (!maintenance.active())
        throw std::logic_error("cannot restore KVarN snapshot before QSA reader quiescence");
    SnapshotCodec::restore_transactional(destination, wire, expected);
}

} // namespace leones::kvarn::qsa::quiescence
