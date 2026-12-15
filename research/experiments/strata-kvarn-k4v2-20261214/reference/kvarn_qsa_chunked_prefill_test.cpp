// SPDX-License-Identifier: Apache-2.0
#include "kvarn_qsa_chunked_prefill.hpp"
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace leones::kvarn::qsa;

static void require(bool value, const std::string& message) {
    if (!value) throw std::runtime_error(message);
}
static std::vector<std::uint64_t> sequence(std::uint64_t first, std::size_t count) {
    std::vector<std::uint64_t> out;
    out.reserve(count);
    for (std::size_t i = 0; i < count; ++i) out.push_back(first + i);
    return out;
}
static ChunkedPrefillTransactionModel::Encoder encoder() {
    return [](std::size_t id, const std::vector<std::uint64_t>& tile) {
        return std::vector<std::uint8_t>{
            static_cast<std::uint8_t>(id & 0xffU),
            static_cast<std::uint8_t>(tile.front() & 0xffU),
            static_cast<std::uint8_t>(tile.back() & 0xffU)};
    };
}

int main() {
    try {
        // Canonical boundary sizes: a partial tail is retained; exactly 128
        // publishes one record; 129 publishes one and retains one token.
        for (const std::size_t count : {127U, 128U, 129U}) {
            ChunkedPrefillTransactionModel model(128);
            const auto result = model.append_chunk(sequence(0, count), encoder());
            const std::size_t expected_tiles = count / 128U;
            require(result.size() == expected_tiles, "127/128/129 tile count");
            require(model.committed_tokens() == count, "boundary committed extent");
            require(model.published_tiles() == expected_tiles, "boundary published extent");
            require(model.staging_tokens() == count % 128U, "boundary FP16-tail model extent");
        }

        // Common chunk partitions must be equivalent to one contiguous append.
        const std::vector<std::vector<std::size_t>> partitions{
            {64, 64}, {127, 1}, {129, 127}, {17, 31, 80, 129, 255, 16}};
        for (const auto& chunks : partitions) {
            ChunkedPrefillTransactionModel model(128);
            std::uint64_t next = 0;
            std::vector<EncodedPrefillTile> all;
            for (const auto size : chunks) {
                auto produced = model.append_chunk(sequence(next, size), encoder());
                next += size;
                all.insert(all.end(), produced.begin(), produced.end());
            }
            require(model.committed_tokens() == next, "partition committed extent");
            require(model.published_tiles() == next / 128U, "partition published extent");
            require(model.staging_tokens() == next % 128U, "partition tail extent");
            for (std::size_t i = 0; i < all.size(); ++i) {
                require(all[i].tile_id == i, "partition monotonic tile IDs");
                require(all[i].token_ids.size() == 128, "partition full tile size");
                require(all[i].token_ids.front() == i * 128U, "partition tile first token");
                require(all[i].token_ids.back() == (i + 1U) * 128U - 1U,
                        "partition tile last token");
            }
        }

        // A chunk spanning three tiles must publish all three in order.
        ChunkedPrefillTransactionModel multi(128);
        const auto three = multi.append_chunk(sequence(0, 400), encoder());
        require(three.size() == 3 && multi.staging_tokens() == 16,
                "multi-tile chunk publishes three and retains 16");
        require(three[0].tile_id == 0 && three[2].tile_id == 2,
                "multi-tile chunk IDs");

        // Failure on encoder invocation N must leave the entire chunk
        // uncommitted, including earlier tiles encoded during this attempt.
        ChunkedPrefillTransactionModel atomic(128);
        (void)atomic.append_chunk(sequence(0, 64), encoder());
        std::size_t calls = 0;
        bool injected = false;
        try {
            (void)atomic.append_chunk(sequence(64, 320),
                [&calls](std::size_t id, const std::vector<std::uint64_t>& tile) {
                    ++calls;
                    if (calls == 2) throw std::runtime_error("injected encoder failure");
                    return std::vector<std::uint8_t>{
                        static_cast<std::uint8_t>(id), 
                        static_cast<std::uint8_t>(tile.front()),
                        static_cast<std::uint8_t>(tile.back())};
                });
        } catch (const std::runtime_error&) { injected = true; }
        require(injected && calls == 2, "second-tile failure injected");
        require(atomic.committed_tokens() == 64 && atomic.published_tiles() == 0 &&
                atomic.staging_tokens() == 64,
                "failed multi-tile chunk leaves all committed state unchanged");
        const auto retry = atomic.append_chunk(sequence(64, 320), encoder());
        require(retry.size() == 3 && retry.front().tile_id == 0 &&
                retry.back().tile_id == 2,
                "retry publishes all tiles from unchanged boundary");
        require(atomic.committed_tokens() == 384 && atomic.staging_tokens() == 0,
                "retry commits chunk exactly once");

        std::cout << "KVarN QSA chunked prefill transactions: PASS\n"
                  << "boundary_cases=127,128,129 partitions=4 failure_injection=2nd_tile\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "KVarN QSA chunked prefill transactions: FAIL: "
                  << error.what() << "\n";
        return 1;
    }
}
