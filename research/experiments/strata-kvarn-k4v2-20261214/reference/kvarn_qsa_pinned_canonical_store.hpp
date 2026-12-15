// SPDX-License-Identifier: Apache-2.0
// Host-only canonical tile store backed directly by mapped-pinned layer regions.
#pragma once

#include "kvarn_qsa_pinned_resources.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace leones::kvarn::qsa::pinned {

struct CanonicalTileView {
    const std::uint8_t* data = nullptr;
    std::size_t bytes = 0;
    std::uint64_t generation = 0;
};

struct CanonicalDeviceTileView {
    const std::uint8_t* data = nullptr;
    std::size_t bytes = 0;
    std::uint64_t generation = 0;
};

class CanonicalLayerView {
public:
    CanonicalLayerView(LayerResources& resources, const CanonicalBytePlan& plan,
                       std::size_t max_tiles)
        : resources_(&resources), bytes_per_token_(plan.bytes_per_token_per_layer),
          record_bytes_(plan.record_bytes_per_layer), max_tiles_(max_tiles),
          generations_(max_tiles, 0) {
        if (!resources.allocation || resources.sink_bytes != plan.sink_bytes_per_layer ||
            resources.fp16_tail_bytes != plan.tail_capacity_bytes_per_layer ||
            resources.canonical_records_bytes != canonical_checked_mul(
                max_tiles, plan.record_bytes_per_layer))
            throw std::invalid_argument("pinned layer resource layout disagrees with canonical geometry");
    }

    std::size_t sink_bytes() const noexcept { return resources_->sink_bytes; }
    std::size_t tail_capacity_bytes() const noexcept { return resources_->fp16_tail_bytes; }
    std::size_t tail_tokens() const noexcept { return tail_tokens_; }
    std::size_t tile_count() const noexcept { return published_tiles_; }
    std::size_t max_tiles() const noexcept { return max_tiles_; }

    const std::uint8_t* sink_data() const noexcept {
        return static_cast<const std::uint8_t*>(resources_->sink_cpu());
    }
    const std::uint8_t* tail_data() const noexcept {
        return static_cast<const std::uint8_t*>(resources_->fp16_tail_cpu());
    }
    const std::uint8_t* records_data() const noexcept {
        return static_cast<const std::uint8_t*>(resources_->canonical_records_cpu());
    }

    void write_sink(std::size_t offset, const std::vector<std::uint8_t>& bytes) {
        check_range(offset, bytes.size(), sink_bytes(), "pinned sink write outside allocation");
        if (!bytes.empty())
            std::memcpy(static_cast<std::uint8_t*>(resources_->sink_cpu()) + offset,
                        bytes.data(), bytes.size());
    }

    void replace_tail(const std::vector<std::uint8_t>& bytes, std::size_t token_count) {
        if (token_count > 127 ||
            token_count > std::numeric_limits<std::size_t>::max() / bytes_per_token_ ||
            bytes.size() != token_count * bytes_per_token_ ||
            bytes.size() > tail_capacity_bytes())
            throw std::invalid_argument("pinned FP16 tail extent is invalid");
        if (!bytes.empty())
            std::memcpy(resources_->fp16_tail_cpu(), bytes.data(), bytes.size());
        tail_tokens_ = token_count;
    }

    // The complete record is copied into its fixed slot before its generation
    // becomes visible. No allocation occurs in this publication operation.
    std::uint64_t publish_tile(std::size_t tile_id,
                               const std::vector<std::uint8_t>& record) {
        if (tile_id > published_tiles_ || tile_id >= max_tiles_)
            throw std::out_of_range("pinned canonical tile publication would create a gap");
        if (record.size() != record_bytes_)
            throw std::invalid_argument("pinned canonical tile record has wrong byte size");
        if (generations_[tile_id] == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("pinned canonical tile generation overflow");

        const std::uint64_t next_generation = generations_[tile_id] + 1;
        auto* destination = static_cast<std::uint8_t*>(resources_->canonical_records_cpu()) +
                            tile_id * record_bytes_;
        std::memcpy(destination, record.data(), record_bytes_);
        generations_[tile_id] = next_generation;
        if (tile_id == published_tiles_) ++published_tiles_;
        return next_generation;
    }

    CanonicalTileView tile(std::size_t tile_id) const {
        if (tile_id >= published_tiles_ || generations_[tile_id] == 0)
            throw std::out_of_range("pinned canonical tile is not published");
        return {records_data() + tile_id * record_bytes_, record_bytes_,
                generations_[tile_id]};
    }

    CanonicalDeviceTileView tile_device(std::size_t tile_id) const {
        const auto host = tile(tile_id);
        const auto* device_base =
            static_cast<const std::uint8_t*>(resources_->canonical_records_device());
        return {device_base + tile_id * record_bytes_, record_bytes_, host.generation};
    }

private:
    static void check_range(std::size_t offset, std::size_t length,
                            std::size_t capacity, const char* message) {
        if (offset > capacity || length > capacity - offset)
            throw std::out_of_range(message);
    }

    LayerResources* resources_ = nullptr;
    std::size_t bytes_per_token_ = 0;
    std::size_t record_bytes_ = 0;
    std::size_t max_tiles_ = 0;
    std::size_t published_tiles_ = 0;
    std::size_t tail_tokens_ = 0;
    std::vector<std::uint64_t> generations_;
};

class CanonicalPinnedStore {
public:
    explicit CanonicalPinnedStore(SessionResources& resources) {
        if (resources.layer_count() != CanonicalGeometry{}.qsa_layers ||
            resources.max_tiles() == 0)
            throw std::invalid_argument("pinned canonical session resources are not initialized");
        layers_.reserve(resources.layer_count());
        for (std::size_t layer = 0; layer < resources.layer_count(); ++layer)
            layers_.emplace_back(resources.layer(layer), resources.byte_plan(),
                                 resources.max_tiles());
    }

    CanonicalPinnedStore(const CanonicalPinnedStore&) = delete;
    CanonicalPinnedStore& operator=(const CanonicalPinnedStore&) = delete;
    CanonicalPinnedStore(CanonicalPinnedStore&&) = delete;
    CanonicalPinnedStore& operator=(CanonicalPinnedStore&&) = delete;

    std::size_t layer_count() const noexcept { return layers_.size(); }
    CanonicalLayerView& layer(std::size_t index) {
        if (index >= layers_.size()) throw std::out_of_range("pinned canonical layer index out of range");
        return layers_[index];
    }
    const CanonicalLayerView& layer(std::size_t index) const {
        if (index >= layers_.size()) throw std::out_of_range("pinned canonical layer index out of range");
        return layers_[index];
    }

private:
    // SessionResources must outlive this view and may only be released after
    // this store and every external reader have stopped using its pointers.
    std::vector<CanonicalLayerView> layers_;
};

} // namespace leones::kvarn::qsa::pinned
