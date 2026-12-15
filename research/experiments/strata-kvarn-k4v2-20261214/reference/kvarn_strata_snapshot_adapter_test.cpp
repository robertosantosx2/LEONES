#include "kvarn_strata_snapshot_adapter.hpp"

#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace leones::kvarn::strata_snapshot;

namespace {
int checks = 0;
void check(bool ok, const std::string& message) {
    ++checks;
    if (!ok) throw std::runtime_error(message);
}
std::vector<std::uint8_t> pattern(std::size_t n, std::uint8_t seed) {
    std::vector<std::uint8_t> out(n);
    for (std::size_t i=0;i<n;++i) out[i]=static_cast<std::uint8_t>((i*37U+seed)%251U);
    return out;
}
ConversationKvParts fixture(std::uint64_t tokens, const Geometry& g, bool indexer=true) {
    Layout l;
    check(calculate_layout(tokens,g,indexer,l),"fixture layout");
    ConversationKvParts out;
    check(describe(out,l,g,pattern(l.packed_bytes,11),pattern(l.staging_bytes,29),
                   pattern(l.pooled_bytes,47)),"fixture describe");
    return out;
}
}

int main() {
    try {
        Geometry g;
        g.idx_dim=64;
        Layout l;
        check(calculate_layout(128,g,true,l),"sink-only layout");
        check(l.cells==128 && l.complete_tiles==0 && l.tail_tokens==0,"sink-only extents");
        check(l.packed_bytes==0 && l.staging_bytes==128U*2U*2U*256U*2U,"sink-only byte geometry");
        check(l.pooled_rows==33 && l.pooled_bytes==33U*64U*4U,"indexer spare row retained");

        check(calculate_layout(385,g,true,l),"multi-tile layout");
        check(l.cells==388 && l.complete_tiles==2 && l.tail_tokens==1,"QSA page rounding and tile tail");
        check(l.packed_bytes==2U*2U*32768U,"complete aligned records across both KV heads");
        check(l.staging_bytes==129U*2U*2U*256U*2U,"sink plus one-token FP16 tail");

        auto source=fixture(385,g);
        check(validate(source,385,g,true),"valid five-part ConversationKv envelope");
        check(source.format==kFormatK4V2G128V1 && source.k_scale.empty() && source.v_scale.empty(),
              "stable KVarN format tag and reserved empty metadata parts");

        auto full=fixture(385,g);
        ConversationKvParts destination=fixture(256,g);
        const auto old_destination=destination;
        check(!restore_prefix(destination,source,385,127,g,true,{}),"prefix below fixed FP16 sink rejected");
        check(destination.k==old_destination.k && destination.v==old_destination.v,
              "invalid prefix leaves destination untouched");

        std::uint64_t decoded_tile=std::numeric_limits<std::uint64_t>::max();
        std::uint64_t decoded_tokens=0;
        PrefixTileDecoder decoder=[&](const std::uint8_t* bytes,std::size_t n,std::uint64_t tokens,
                                      std::vector<std::uint8_t>& out) {
            check(n==2U*32768U,"decoder receives both heads of exactly one aligned tile");
            decoded_tile=static_cast<std::uint64_t>(bytes-source.k.data())/n;
            decoded_tokens=tokens;
            out=pattern(static_cast<std::size_t>(tokens)*2U*2U*256U*2U,91);
            return true;
        };

        check(restore_prefix(destination,source,385,129,g,true,decoder),"decode one token from first packed tile");
        check(destination.k.empty() && destination.v.size()==129U*2U*2U*256U*2U,
              "129-token prefix stores sink plus decoded tail, no partial packed record");
        check(decoded_tile==0 && decoded_tokens==1,"first tile selected for 129-token prefix");

        check(restore_prefix(destination,source,385,255,g,true,decoder),"decode 127 tokens from first packed tile");
        check(decoded_tile==0 && decoded_tokens==127,"127-token partial tile decode");

        decoded_tile=std::numeric_limits<std::uint64_t>::max();
        check(restore_prefix(destination,source,385,256,g,true,{}),"exact tile boundary needs no decoder");
        check(destination.k.size()==2U*32768U && destination.v.size()==128U*2U*2U*256U*2U,
              "exact boundary retains one full tile and sink only");
        check(restore_prefix(destination,source,385,257,g,true,decoder),"decode one token from second packed tile");
        check(decoded_tile==1 && decoded_tokens==1,"second tile selected for 257-token prefix");
        check(restore_prefix(destination,source,385,384,g,true,{}),"two complete tiles boundary");
        check(destination.k.size()==2U*2U*32768U,"both complete tiles retained");
        check(restore_prefix(destination,source,385,385,g,true,{}),"source FP16 tail copied without decoder");
        check(destination.k==source.k && destination.v==source.v && destination.pooled==source.pooled,
              "full-extent prefix equals source parts");

        auto bad=source;
        bad.format=2;
        check(!validate(bad,385,g,true),"legacy Q4 format cannot alias KVarN");
        bad=source; bad.k.pop_back();
        check(!validate(bad,385,g,true),"truncated packed record rejected");
        bad=source; bad.v_scale.push_back(0);
        check(!validate(bad,385,g,true),"reserved metadata part must remain empty");
        bad=source; bad.head_dim=128;
        check(!validate(bad,385,g,true),"geometry mismatch rejected");
        bad=source; bad.pooled.pop_back();
        check(!validate(bad,385,g,true),"truncated indexer part rejected");

        auto before=destination;
        PrefixTileDecoder failing=[](const std::uint8_t*,std::size_t,std::uint64_t,
                                     std::vector<std::uint8_t>&){return false;};
        check(!restore_prefix(destination,source,385,129,g,true,failing),"decoder failure rejected");
        check(destination.k==before.k && destination.v==before.v &&
              destination.pooled==before.pooled,"decoder failure is transactional");

        Geometry overflow=g;
        overflow.idx_dim=std::numeric_limits<std::uint64_t>::max();
        check(!calculate_layout(385,overflow,true,l),"pooled byte overflow rejected");
        check(!calculate_layout(static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()),g,true,l),
              "rounded QSA cell extent outside signed metadata rejected");
        check(!calculate_layout(385,g,false,l) && l.pooled_bytes==0,"indexer-free draft part is empty");

        std::cout<<"kvarn_strata_snapshot_adapter_test: "<<checks<<" checks passed\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"kvarn_strata_snapshot_adapter_test: FAIL: "<<e.what()<<"\n";
        return 1;
    }
}
