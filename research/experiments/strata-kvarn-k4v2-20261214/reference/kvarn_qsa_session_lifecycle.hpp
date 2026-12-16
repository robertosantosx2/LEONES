// SPDX-License-Identifier: Apache-2.0
// Host-only geometry-parameterized KVarN/QSA session lifecycle composition contract.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

namespace leones::kvarn::qsa::session {

inline constexpr std::size_t kDefaultLayers = 10;
inline constexpr std::size_t kLayers = kDefaultLayers; // compatibility alias for the q4_lite fixture
inline constexpr std::size_t kGroupTokens = 128;
inline constexpr std::size_t kPagesPerTile = 32;
inline constexpr std::size_t kRecordBytesPerHead = 32768;
inline constexpr std::size_t kKvHeads = 2;
inline constexpr std::size_t kLayerTileBytes = kRecordBytesPerHead * kKvHeads;
template <std::size_t Layers>
inline constexpr std::size_t kAggregateTileBytesFor = Layers * kLayerTileBytes;
inline constexpr std::size_t kAggregateTileBytes = kAggregateTileBytesFor<kDefaultLayers>;
inline constexpr std::size_t kFp16BytesPerTokenPerLayer = kKvHeads * 2 * 256 * 2;

using Tokens = std::vector<std::uint64_t>;
using Record = std::vector<std::uint8_t>;

template <std::size_t Layers>
struct SnapshotT {
    std::size_t accepted_tokens = 0;
    std::size_t complete_tiles = 0;
    Tokens tail;
    std::array<Record, Layers> fp16_tail_by_layer;
    // [tile][layer ascending][KV heads][32 KiB/head record]
    Record aggregate_records;
};

using LayerEncoder = std::function<bool(std::size_t layer, std::size_t tile,
                                       const Tokens&, Record&)>;
using LaneDecoder = std::function<bool(std::size_t layer, const Record&,
                                       std::size_t page, Record&)>;
using PrefixDecoder = std::function<bool(std::size_t layer, const Record&,
                                        std::size_t leading_tokens, Record&)>;

template <std::size_t Layers>
class SessionLifecycleModelT {
    static_assert(Layers > 0, "KVarN QSA geometry must contain at least one layer");
    struct Canonical {
        std::uint64_t generation = 0;
        Record bytes;
    };
    struct Resident {
        std::uint64_t generation = 0;
        Record bytes;
    };

public:
    class ReadLease {
    public:
        ReadLease() = default;
        ReadLease(const ReadLease&) = delete;
        ReadLease& operator=(const ReadLease&) = delete;
        ReadLease(ReadLease&& other) noexcept
            : owner_(std::exchange(other.owner_, nullptr)),
              layer_(other.layer_), tile_(other.tile_), generation_(other.generation_) {}
        ReadLease& operator=(ReadLease&& other) noexcept {
            if (this != &other) {
                release();
                owner_ = std::exchange(other.owner_, nullptr);
                layer_ = other.layer_;
                tile_ = other.tile_;
                generation_ = other.generation_;
            }
            return *this;
        }
        ~ReadLease() { release(); }
        void release() noexcept {
            if (owner_) {
                owner_->release_reader();
                owner_ = nullptr;
            }
        }
        bool active() const noexcept { return owner_ != nullptr; }
        std::size_t layer() const noexcept { return layer_; }
        std::size_t tile() const noexcept { return tile_; }
        std::uint64_t generation() const noexcept { return generation_; }
    private:
        friend class SessionLifecycleModelT<Layers>;
        ReadLease(SessionLifecycleModelT<Layers>* owner, std::size_t layer,
                  std::size_t tile, std::uint64_t generation) noexcept
            : owner_(owner), layer_(layer), tile_(tile), generation_(generation) {}
        SessionLifecycleModelT<Layers>* owner_ = nullptr;
        std::size_t layer_ = 0;
        std::size_t tile_ = 0;
        std::uint64_t generation_ = 0;
    };

    void append_draft(const Tokens& tokens) {
        if (maintenance_) throw std::logic_error("session maintenance blocks append");
        if (tokens.size() > std::numeric_limits<std::size_t>::max() - pending_.size())
            throw std::overflow_error("draft extent overflow");
        pending_.insert(pending_.end(), tokens.begin(), tokens.end());
    }

