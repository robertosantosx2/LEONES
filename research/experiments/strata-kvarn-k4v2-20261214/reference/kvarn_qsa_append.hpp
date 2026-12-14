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

    std::vector<PublishedTile> accept_pending() {
        if (pending_.size() > std::numeric_limits<std::size_t>::max() - committed_tokens_)
            throw std::overflow_error("committed token count overflow");
        std::vector<PublishedTile> completed;
        for (const auto token : pending_) {
            staging_.push_back(token);
            ++committed_tokens_;
            if (staging_.size() == group_tokens_) {
                completed.push_back(PublishedTile{published_tiles_, std::move(staging_)});
                ++published_tiles_;
                staging_.clear();
                staging_.reserve(group_tokens_);
            }
        }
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
