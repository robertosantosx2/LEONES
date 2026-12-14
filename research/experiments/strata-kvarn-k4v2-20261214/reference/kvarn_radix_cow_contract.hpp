// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

namespace leones::kvarn::radix {

// Models the 64-token physical macro-page / 128-token KVarN tile boundary.
// It is not the Strata Radix allocator and does not model CUDA memory.
class CowTileContract {
public:
    static constexpr std::size_t macro_tokens = 64;
    static constexpr std::size_t tile_tokens = 128;

    struct MacroPage {
        std::uint64_t id = 0;
        std::size_t refs = 1;
        std::uint64_t generation = 0;
        std::vector<std::uint8_t> payload;
    };

    std::uint64_t publish_tile(std::uint64_t logical_tile,
                               const std::array<std::vector<std::uint8_t>,2>& encoded_halves,
                               bool fail_before_publish = false) {
        if (encoded_halves[0].empty() || encoded_halves[1].empty())
            throw std::invalid_argument("both macro-page halves must be encoded");
        // Prepare both pages before changing the visible tile mapping.
        std::array<MacroPage,2> staged;
        for(std::size_t i=0;i<2;++i) {
            staged[i].id=next_id_++;
            staged[i].generation=next_generation_;
            staged[i].payload=encoded_halves[i];
        }
        if (fail_before_publish) throw std::runtime_error("injected tile publish failure");
        const auto generation=next_generation_++;
        staged[0].generation=generation; staged[1].generation=generation;
        pages_[staged[0].id]=std::move(staged[0]);
        pages_[staged[1].id]=std::move(staged[1]);
        visible_[logical_tile]={staged[0].id,staged[1].id};
        return generation;
    }

    void share_prefix(std::uint64_t logical_tile, std::uint64_t alias_tile) {
        const auto it=visible_.find(logical_tile);
        if(it==visible_.end()) throw std::out_of_range("source tile not published");
        visible_[alias_tile]=it->second;
        for(auto id:it->second) ++pages_.at(id).refs;
    }

    void detach_for_write(std::uint64_t logical_tile) {
        auto it=visible_.find(logical_tile);
        if(it==visible_.end()) throw std::out_of_range("tile not published");
        // Detach both macro-pages as one generation, even if only one half
        // was shared. This prevents a mixed-generation 128-token tile.
        const auto generation=next_generation_++;
        std::array<std::uint64_t,2> detached{};
        for(std::size_t i=0;i<2;++i) {
            const auto& src=pages_.at(it->second[i]);
            auto copy=src;
            copy.id=next_id_++;
            copy.refs=1;
            copy.generation=generation;
            if(src.refs>1) --pages_.at(src.id).refs;
            detached[i]=copy.id;
            pages_[copy.id]=std::move(copy);
        }
        it->second=detached;
    }

    bool tile_is_atomic(std::uint64_t logical_tile) const {
        const auto it=visible_.find(logical_tile);
        if(it==visible_.end()) return false;
        const auto&a=pages_.at(it->second[0]); const auto&b=pages_.at(it->second[1]);
        return a.generation==b.generation;
    }
    const MacroPage& page(std::uint64_t id) const { return pages_.at(id); }
    std::array<std::uint64_t,2> mapping(std::uint64_t tile) const { return visible_.at(tile); }

private:
    std::uint64_t next_id_=1, next_generation_=1;
    std::unordered_map<std::uint64_t,MacroPage> pages_;
    std::unordered_map<std::uint64_t,std::array<std::uint64_t,2>> visible_;
};

} // namespace leones::kvarn::radix