    void reject_pending() noexcept { pending_.clear(); }

    // One accepted chunk is prepared across all ten layers before any state
    // becomes visible. This is a host contract, not a claim about CUDA streams.
    std::size_t accept_pending(const LayerEncoder& encode) {
        if (maintenance_) throw std::logic_error("session maintenance blocks append");
        if (active_readers_ != 0)
            throw std::logic_error("active QSA readers block canonical publication");
        if (!encode && !pending_.empty()) throw std::invalid_argument("missing layer encoder");
        if (pending_.size() > std::numeric_limits<std::size_t>::max() - accepted_tokens_ ||
            pending_.size() > std::numeric_limits<std::size_t>::max() - tail_.size())
            throw std::overflow_error("accepted extent overflow");

        Tokens candidate = tail_;
        candidate.insert(candidate.end(), pending_.begin(), pending_.end());
        const std::size_t completed = candidate.size() / kGroupTokens;
        if (completed > std::numeric_limits<std::size_t>::max() - complete_tiles_)
            throw std::overflow_error("tile count overflow");

        struct Prepared { std::size_t layer; std::size_t tile; Record bytes; };
        if (completed > std::numeric_limits<std::size_t>::max() / Layers)
            throw std::overflow_error("prepared layer/tile count overflow");
        std::vector<Prepared> prepared;
        prepared.reserve(completed * Layers);
        std::size_t offset = 0;
        for (std::size_t t = 0; t < completed; ++t) {
            Tokens tile(candidate.begin() + static_cast<std::ptrdiff_t>(offset),
                         candidate.begin() + static_cast<std::ptrdiff_t>(offset + kGroupTokens));
            for (std::size_t layer = 0; layer < Layers; ++layer) {
                Record bytes;
                if (!encode(layer, complete_tiles_ + t, tile, bytes))
                    throw std::runtime_error("layer encoder failed; session append aborted");
                if (bytes.size() != kLayerTileBytes)
                    throw std::invalid_argument("layer encoder returned invalid record size");
                prepared.push_back({layer, complete_tiles_ + t, std::move(bytes)});
            }
            offset += kGroupTokens;
        }

        // Prepare copies of all layer maps before swapping any live state.
        auto next_layers = layers_;
        std::array<std::uint64_t, Layers> next_generation{};
        for (std::size_t layer = 0; layer < Layers; ++layer) {
            next_generation[layer] = generations_[layer];
        }
        for (const auto& item : prepared) {
            auto& old = next_layers[item.layer][item.tile];
            if (old.generation == std::numeric_limits<std::uint64_t>::max())
                throw std::overflow_error("layer tile generation overflow");
            old.generation = old.generation == 0 ? 1 : old.generation + 1;
            old.bytes = item.bytes;
            next_generation[item.layer] = old.generation;
        }

        layers_.swap(next_layers);
        generations_ = next_generation;
        for (const auto& item : prepared) {
            for (auto it = resident_[item.layer].begin(); it != resident_[item.layer].end();) {
                if (it->first.first == item.tile) it = resident_[item.layer].erase(it);
                else ++it;
            }
        }
        candidate.erase(candidate.begin(),
                        candidate.begin() + static_cast<std::ptrdiff_t>(completed * kGroupTokens));
        tail_.swap(candidate);
        for (auto& payload : fp16_tail_by_layer_) payload.clear();
        accepted_tokens_ += pending_.size();
        complete_tiles_ += completed;
        pending_.clear();
        return completed;
    }

    void set_fp16_tail_payload(std::size_t layer, Record bytes) {
        check_layer(layer);
        if (maintenance_) throw std::logic_error("maintenance blocks tail updates");
        if (tail_.empty() || tail_.size() >
                std::numeric_limits<std::size_t>::max() / kFp16BytesPerTokenPerLayer ||
            bytes.size() != tail_.size() * kFp16BytesPerTokenPerLayer)
            throw std::invalid_argument("FP16 tail payload has an invalid extent");
        fp16_tail_by_layer_[layer] = std::move(bytes);
    }

