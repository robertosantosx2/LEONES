// SPDX-License-Identifier: Apache-2.0
// Host-side transaction model for accepted-token KVarN tile publication.
#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace leones::kvarn::qsa {

struct PublishedTile {
    std::size_t tile_id = 0;
    std::vector<std::uint64_t> token_ids;
};

// Draft tokens are isolated from committed staging. Only accept_pending()
// moves tokens into the canonical 128-token sequence. Rejection is a no-op
// on committed staging and therefore cannot publish or mutate a tile.
class AppendTransactionModel {
public:
    explicit AppendTransactionModel(std::size_t group_tokens = 128)
        : group_tokens_(group_tokens) {
        if (group_tokens_ == 0) throw std::invalid_argument("zero KVarN group size");
        staging_.reserve(group_tokens_);
    }

    void append_draft(const std::vector<std::uint64_t>& token_ids) {
        if (token_ids.size() > std::numeric_limits<std::size_t>::max() - pending_.size())
            throw std::overflow_error("pending token count overflow");
        pending_.insert(pending_.end(), token_ids.begin(), token_ids.end());
    }

    // Strong exception guarantee: build every completed tile and the next
    // partial tail off to the side. Committed counters and staging change only
    // after all allocations/copies have succeeded.
    std::vector<PublishedTile> accept_pending() {
        if (pending_.size() > std::numeric_limits<std::size_t>::max() - committed_tokens_ ||
            pending_.size() > std::numeric_limits<std::size_t>::max() - staging_.size())
            throw std::overflow_error("accepted token extent overflow");
        const std::size_t total = staging_.size() + pending_.size();
        const std::size_t completed_count = total / group_tokens_;
        if (completed_count > std::numeric_limits<std::size_t>::max() - published_tiles_)
            throw std::overflow_error("published tile count overflow");

        std::vector<PublishedTile> completed;
        completed.reserve(completed_count);
        std::vector<std::uint64_t> candidate = staging_;
        candidate.reserve(group_tokens_);
        std::size_t next_tile = published_tiles_;
        for (const auto token : pending_) {
            candidate.push_back(token);
            if (candidate.size() == group_tokens_) {
                completed.push_back(PublishedTile{next_tile++, candidate});
                candidate.clear();
            }
        }

        staging_.swap(candidate);
        committed_tokens_ += pending_.size();
        published_tiles_ = next_tile;
        pending_.clear();
        return completed;
    }

    void reject_pending() noexcept { pending_.clear(); }

    std::size_t pending_tokens() const noexcept { return pending_.size(); }
    std::size_t staging_tokens() const noexcept { return staging_.size(); }
    std::size_t published_tiles() const noexcept { return published_tiles_; }
    std::size_t committed_tokens() const noexcept { return committed_tokens_; }
    const std::vector<std::uint64_t>& staging() const noexcept { return staging_; }

private:
    std::size_t group_tokens_;
    std::size_t committed_tokens_ = 0;
    std::size_t published_tiles_ = 0;
    std::vector<std::uint64_t> staging_;
    std::vector<std::uint64_t> pending_;
};

} // namespace leones::kvarn::qsa
