// SPDX-License-Identifier: Apache-2.0
// Host-side model of KVarN canonical tile generations and QSA resident-page coherence.
#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

namespace leones::kvarn::qsa {

class ResidencyModel {
public:
    struct TileSnapshot {
        std::uint64_t generation = 0;
        std::vector<std::uint8_t> canonical_record;
    };

    struct ResidentPage {
        std::uint64_t generation = 0;
        std::vector<std::uint8_t> decoded_lane;
    };

    // Publication is atomic in this model: failed encoding leaves the previous
    // canonical record and generation untouched.
    bool publish(std::size_t tile_id, const std::vector<std::uint8_t>& record,
                 bool encode_succeeded = true) {
        if (!encode_succeeded) return false;
        if (record.empty()) throw std::invalid_argument("empty KVarN canonical record");
        auto& tile = tiles_[tile_id];
        if (tile.generation == UINT64_MAX)
            throw std::overflow_error("KVarN tile generation overflow");
        tile.canonical_record = record;
        ++tile.generation;
        return true;
    }

    std::uint64_t generation(std::size_t tile_id) const {
        return require_tile(tile_id).generation;
    }

    const std::vector<std::uint8_t>& canonical_record(std::size_t tile_id) const {
        return require_tile(tile_id).canonical_record;
    }

    // The caller supplies the result of decoding this page's four-token lane
    // from the canonical record. The model enforces generation ownership.
    void refill(std::size_t tile_id, std::size_t page_in_tile,
                const std::vector<std::uint8_t>& decoded_lane) {
        if (page_in_tile >= 32) throw std::out_of_range("QSA page index outside 128-token tile");
        if (decoded_lane.empty()) throw std::invalid_argument("empty decoded KVarN lane");
        const auto& tile = require_tile(tile_id);
        resident_[{tile_id, page_in_tile}] = ResidentPage{tile.generation, decoded_lane};
    }

    const std::vector<std::uint8_t>& read(std::size_t tile_id,
                                          std::size_t page_in_tile) const {
        const auto& tile = require_tile(tile_id);
        const auto it = resident_.find({tile_id, page_in_tile});
        if (it == resident_.end()) throw std::out_of_range("QSA page is not resident");
        if (it->second.generation != tile.generation)
            throw std::logic_error("stale QSA resident page generation");
        return it->second.decoded_lane;
    }

    bool is_current(std::size_t tile_id, std::size_t page_in_tile) const {
        const auto tile_it = tiles_.find(tile_id);
        const auto page_it = resident_.find({tile_id, page_in_tile});
        return tile_it != tiles_.end() && page_it != resident_.end() &&
               tile_it->second.generation != 0 &&
               page_it->second.generation == tile_it->second.generation;
    }

    void evict(std::size_t tile_id, std::size_t page_in_tile) {
        resident_.erase({tile_id, page_in_tile});
    }

    // Snapshot restore/reset invalidates every VRAM page; canonical tiles remain.
    void invalidate_all() noexcept { resident_.clear(); }

    std::size_t resident_pages(std::size_t tile_id) const {
        std::size_t count = 0;
        for (const auto& entry : resident_)
            if (entry.first.first == tile_id) ++count;
        return count;
    }

private:
    const TileSnapshot& require_tile(std::size_t tile_id) const {
        const auto it = tiles_.find(tile_id);
        if (it == tiles_.end() || it->second.generation == 0)
            throw std::out_of_range("KVarN tile has no published canonical generation");
        return it->second;
    }

    std::map<std::size_t, TileSnapshot> tiles_;
    std::map<std::pair<std::size_t, std::size_t>, ResidentPage> resident_;
};

} // namespace leones::kvarn::qsa