    void cache_staging_lane(std::size_t layer, std::size_t tile,
                            std::size_t page, Record bytes) {
        check_layer(layer);
        check_page(page);
        if (maintenance_) throw std::logic_error("maintenance blocks residency changes");
        if (tile != complete_tiles_ || tail_.empty())
            throw std::logic_error("staging lanes require the current incomplete tile");
        if (bytes.empty()) throw std::invalid_argument("empty staging lane");
        resident_[layer][{tile, page}] = Resident{0, std::move(bytes)};
    }

    void refill(std::size_t layer, std::size_t tile, std::size_t page,
                const LaneDecoder& decode) {
        check_layer(layer);
        check_page(page);
        if (maintenance_) throw std::logic_error("maintenance blocks refill");
        const auto& canonical = require_tile(layer, tile);
        if (!decode) throw std::invalid_argument("missing lane decoder");
        Record lane;
        if (!decode(layer, canonical.bytes, page, lane) || lane.empty())
            throw std::runtime_error("selected-lane refill failed");
        resident_[layer][{tile, page}] = Resident{canonical.generation, std::move(lane)};
    }

    const Record& read_resident(const ReadLease& lease, std::size_t page) const {
        check_page(page);
        if (lease.owner_ != this || !lease.active())
            throw std::invalid_argument("foreign or inactive session read lease");
        const auto& canonical = require_tile(lease.layer_, lease.tile_);
        if (canonical.generation != lease.generation_)
            throw std::logic_error("read lease generation is stale");
        const auto it = resident_[lease.layer_].find({lease.tile_, page});
        if (it == resident_[lease.layer_].end() ||
            it->second.generation != canonical.generation)
            throw std::logic_error("resident QSA lane is absent or stale");
        return it->second.bytes;
    }

    ReadLease begin_read(std::size_t layer, std::size_t tile) {
        check_layer(layer);
        if (maintenance_) throw std::logic_error("maintenance blocks new readers");
        const auto& canonical = require_tile(layer, tile);
        if (active_readers_ == std::numeric_limits<std::size_t>::max())
            throw std::overflow_error("global reader count overflow");
        ++active_readers_;
        return ReadLease(this, layer, tile, canonical.generation);
    }

    bool begin_maintenance() noexcept {
        if (maintenance_ || active_readers_ != 0) return false;
        maintenance_ = true;
        return true;
    }
    void end_maintenance() noexcept { maintenance_ = false; }

    SnapshotT<Layers> capture() const {
        if (!maintenance_) throw std::logic_error("snapshot requires maintenance lease");
        validate_layer_extents();
        SnapshotT<Layers> out;
        out.accepted_tokens = accepted_tokens_;
        out.complete_tiles = complete_tiles_;
        out.tail = tail_;
        out.fp16_tail_by_layer = fp16_tail_by_layer_;
        validate_tail_payloads(out.tail, out.fp16_tail_by_layer);
        if (complete_tiles_ > std::numeric_limits<std::size_t>::max() / kAggregateTileBytesFor<Layers>)
            throw std::overflow_error("aggregate snapshot size overflow");
        out.aggregate_records.reserve(complete_tiles_ * kAggregateTileBytesFor<Layers>);
        for (std::size_t tile = 0; tile < complete_tiles_; ++tile) {
            for (std::size_t layer = 0; layer < Layers; ++layer) {
                const auto& record = require_tile(layer, tile).bytes;
                out.aggregate_records.insert(out.aggregate_records.end(),
                                             record.begin(), record.end());
            }
        }
        return out;
    }

