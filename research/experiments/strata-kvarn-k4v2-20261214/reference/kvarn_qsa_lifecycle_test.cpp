#include "kvarn_qsa_lifecycle.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace leones::kvarn::qsa::lifecycle;

namespace {
int checks = 0;
void check(bool value, const std::string& message) {
    ++checks;
    if (!value) throw std::runtime_error(message);
}
std::vector<std::uint8_t> record(std::uint8_t seed) {
    return std::vector<std::uint8_t>(kCanonicalTileBytes, seed);
}
TileEncoder encoder(bool fail = false, std::uint8_t seed = 7) {
    return [=](const std::vector<std::uint64_t>& tokens, std::vector<std::uint8_t>& out) {
        if (tokens.size() != kGroupTokens || fail) return false;
        out = record(seed);
        return true;
    };
}
LaneDecoder decoder(bool fail = false) {
    return [=](const std::vector<std::uint8_t>& source, std::size_t page,
               std::vector<std::uint8_t>& out) {
        if (fail || source.size() != kCanonicalTileBytes || page >= kPagesPerTile) return false;
        out = {source.front(), static_cast<std::uint8_t>(page)};
        return true;
    };
}
std::vector<std::uint64_t> tokens(std::size_t n, std::uint64_t first = 0) {
    std::vector<std::uint64_t> out(n);
    for (std::size_t i=0;i<n;++i) out[i]=first+i;
    return out;
}
}

int main() {
    try {
        LifecycleModel model;
        model.append_draft(tokens(127));
        check(model.accept_pending(encoder()).empty(), "127 accepted tokens do not publish");
        check(model.committed_tokens()==127 && model.tail_tokens()==127, "partial accepted tail retained");
        model.cache_staging_lane(0,0,{1,2});
        check(model.read_staging_lane(0,0)==std::vector<std::uint8_t>({1,2}),
              "FP16 tail lane may be resident before tile publication");
        model.append_draft(tokens(2,127));
        model.reject_pending();
        check(model.committed_tokens()==127 && model.tail_tokens()==127, "rejected boundary draft changes nothing");
        model.append_draft(tokens(1,127));
        auto first=model.accept_pending(encoder());
        check(first.size()==1 && first[0].tile_id==0 && first[0].generation==1, "128th accepted token publishes tile zero");
        check(model.committed_tokens()==128 && model.tail_tokens()==0, "published tile clears staging");
        bool stale_staging=false;
        try { (void)model.read(0,0); } catch (const std::logic_error&) { stale_staging=true; }
        check(stale_staging, "publication invalidates pre-publication FP16 resident lane");
        model.refill(0,0,decoder());
        model.refill(0,31,decoder());
        check(model.read(0,0)==std::vector<std::uint8_t>({7,0}), "selected page decode and read");
        model.append_draft(tokens(128,128));
        auto second=model.accept_pending(encoder(false,9));
        check(second.size()==1 && second[0].tile_id==1, "second complete tile publishes in order");
        check(model.read(0,31)==std::vector<std::uint8_t>({7,31}), "unmodified tile keeps resident generation");
        bool missing=false;
        try { (void)model.read(1,0); } catch (const std::out_of_range&) { missing=true; }
        check(missing, "new tile is not resident until selected-lane refill");
    } catch (const std::exception& e) {
        std::cerr << "kvarn_qsa_lifecycle_test: FAIL: " << e.what() << "\n";
        return 1;
    }

    try {
        LifecycleModel model;
        model.append_draft(tokens(256));
        const auto before = model.committed_tokens();
        int encode_calls=0;
        TileEncoder fail_second=[&](const std::vector<std::uint64_t>& input,
                                    std::vector<std::uint8_t>& out) {
            ++encode_calls;
            if (input.size()!=kGroupTokens || encode_calls==2) return false;
            out=record(3);
            return true;
        };
        bool failed=false;
        try { (void)model.accept_pending(fail_second); } catch (const std::runtime_error&) { failed=true; }
        check(failed && encode_calls==2 && model.committed_tokens()==before &&
              model.pending_tokens()==256 && model.published_tiles()==0,
              "second-tile encoder failure aborts entire multi-tile transaction");
        auto published=model.accept_pending(encoder(false,3));
        check(published.size()==2 && published[0].tile_id==0 && published[1].tile_id==1,
              "retry publishes both tiles atomically and in order");
        model.refill(0,4,decoder());
        const auto old=model.read(0,4);
        model.append_draft(tokens(128,256));
        auto third=model.accept_pending(encoder(false,11));
        check(third.size()==1 && third[0].tile_id==2, "third tile publication");
        check(model.read(0,4)==old, "publishing another tile does not invalidate unrelated tile");
        model.restore_invalidate_residency();
        bool absent=false;
        try { (void)model.read(0,4); } catch (const std::out_of_range&) { absent=true; }
        check(absent, "restore invalidates resident pages");
        model.refill(0,4,decoder());
        check(model.read(0,4)==old, "selected lane refills from canonical record after restore");
        model.evict(0,4);
        bool evicted=false;
        try { (void)model.read(0,4); } catch (const std::out_of_range&) { evicted=true; }
        check(evicted && model.published_tiles()==3, "eviction drops residency but preserves canonical tiles");
    } catch (const std::exception& e) {
        std::cerr << "kvarn_qsa_lifecycle_test: FAIL: " << e.what() << "\n";
        return 1;
    }

    std::cout << "kvarn_qsa_lifecycle_test: " << checks << " checks passed\n";
    return 0;
}
