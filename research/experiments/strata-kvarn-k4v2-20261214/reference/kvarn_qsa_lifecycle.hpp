// SPDX-License-Identifier: Apache-2.0
// Host-only atomic append/publication/residency lifecycle contract.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

namespace leones::kvarn::qsa::lifecycle {

inline constexpr std::size_t kGroupTokens = 128;
inline constexpr std::size_t kPagesPerTile = 32;
inline constexpr std::size_t kRecordBytesPerHead = 32768;
inline constexpr std::size_t kKvHeads = 2;
inline constexpr std::size_t kCanonicalTileBytes = kRecordBytesPerHead * kKvHeads;

struct PublishedTile {
    std::size_t tile_id = 0;
    std::uint64_t generation = 0;
};

using TileEncoder = std::function<bool(const std::vector<std::uint64_t>&,
                                       std::vector<std::uint8_t>&)>;
using LaneDecoder = std::function<bool(const std::vector<std::uint8_t>&,
                                       std::size_t,
                                       std::vector<std::uint8_t>&)>;

// One transaction spans accepted-token staging, every completed tile encoder,
// canonical publication, and resident-generation invalidation. All encoding
// succeeds before any committed state changes.
class LifecycleModel {
public:
    void append_draft(const std::vector<std::uint64_t>& tokens) {
        if (tokens.size() > std::numeric_limits<std::size_t>::max() - pending_.size())
            throw std::overflow_error("pending token extent overflow");
        pending_.insert(pending_.end(), tokens.begin(), tokens.end());
    }

    void reject_pending() noexcept { pending_.clear(); }

    std::vector<PublishedTile> accept_pending(const TileEncoder& encode) {
        if (!encode && !pending_.empty())
            throw std::invalid_argument("missing KVarN tile encoder");
        if (pending_.size() > std::numeric_limits<std::size_t>::max() - committed_tokens_ ||
            pending_.size() > std::numeric_limits<std::size_t>::max() - staging_.size())
            throw std::overflow_error("accepted token extent overflow");

        std::vector<std::uint64_t> candidate = staging_;
        candidate.reserve(kGroupTokens);
        std::vector<std::pair<std::size_t, std::vector<std::uint8_t>>> encoded;
        std::vector<std::uint64_t> next_staging;
        std::size_t next_tile = next_tile_id_;
        for (const auto token : pending_) {
            candidate.push_back(token);
            if (candidate.size() == kGroupTokens) {
                std::vector<std::uint8_t> record;
                if (!encode(candidate, record))
                    throw std::runtime_error("KVarN tile encoding failed; append transaction aborted");
                if (record.size() != kCanonicalTileBytes)
                    throw std::invalid_argument("KVarN encoder returned a non-canonical tile size");
                encoded.emplace_back(next_tile++, std::move(record));
                candidate.clear();
            }
        }
        next_staging = std::move(candidate);

        // Validate every generation increment before publishing any record.
        for (const auto& item : encoded) {
            const auto it = canonical_.find(item.first);
            if (it != canonical_.end() && it->second.generation == UINT64_MAX)
                throw std::overflow_error("KVarN tile generation overflow");
        }

        // Prepare the entire canonical map off to the side. This also makes
        // allocation failure during map insertion transactional across tiles.
        auto next_canonical = canonical_;
        std::vector<PublishedTile> result;
        result.reserve(encoded.size());
        for (auto& item : encoded) {
            auto& tile = next_canonical[item.first];
            if (tile.generation == 0) tile.generation = 1;
            else ++tile.generation;
            tile.record = std::move(item.second);
            result.push_back({item.first, tile.generation});
        }
        canonical_.swap(next_canonical);
        // Existing resident lanes are retained but now stale by generation.
        staging_.swap(next_staging);
        committed_tokens_ += pending_.size();
        next_tile_id_ = next_tile;
        pending_.clear();
        return result;
    }

    // Before a 128-token tile is published, its accepted FP16 tail may already
    // have expanded QSA pages resident. Generation zero marks that staging view.
    void cache_staging_lane(std::size_t tile_id, std::size_t page_in_tile,
                            const std::vector<std::uint8_t>& lane) {
        if (page_in_tile >= kPagesPerTile) throw std::out_of_range("QSA page outside KVarN tile");
        if (lane.empty()) throw std::invalid_argument("empty FP16 staging lane");
        if (canonical_.find(tile_id) != canonical_.end())
            throw std::logic_error("cannot install staging lane after canonical publication");
        resident_[{tile_id, page_in_tile}] = Resident{0, lane};
    }

    const std::vector<std::uint8_t>& read_staging_lane(std::size_t tile_id,
                                                        std::size_t page_in_tile) const {
        if (canonical_.find(tile_id) != canonical_.end())
            throw std::logic_error("staging lane superseded by canonical tile");
        const auto it = resident_.find({tile_id, page_in_tile});
        if (it == resident_.end() || it->second.generation != 0)
            throw std::out_of_range("FP16 staging lane is not resident");
        return it->second.bytes;
    }

    void refill(std::size_t tile_id, std::size_t page_in_tile, const LaneDecoder& decode) {
        if (page_in_tile >= kPagesPerTile) throw std::out_of_range("QSA page outside KVarN tile");
        if (!decode) throw std::invalid_argument("missing selected-lane decoder");
        const auto& tile = require_tile(tile_id);
        std::vector<std::uint8_t> lane;
        if (!decode(tile.record, page_in_tile, lane) || lane.empty())
            throw std::runtime_error("selected-lane decode failed");
        resident_[{tile_id, page_in_tile}] = Resident{tile.generation, std::move(lane)};
    }

    const std::vector<std::uint8_t>& read(std::size_t tile_id, std::size_t page_in_tile) const {
        const auto& tile = require_tile(tile_id);
        const auto it = resident_.find({tile_id, page_in_tile});
        if (it == resident_.end()) throw std::out_of_range("QSA lane is not resident");
        if (it->second.generation != tile.generation)
            throw std::logic_error("resident QSA lane is stale");
        return it->second.bytes;
    }

    void evict(std::size_t tile_id, std::size_t page_in_tile) {
        resident_.erase({tile_id, page_in_tile});
    }

    // Restore/reset keeps canonical host records but drops every VRAM residency.
    void restore_invalidate_residency() noexcept { resident_.clear(); }

    std::size_t committed_tokens() const noexcept { return committed_tokens_; }
    std::size_t pending_tokens() const noexcept { return pending_.size(); }
    std::size_t tail_tokens() const noexcept { return staging_.size(); }
    std::size_t published_tiles() const noexcept { return canonical_.size(); }
    std::uint64_t generation(std::size_t tile_id) const { return require_tile(tile_id).generation; }
    const std::vector<std::uint8_t>& canonical_record(std::size_t tile_id) const {
        return require_tile(tile_id).record;
    }

private:
    struct Canonical { std::uint64_t generation = 0; std::vector<std::uint8_t> record; };
    struct Resident { std::uint64_t generation = 0; std::vector<std::uint8_t> bytes; };

    const Canonical& require_tile(std::size_t tile_id) const {
        const auto it = canonical_.find(tile_id);
        if (it == canonical_.end() || it->second.generation == 0)
            throw std::out_of_range("KVarN tile is not published");
        return it->second;
    }

    std::size_t committed_tokens_ = 0;
    std::size_t next_tile_id_ = 0;
    std::vector<std::uint64_t> pending_;
    std::vector<std::uint64_t> staging_;
    std::map<std::size_t, Canonical> canonical_;
    std::map<std::pair<std::size_t, std::size_t>, Resident> resident_;
};

} // namespace leones::kvarn::qsa::lifecycle