    bool restore(const SnapshotT<Layers>& snapshot) {
        if (!maintenance_) throw std::logic_error("restore requires maintenance lease");
        if (snapshot.tail.size() >= kGroupTokens ||
            snapshot.complete_tiles > std::numeric_limits<std::size_t>::max() / kGroupTokens ||
            snapshot.complete_tiles * kGroupTokens >
                std::numeric_limits<std::size_t>::max() - snapshot.tail.size() ||
            snapshot.accepted_tokens != snapshot.complete_tiles * kGroupTokens + snapshot.tail.size() ||
            !valid_tail_payloads(snapshot.tail, snapshot.fp16_tail_by_layer) ||
            snapshot.complete_tiles > std::numeric_limits<std::size_t>::max() / kAggregateTileBytesFor<Layers> ||
            snapshot.aggregate_records.size() != snapshot.complete_tiles * kAggregateTileBytesFor<Layers>)
            return false;

        std::array<std::map<std::size_t, Canonical>, Layers> candidate;
        std::size_t offset = 0;
        for (std::size_t tile = 0; tile < snapshot.complete_tiles; ++tile) {
            for (std::size_t layer = 0; layer < Layers; ++layer) {
                Record record(snapshot.aggregate_records.begin() + static_cast<std::ptrdiff_t>(offset),
                              snapshot.aggregate_records.begin() +
                                  static_cast<std::ptrdiff_t>(offset + kLayerTileBytes));
                candidate[layer][tile] = Canonical{1, std::move(record)};
                offset += kLayerTileBytes;
            }
        }
        layers_.swap(candidate);
        for (auto& pages : resident_) pages.clear();
        tail_ = snapshot.tail;
        fp16_tail_by_layer_ = snapshot.fp16_tail_by_layer;
        accepted_tokens_ = snapshot.accepted_tokens;
        complete_tiles_ = snapshot.complete_tiles;
        pending_.clear();
        generations_.fill(1);
        return true;
    }

    bool restore_prefix(const SnapshotT<Layers>& snapshot, std::size_t requested_tokens,
                        const PrefixDecoder& decode) {
        if (!maintenance_) throw std::logic_error("prefix restore requires maintenance lease");
        if (requested_tokens > snapshot.accepted_tokens) return false;
        if (snapshot.tail.size() >= kGroupTokens ||
            snapshot.complete_tiles > std::numeric_limits<std::size_t>::max() / kGroupTokens ||
            snapshot.complete_tiles > std::numeric_limits<std::size_t>::max() / kAggregateTileBytesFor<Layers> ||
            snapshot.complete_tiles * kGroupTokens >
                std::numeric_limits<std::size_t>::max() - snapshot.tail.size() ||
            snapshot.accepted_tokens != snapshot.complete_tiles * kGroupTokens + snapshot.tail.size() ||
            !valid_tail_payloads(snapshot.tail, snapshot.fp16_tail_by_layer) ||
            snapshot.aggregate_records.size() != snapshot.complete_tiles * kAggregateTileBytesFor<Layers>)
            return false;

        SnapshotT<Layers> prefix;
        prefix.accepted_tokens = requested_tokens;
        prefix.complete_tiles = requested_tokens / kGroupTokens;
        const std::size_t tail_count = requested_tokens % kGroupTokens;
        prefix.aggregate_records.assign(
            snapshot.aggregate_records.begin(),
            snapshot.aggregate_records.begin() +
                static_cast<std::ptrdiff_t>(prefix.complete_tiles * kAggregateTileBytesFor<Layers>));
        if (tail_count != 0) {
            if (prefix.complete_tiles == snapshot.complete_tiles) {
                if (tail_count > snapshot.tail.size()) return false;
                prefix.tail.assign(snapshot.tail.begin(),
                                   snapshot.tail.begin() + static_cast<std::ptrdiff_t>(tail_count));
                for (std::size_t layer = 0; layer < Layers; ++layer) {
                    const std::size_t bytes = tail_count * kFp16BytesPerTokenPerLayer;
                    prefix.fp16_tail_by_layer[layer].assign(
                        snapshot.fp16_tail_by_layer[layer].begin(),
                        snapshot.fp16_tail_by_layer[layer].begin() +
                            static_cast<std::ptrdiff_t>(bytes));
                }
            } else {
                if (!decode) return false;
                const std::size_t boundary = prefix.complete_tiles;
                for (std::size_t layer = 0; layer < Layers; ++layer) {
                    const std::size_t offset = boundary * kAggregateTileBytesFor<Layers> +
                                               layer * kLayerTileBytes;
                    Record record(snapshot.aggregate_records.begin() + static_cast<std::ptrdiff_t>(offset),
                                  snapshot.aggregate_records.begin() +
                                      static_cast<std::ptrdiff_t>(offset + kLayerTileBytes));
                    Record decoded;
                    if (!decode(layer, record, tail_count, decoded) ||
                        decoded.size() != tail_count * kFp16BytesPerTokenPerLayer)
                        return false;
                    prefix.fp16_tail_by_layer[layer] = std::move(decoded);
                }
                // Token IDs are extent markers in this host contract; decoded
                // FP16 staging bytes remain distinct for each QSA layer.
                prefix.tail.assign(tail_count, 0);
            }
        }
        return restore(prefix);
    }

