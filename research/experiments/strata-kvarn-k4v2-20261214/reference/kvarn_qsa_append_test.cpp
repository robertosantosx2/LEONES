// SPDX-License-Identifier: Apache-2.0
#include "kvarn_qsa_append.hpp"
#include "kvarn_qsa_residency.hpp"
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace leones::kvarn::qsa;

static void require(bool v, const std::string& m) {
    if (!v) throw std::runtime_error(m);
}

int main() {
    try {
        AppendTransactionModel append(128);
        ResidencyModel residency;
        const std::vector<std::uint8_t> record_v1{1, 2, 3};
        const std::vector<std::uint8_t> record_v2{4, 5, 6};
        const std::vector<std::uint8_t> lane_v1{10, 11};
        const std::vector<std::uint8_t> lane_v2{20, 21};

        std::vector<std::uint64_t> first127;
        for (std::uint64_t i = 0; i < 127; ++i) first127.push_back(i);
        append.append_draft(first127);
        auto published = append.accept_pending();
        require(published.empty(), "127 accepted tokens do not publish a tile");
        require(append.staging_tokens() == 127 && append.published_tiles() == 0,
                "accepted partial tail remains staged");

        // A speculative token at the boundary is rejected: no tile publication.
        append.append_draft({127});
        append.reject_pending();
        require(append.staging_tokens() == 127 && append.published_tiles() == 0,
                "rejected boundary draft leaves committed tail unchanged");
        require(append.committed_tokens() == 127, "rejected token is not committed");

        // Accepting the same boundary token completes exactly one tile.
        append.append_draft({127});
        published = append.accept_pending();
        require(published.size() == 1 && published[0].tile_id == 0,
                "accepted boundary token publishes tile zero");
        require(published[0].token_ids.size() == 128 &&
                published[0].token_ids.front() == 0 &&
                published[0].token_ids.back() == 127,
                "published tile contains the accepted token sequence");
        require(append.staging_tokens() == 0 && append.committed_tokens() == 128,
                "full tile leaves no partial staging tail");

        // Once resident, incomplete appends do not alter canonical generation.
        require(residency.publish(0, record_v1), "initial canonical tile publication");
        residency.refill(0, 0, lane_v1);
        append.append_draft({128, 129, 130, 131, 132});
        published = append.accept_pending();
        require(published.empty() && append.staging_tokens() == 5,
                "five accepted tokens remain an unpublished tail");
        require(residency.generation(0) == 1 && residency.read(0, 0) == lane_v1,
                "partial append preserves current canonical and resident data");

        // Draft rejection after partial staging cannot change the accepted tail.
        append.append_draft({133, 134, 135});
        append.reject_pending();
        require(append.staging_tokens() == 5 && append.committed_tokens() == 133,
                "rejected draft after boundary preserves accepted staging");

        // Complete the second tile; publication invalidates every old resident lane.
        std::vector<std::uint64_t> rest;
        for (std::uint64_t i = 133; i < 256; ++i) rest.push_back(i);
        append.append_draft(rest);
        published = append.accept_pending();
        require(published.size() == 1 && published[0].tile_id == 1,
                "second tile publishes only after all 128 tokens are accepted");
        require(published[0].token_ids.front() == 128 &&
                published[0].token_ids.back() == 255,
                "second tile contains only accepted tokens");
        require(append.published_tiles() == 2 && append.staging_tokens() == 0,
                "two complete tiles committed");

        // Re-publishing tile zero models an updated canonical generation while
        // its old page is resident. Reads must fail until selected-lane refill.
        require(residency.publish(0, record_v2), "new canonical generation publishes");
        require(residency.generation(0) == 2 && !residency.is_current(0, 0),
                "publication makes old resident lane stale");
        bool stale_rejected = false;
        try { (void)residency.read(0, 0); }
        catch (const std::logic_error&) { stale_rejected = true; }
        require(stale_rejected, "stale resident lane cannot be read");
        residency.refill(0, 0, lane_v2);
        require(residency.read(0, 0) == lane_v2,
                "selected lane becomes readable after generation-two refill");

        AppendTransactionModel batch(4);
        batch.append_draft({10,11,12,13,14,15,16,17,18,19});
        const auto batch_tiles=batch.accept_pending();
        require(batch_tiles.size()==2,"single accepted batch publishes multiple tiles");
        require(batch_tiles[0].tile_id==0 && batch_tiles[1].tile_id==1,"batch tile IDs remain monotonic");
        require(batch_tiles[0].token_ids==std::vector<std::uint64_t>({10,11,12,13}) &&
                batch_tiles[1].token_ids==std::vector<std::uint64_t>({14,15,16,17}),
                "batch publication preserves token ordering");
        require(batch.staging()==std::vector<std::uint64_t>({18,19}) &&
                batch.committed_tokens()==10 && batch.published_tiles()==2,
                "batch leaves exact accepted partial tail");

        std::cout << "KVarN QSA append transactions: PASS\n"
                  << "committed_tokens=" << append.committed_tokens() << "\n"
                  << "published_tiles=" << append.published_tiles() << "\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "KVarN QSA append transactions: FAIL: " << e.what() << "\n";
        return 1;
    }
}
