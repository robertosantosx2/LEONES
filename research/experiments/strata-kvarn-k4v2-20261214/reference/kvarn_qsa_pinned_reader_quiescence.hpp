// SPDX-License-Identifier: Apache-2.0
// Mutex-backed host model for reader leases over pinned canonical KVarN records.
#pragma once

#include "kvarn_qsa_pinned_canonical_store.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace leones::kvarn::qsa::pinned {

class QuiescentCanonicalStore {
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
                owner_->release_reader(layer_, tile_);
                owner_ = nullptr;
            }
        }
        bool active() const noexcept { return owner_ != nullptr; }
        std::size_t layer() const noexcept { return layer_; }
        std::size_t tile() const noexcept { return tile_; }
        std::uint64_t generation() const noexcept { return generation_; }
    private:
        friend class QuiescentCanonicalStore;
        ReadLease(QuiescentCanonicalStore* owner, std::size_t layer,
                  std::size_t tile, std::uint64_t generation) noexcept
            : owner_(owner), layer_(layer), tile_(tile), generation_(generation) {}
        QuiescentCanonicalStore* owner_ = nullptr;
        std::size_t layer_ = 0;
        std::size_t tile_ = 0;
        std::uint64_t generation_ = 0;
    };

    struct PublishedRead {
        ReadLease lease;
        CanonicalTileView view;
    };

    class MaintenanceLease {
    public:
        MaintenanceLease() = default;
        MaintenanceLease(const MaintenanceLease&) = delete;
        MaintenanceLease& operator=(const MaintenanceLease&) = delete;
        MaintenanceLease(MaintenanceLease&& other) noexcept
            : owner_(std::exchange(other.owner_, nullptr)) {}
        MaintenanceLease& operator=(MaintenanceLease&& other) noexcept {
            if (this != &other) {
                release();
                owner_ = std::exchange(other.owner_, nullptr);
            }
            return *this;
        }
        ~MaintenanceLease() { release(); }
        void release() noexcept {
            if (owner_) {
                owner_->release_maintenance();
                owner_ = nullptr;
            }
        }
        bool active() const noexcept { return owner_ != nullptr; }
    private:
        friend class QuiescentCanonicalStore;
        explicit MaintenanceLease(QuiescentCanonicalStore* owner) noexcept : owner_(owner) {}
        QuiescentCanonicalStore* owner_ = nullptr;
    };

    explicit QuiescentCanonicalStore(SessionResources& resources)
        : store_(resources) {}

    QuiescentCanonicalStore(const QuiescentCanonicalStore&) = delete;
    QuiescentCanonicalStore& operator=(const QuiescentCanonicalStore&) = delete;
    QuiescentCanonicalStore(QuiescentCanonicalStore&&) = delete;
    QuiescentCanonicalStore& operator=(QuiescentCanonicalStore&&) = delete;

    std::size_t layer_count() const noexcept { return store_.layer_count(); }

    // Publication is tile-scoped: readers of one tile block replacement of
    // that tile, while unrelated tiles/layers can continue to publish.
    bool try_publish(std::size_t layer, std::size_t tile,
                     const std::vector<std::uint8_t>& record) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (maintenance_active_) return false;
        const auto it = readers_.find({layer, tile});
        if (it != readers_.end() && it->second != 0) return false;
        (void)store_.layer(layer); // validate layer before changing pinned bytes
        store_.layer(layer).publish_tile(tile, record);
        return true;
    }

    // Atomically commits a canonical generation and acquires the reader
    // lease that protects its bytes for asynchronous decode/attention.
    // This closes the publish-then-begin_read race between separate calls.
    std::optional<PublishedRead> try_publish_and_begin_read(
        std::size_t layer, std::size_t tile,
        const std::vector<std::uint8_t>& record) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (maintenance_active_ ||
            active_readers_ == std::numeric_limits<std::size_t>::max())
            return std::nullopt;

        auto& canonical_layer = store_.layer(layer); // validate before mutation
        const auto key = std::make_pair(layer, tile);
        auto inserted = readers_.try_emplace(key, 0);
        auto it = inserted.first;
        if (it->second != 0) {
            if (inserted.second) readers_.erase(it);
            return std::nullopt;
        }

        CanonicalTileView view;
        try {
            (void)canonical_layer.publish_tile(tile, record);
            view = canonical_layer.tile(tile);
        } catch (...) {
            if (inserted.second) readers_.erase(it);
            throw;
        }

        it->second = 1;
        ++active_readers_;
        return PublishedRead{ReadLease(this, layer, tile, view.generation), view};
    }

    ReadLease begin_read(std::size_t layer, std::size_t tile) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (maintenance_active_)
            throw std::logic_error("pinned KVarN reads blocked by maintenance");
        const auto view = store_.layer(layer).tile(tile);
        const auto key = std::make_pair(layer, tile);
        const auto it = readers_.find(key);
        const std::size_t count = it == readers_.end() ? 0 : it->second;
        if (count == std::numeric_limits<std::size_t>::max() ||
            active_readers_ == std::numeric_limits<std::size_t>::max())
            throw std::overflow_error("pinned KVarN reader count overflow");
        readers_[key] = count + 1;
        ++active_readers_;
        return ReadLease(this, layer, tile, view.generation);
    }

    CanonicalTileView read(const ReadLease& lease) const {
        if (lease.owner_ != this || !lease.active())
            throw std::invalid_argument("foreign or inactive pinned KVarN read lease");
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = readers_.find({lease.layer_, lease.tile_});
        if (it == readers_.end() || it->second == 0)
            throw std::logic_error("pinned KVarN reader lease is no longer active");
        const auto view = store_.layer(lease.layer_).tile(lease.tile_);
        if (view.generation != lease.generation_)
            throw std::logic_error("pinned KVarN reader generation changed while leased");
        return view;
    }

    CanonicalDeviceTileView device_read(const ReadLease& lease) const {
        if (lease.owner_ != this || !lease.active())
            throw std::invalid_argument("foreign or inactive pinned KVarN read lease");
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = readers_.find({lease.layer_, lease.tile_});
        if (it == readers_.end() || it->second == 0)
            throw std::logic_error("pinned KVarN reader lease is no longer active");
        const auto view = store_.layer(lease.layer_).tile_device(lease.tile_);
        if (view.generation != lease.generation_)
            throw std::logic_error("pinned KVarN device generation changed while leased");
        return view;
    }

    MaintenanceLease try_begin_maintenance() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (maintenance_active_ || active_readers_ != 0) return MaintenanceLease{};
        maintenance_active_ = true;
        return MaintenanceLease(this);
    }

    std::size_t active_readers_total() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return active_readers_;
    }

    std::size_t active_readers(std::size_t layer, std::size_t tile) const {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = readers_.find({layer, tile});
        return it == readers_.end() ? 0 : it->second;
    }

    bool maintenance_active() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return maintenance_active_;
    }

private:
    void release_reader(std::size_t layer, std::size_t tile) noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = readers_.find({layer, tile});
        if (it != readers_.end() && it->second != 0) {
            --it->second;
            if (active_readers_ != 0) --active_readers_;
            if (it->second == 0) readers_.erase(it);
        }
    }

    void release_maintenance() noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        maintenance_active_ = false;
    }

    CanonicalPinnedStore store_;
    mutable std::mutex mutex_;
    std::map<std::pair<std::size_t, std::size_t>, std::size_t> readers_;
    std::size_t active_readers_ = 0;
    bool maintenance_active_ = false;
};

} // namespace leones::kvarn::qsa::pinned