    std::size_t accepted_tokens() const noexcept { return accepted_tokens_; }
    std::size_t pending_tokens() const noexcept { return pending_.size(); }
    std::size_t tail_tokens() const noexcept { return tail_.size(); }
    std::size_t complete_tiles() const noexcept { return complete_tiles_; }
    std::size_t active_readers() const noexcept { return active_readers_; }
    bool maintenance_active() const noexcept { return maintenance_; }
    std::uint64_t generation(std::size_t layer, std::size_t tile) const {
        check_layer(layer);
        return require_tile(layer, tile).generation;
    }
    std::size_t resident_pages(std::size_t layer, std::size_t tile) const {
        check_layer(layer);
        std::size_t count = 0;
        for (const auto& item : resident_[layer]) if (item.first.first == tile) ++count;
        return count;
    }

private:
    static bool valid_tail_payloads(
        const Tokens& tail, const std::array<Record, Layers>& payloads) {
        if (tail.empty()) {
            for (const auto& payload : payloads) if (!payload.empty()) return false;
            return true;
        }
        if (tail.size() > std::numeric_limits<std::size_t>::max() /
                              kFp16BytesPerTokenPerLayer) return false;
        const std::size_t expected = tail.size() * kFp16BytesPerTokenPerLayer;
        for (const auto& payload : payloads) if (payload.size() != expected) return false;
        return true;
    }
    static void validate_tail_payloads(
        const Tokens& tail, const std::array<Record, Layers>& payloads) {
        if (!valid_tail_payloads(tail, payloads))
            throw std::logic_error("snapshot rejected: per-layer FP16 tail payload mismatch");
    }

    static void check_layer(std::size_t layer) {
        if (layer >= Layers) throw std::out_of_range("QSA layer outside target geometry");
    }
    static void check_page(std::size_t page) {
        if (page >= kPagesPerTile) throw std::out_of_range("QSA page outside KVarN tile");
    }
    const Canonical& require_tile(std::size_t layer, std::size_t tile) const {
        check_layer(layer);
        const auto it = layers_[layer].find(tile);
        if (it == layers_[layer].end() || it->second.generation == 0)
            throw std::out_of_range("layer tile is not published");
        return it->second;
    }
    void validate_layer_extents() const {
        for (std::size_t layer = 0; layer < Layers; ++layer) {
            if (layers_[layer].size() != complete_tiles_)
                throw std::logic_error("snapshot rejected: layer tile count mismatch");
            for (std::size_t tile = 0; tile < complete_tiles_; ++tile)
                (void)require_tile(layer, tile);
        }
    }
    void release_reader() noexcept {
        if (active_readers_ != 0) --active_readers_;
    }

    std::array<std::map<std::size_t, Canonical>, Layers> layers_;
    std::array<std::map<std::pair<std::size_t, std::size_t>, Resident>, Layers> resident_;
    std::array<std::uint64_t, Layers> generations_{};
    Tokens pending_;
    Tokens tail_;
    std::array<Record, Layers> fp16_tail_by_layer_;
    std::size_t accepted_tokens_ = 0;
    std::size_t complete_tiles_ = 0;
    std::size_t active_readers_ = 0;
    bool maintenance_ = false;
};


template <std::size_t Layers>
using SessionLifecycleModelFor = SessionLifecycleModelT<Layers>;

using Snapshot = SnapshotT<kDefaultLayers>;
using SessionLifecycleModel = SessionLifecycleModelT<kDefaultLayers>;

} // namespace leones::kvarn::qsa::session
