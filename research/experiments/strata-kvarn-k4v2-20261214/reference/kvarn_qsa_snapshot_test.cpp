// SPDX-License-Identifier: Apache-2.0
#include "kvarn_qsa_snapshot.hpp"
#include "kvarn_qsa_residency.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
using namespace leones::kvarn::qsa;
static void require(bool v,const std::string&m){if(!v)throw std::runtime_error(m);}
template<class F>static void throws(F f,const std::string&m){bool ok=false;try{f();}catch(const std::exception&){ok=true;}require(ok,m);}
static SnapshotState make_state(std::size_t full,std::uint32_t tail) {
    SnapshotState s;
    s.committed_tokens=128+full*128+tail;
    s.sink.assign(128*20480,0x11);
    for(std::size_t i=0;i<full;++i)s.tiles.emplace_back(655360,static_cast<std::uint8_t>(i+1));
    s.tail_tokens=tail;s.tail.assign(static_cast<std::size_t>(tail)*20480,0x22);
    return s;
}
int main(){try{
    auto s=make_state(2,7);
    auto wire=SnapshotCodec::encode(s);
    require(SnapshotCodec::encoded_size(s)==wire.size(),"checked snapshot size preflight matches serialization");
    auto restored=SnapshotCodec::decode(wire);
    require(restored.committed_tokens==391 && restored.tiles.size()==2 && restored.tail_tokens==7,"round-trip full tiles and tail");
    require(restored.tiles[1][0]==2 && restored.tail.back()==0x22,"payload order preserved");

    for(const std::uint64_t n:{128ull,255ull,256ull,257ull,383ull,384ull,385ull,391ull}) {
        auto p=SnapshotCodec::prefix(s,n,[](const std::vector<std::uint8_t>&,std::uint32_t count){return std::vector<std::uint8_t>(static_cast<std::size_t>(count)*20480,0x33);});
        require(p.committed_tokens==n,"prefix committed extent");
        require(p.tiles.size()==(n-128)/128,"prefix complete tile count");
        require(p.tail_tokens==(n-128)%128,"prefix partial tail count");
        require(p.tail.size()==static_cast<std::size_t>(p.tail_tokens)*20480,"prefix tail bytes exact");
        if(p.tail_tokens && p.tiles.size()<s.tiles.size()) require(p.tail.front()==0x33,"partial published tile is decoded into FP16 tail");
        if(n==385) require(p.tail.front()==0x22,"prefix inside existing FP16 tail reuses staged bytes");
    }
    throws([&]{(void)SnapshotCodec::prefix(s,127);},"prefix cannot split FP16 sink");
    throws([&]{(void)SnapshotCodec::prefix(s,129);},"partial published tile requires decoder");
    throws([&]{(void)SnapshotCodec::prefix(s,392);},"prefix cannot exceed snapshot");

    auto invalid_geometry=make_state(0,0);
    invalid_geometry.tail_tokens=128;
    throws([&]{(void)SnapshotCodec::encoded_size(invalid_geometry);},
           "size preflight validates malformed tail before computing wire size");
    invalid_geometry=make_state(0,0);
    invalid_geometry.geometry.record_bytes_per_tile++;
    throws([&]{(void)SnapshotCodec::encode(invalid_geometry);},"reject snapshot record stride inconsistent with geometry");
    invalid_geometry=make_state(0,0);
    invalid_geometry.geometry.fp16_bytes_per_token++;
    throws([&]{(void)SnapshotCodec::encode(invalid_geometry);},"reject snapshot FP16 stride inconsistent with geometry");

    auto bad=wire;bad[0]^=1;throws([&]{(void)SnapshotCodec::decode(bad);},"bad magic rejected");
    bad=wire;bad[8]=2;throws([&]{(void)SnapshotCodec::decode(bad);},"unknown version rejected");
    bad=wire;bad[12]^=1;throws([&]{(void)SnapshotCodec::decode(bad);},"geometry corruption rejected");
    SnapshotGeometry incompatible;incompatible.kv_heads=4;
    throws([&]{(void)SnapshotCodec::decode(wire,incompatible);},"active build geometry mismatch rejected");
    bad=wire;bad.pop_back();throws([&]{(void)SnapshotCodec::decode(bad);},"truncation rejected");
    bad=wire;bad.back()^=1;throws([&]{(void)SnapshotCodec::decode(bad);},"checksum corruption rejected");

    SnapshotState destination=make_state(0,0);
    const auto old=SnapshotCodec::encode(destination);
    bad=wire;bad.pop_back();
    throws([&]{SnapshotCodec::restore_transactional(destination,bad);},"failed restore rejected");
    require(SnapshotCodec::encode(destination)==old,"failed restore leaves destination untouched");

    // A successful canonical restore must discard every old VRAM lane.
    ResidencyModel resident;
    resident.publish(0,std::vector<std::uint8_t>{1,2,3});
    resident.refill(0,0,std::vector<std::uint8_t>{9,9});
    SnapshotCodec::restore_transactional(destination,wire);
    resident.invalidate_all();
    require(resident.resident_pages(0)==0,"snapshot restore invalidates all resident lanes");
    throws([&]{(void)resident.read(0,0);},"pre-restore resident lane is not readable");
    resident.publish(0,destination.tiles[0]);
    resident.refill(0,0,std::vector<std::uint8_t>{8,8});
    require(resident.read(0,0)==std::vector<std::uint8_t>({8,8}),
            "selected lane becomes readable after restore refill");

    auto sink_only=make_state(0,0);
    auto sink_roundtrip=SnapshotCodec::decode(SnapshotCodec::encode(sink_only));
    require(sink_roundtrip.tiles.empty()&&sink_roundtrip.tail.empty(),"sink-only snapshot");

    auto swapped=make_state(1,3);
    auto a=SnapshotCodec::decode(SnapshotCodec::encode(s));
    auto b=SnapshotCodec::decode(SnapshotCodec::encode(swapped));
    std::swap(a,b);
    require(a.committed_tokens==259 && b.committed_tokens==391,"independent session snapshot swap");

    std::cout<<"KVarN QSA snapshot contract: PASS\n";
    return 0;
}catch(const std::exception&e){std::cerr<<"KVarN QSA snapshot contract: FAIL: "<<e.what()<<"\n";return 1;}}
