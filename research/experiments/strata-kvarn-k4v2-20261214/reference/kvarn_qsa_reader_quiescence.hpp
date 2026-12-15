// SPDX-License-Identifier: Apache-2.0
// Host-only QSA reader-quiescence and generation-publication contract.
#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <mutex>
#include <stdexcept>
#include <utility>
#include <vector>

namespace leones::kvarn::qsa::quiescence {

class ReaderQuiescenceModel {
private:
    struct TileState {
        std::uint64_t generation = 0;
        std::size_t active_readers = 0;
        std::vector<std::uint8_t> record;
    };

public:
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
            if (owner_ != nullptr) {
                owner_->release_maintenance();
                owner_ = nullptr;
            }
        }
        bool active() const noexcept { return owner_ != nullptr; }
    private:
        friend class ReaderQuiescenceModel;
        explicit MaintenanceLease(ReaderQuiescenceModel* owner) noexcept : owner_(owner) {}
        ReaderQuiescenceModel* owner_ = nullptr;
    };

    class ReadLease {
    public:
        ReadLease() = default;
        ReadLease(const ReadLease&) = delete;
        ReadLease& operator=(const ReadLease&) = delete;

        ReadLease(ReadLease&& other) noexcept
            : owner_(std::exchange(other.owner_, nullptr)),
              tile_id_(other.tile_id_), generation_(other.generation_) {}

        ReadLease& operator=(ReadLease&& other) noexcept {
            if (this != &other) {
                release();
                owner_ = std::exchange(other.owner_, nullptr);
                tile_id_ = other.tile_id_;
                generation_ = other.generation_;
            }
            return *this;
        }

        ~ReadLease() { release(); }

        void release() noexcept {
            if (owner_ != nullptr) {
                owner_->release_reader(tile_id_);
                owner_ = nullptr;
            }
        }

        bool active() const noexcept { return owner_ != nullptr; }
        std::size_t tile_id() const noexcept { return tile_id_; }
        std::uint64_t generation() const noexcept { return generation_; }

    private:
        friend class ReaderQuiescenceModel;
        ReadLease(ReaderQuiescenceModel* owner, std::size_t tile_id,
                  std::uint64_t generation) noexcept
            : owner_(owner), tile_id_(tile_id), generation_(generation) {}

        ReaderQuiescenceModel* owner_ = nullptr;
        std::size_t tile_id_ = 0;
        std::uint64_t generation_ = 0;
    };

    explicit ReaderQuiescenceModel(std::size_t record_bytes)
        : record_bytes_(record_bytes) {
        if (record_bytes_ == 0) throw std::invalid_argument("canonical record size must be nonzero");
    }

    // Candidate bytes are copied before taking the publication lock. Publication
    // is refused while any reader pins this tile; other tiles remain independent.
    bool try_publish(std::size_t tile_id, const std::vector<std::uint8_t>& record) {
        if (record.size() != record_bytes_)
            throw std::invalid_argument("canonical record has an invalid size");
        std::vector<std::uint8_t> candidate(record);
        std::lock_guard<std::mutex> lock(mutex_);
        if (maintenance_active_) return false;
        auto& tile = tiles_[tile_id];
        if (tile.active_readers != 0) return false;
        if (tile.generation == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("canonical tile generation overflow");
        tile.record.swap(candidate);
        ++tile.generation;
        return true;
    }

    ReadLease begin_read(std::size_t tile_id) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (maintenance_active_)
            throw std::logic_error("QSA reads are blocked by snapshot/restore maintenance");
        const auto it = tiles_.find(tile_id);
        if (it == tiles_.end() || it->second.generation == 0)
            throw std::out_of_range("cannot pin an unpublished KVarN tile");
        if (it->second.active_readers == std::numeric_limits<std::size_t>::max())
            throw std::overflow_error("active QSA reader count overflow");
        if (active_readers_ == std::numeric_limits<std::size_t>::max())
            throw std::overflow_error("global QSA reader count overflow");
        ++it->second.active_readers;
        ++active_readers_;
        return ReadLease(this, tile_id, it->second.generation);
    }

    // The returned reference remains stable while lease is active: publication
    // cannot replace this tile's record until the final lease is released.
    const std::vector<std::uint8_t>& record(const ReadLease& lease) const {
        if (lease.owner_ != this) throw std::invalid_argument("read lease belongs to another model");
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = tiles_.find(lease.tile_id_);
        if (it == tiles_.end() || it->second.generation != lease.generation_ ||
            it->second.active_readers == 0)
            throw std::logic_error("read lease no longer pins the requested generation");
        return it->second.record;
    }

    // Snapshot/restore takes an exclusive maintenance lease. It succeeds only
    // at global reader quiescence and prevents new readers/publications until
    // the lease is released, closing the check-then-act race around snapshots.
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

    std::uint64_t generation(std::size_t tile_id) const {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = tiles_.find(tile_id);
        return it == tiles_.end() ? 0 : it->second.generation;
    }

    std::size_t active_readers(std::size_t tile_id) const {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = tiles_.find(tile_id);
        return it == tiles_.end() ? 0 : it->second.active_readers;
    }

private:
    void release_reader(std::size_t tile_id) noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = tiles_.find(tile_id);
        if (it != tiles_.end() && it->second.active_readers != 0) {
            --it->second.active_readers;
            if (active_readers_ != 0) --active_readers_;
        }
    }

    void release_maintenance() noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        maintenance_active_ = false;
    }

    const std::size_t record_bytes_;
    mutable std::mutex mutex_;
    std::map<std::size_t, TileState> tiles_;
    std::size_t active_readers_ = 0;
    bool maintenance_active_ = false;
};

} // namespace leones::kvarn::qsa::quiescence
