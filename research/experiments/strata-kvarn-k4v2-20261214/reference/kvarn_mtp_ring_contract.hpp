// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace leones::kvarn::mtp {

// Deliberately separate from KVarN canonical tiles. This models Strata's
// existing QSA MTP draft ring (4-token pages), not a KVarN snapshot format.
class RingContract {
public:
    explicit RingContract(std::size_t capacity_tokens, std::size_t page_tokens = 4)
        : capacity_tokens_(capacity_tokens), page_tokens_(page_tokens),
          slots_(capacity_tokens / page_tokens) {
        if (!capacity_tokens || !page_tokens || capacity_tokens % page_tokens)
            throw std::invalid_argument("ring capacity must be a nonzero page multiple");
    }

    void append_committed(std::size_t token_count) {
        if (token_count > static_cast<std::size_t>(-1) - committed_tokens_)
            throw std::overflow_error("ring committed token counter overflow");
        for (std::size_t i=0;i<token_count;++i) {
            const auto logical=committed_tokens_++;
            const auto slot=(logical/page_tokens_)%slots_.size();
            slots_[slot]=logical/page_tokens_;
        }
    }

    std::vector<std::size_t> restore_pages(std::size_t requested_tokens) const {
        const auto count=std::min(requested_tokens,committed_tokens_);
        const auto first=committed_tokens_-count;
        if (!count) return {};
        const auto first_page=first/page_tokens_;
        const auto last_page=(committed_tokens_-1)/page_tokens_;
        std::vector<std::size_t> pages;
        for(auto p=first_page;p<=last_page;++p) pages.push_back(p);
        return pages;
    }

    bool page_is_resident(std::size_t logical_page) const {
        const auto slot=logical_page%slots_.size();
        return slots_[slot] && *slots_[slot]==logical_page;
    }

    std::size_t committed_tokens() const noexcept { return committed_tokens_; }
    std::size_t capacity_tokens() const noexcept { return capacity_tokens_; }
    std::size_t page_tokens() const noexcept { return page_tokens_; }

private:
    // Optional logical page marker; nullopt represented by sentinel.
    static constexpr std::size_t empty = static_cast<std::size_t>(-1);
    struct Slot {
        std::size_t page = empty;
    };
    std::size_t capacity_tokens_;
    std::size_t page_tokens_;
    std::size_t committed_tokens_ = 0;
    std::vector<std::size_t> slots_;
};

} // namespace leones::kvarn::mtp
