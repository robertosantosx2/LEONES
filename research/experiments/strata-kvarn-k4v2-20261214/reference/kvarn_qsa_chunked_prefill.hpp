// SPDX-License-Identifier: Apache-2.0
// Host-side contract for chunked KVarN prefill and atomic tile publication.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace leones::kvarn::qsa {

struct EncodedPrefillTile {
    std::size_t tile_id = 0;
    std::vector<std::uint64_t> token_ids;
    std::vector<std::uint8_t> record;
};

// Each append_chunk() is one accepted prefill transaction. A chunk may split
// a tile or complete several tiles. All newly completed records are encoded
// before any committed extent, tail, or published record is changed.
class ChunkedPrefillTransactionModel {
public:
    using Encoder = std::function<std::vector<std::uint8_t>(
        std::size_t, const std::vector<std::uint64_t>&)>;

    explicit ChunkedPrefillTransactionModel(std::size_t group_tokens = 128)
        : group_tokens_(group_tokens) {
        if (group_tokens_ == 0) throw std::invalid_argument("zero KVarN group size");
        staging_.reserve(group_tokens_);
    }

    std::vector<EncodedPrefillTile> append_chunk(
        const std::vector<std::uint64_t>& accepted_tokens, const Encoder& encode) {
        if (!encode) throw std::invalid_argument("missing KVarN tile encoder");
        if (accepted_tokens.size() > std::numeric_limits<std::size_t>::max() - committed_tokens_ ||
            accepted_tokens.size() > std::numeric_limits<std::size_t>::max() - staging_.size())
            throw std::overflow_error("prefill accepted extent overflow");

        std::vector<std::uint64_t> candidate = staging_;
        candidate.reserve(staging_.size() + accepted_tokens.size());
        candidate.insert(candidate.end(), accepted_tokens.begin(), accepted_tokens.end());
        const std::size_t completed_count = candidate.size() / group_tokens_;
        if (completed_count > std::numeric_limits<std::size_t>::max() - published_tiles_)
            throw std::overflow_error("prefill tile count overflow");

        std::vector<EncodedPrefillTile> completed;
        completed.reserve(completed_count);
        std::size_t next_tile = published_tiles_;
        std::size_t offset = 0;
        for (std::size_t i = 0; i < completed_count; ++i) {
            std::vector<std::uint64_t> tile(
                candidate.begin() + static_cast<std::ptrdiff_t>(offset),
                candidate.begin() + static_cast<std::ptrdiff_t>(offset + group_tokens_));
            auto record = encode(next_tile, tile);
            completed.push_back(EncodedPrefillTile{next_tile, std::move(tile), std::move(record)});
            ++next_tile;
            offset += group_tokens_;
        }

        std::vector<std::uint64_t> tail(
            candidate.begin() + static_cast<std::ptrdiff_t>(offset), candidate.end());
        staging_.swap(tail);
        committed_tokens_ += accepted_tokens.size();
        published_tiles_ = next_tile;
        return completed;
    }

    std::size_t committed_tokens() const noexcept { return committed_tokens_; }
    std::size_t published_tiles() const noexcept { return published_tiles_; }
    std::size_t staging_tokens() const noexcept { return staging_.size(); }
    const std::vector<std::uint64_t>& staging() const noexcept { return staging_; }

private:
    std::size_t group_tokens_;
    std::size_t committed_tokens_ = 0;
    std::size_t published_tiles_ = 0;
    std::vector<std::uint64_t> staging_;
};

} // namespace leones::kvarn::qsa
