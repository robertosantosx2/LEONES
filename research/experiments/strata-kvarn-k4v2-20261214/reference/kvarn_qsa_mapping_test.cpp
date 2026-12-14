// SPDX-License-Identifier: Apache-2.0
#include "kvarn_qsa_mapping.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
using namespace leones::kvarn::qsa;
static void require(bool v,const std::string& m){if(!v)throw std::runtime_error(m);}
int main(){
 try{
  Geometry g;
  const auto a=map_cell(0,g); require(a.sink && a.page_id==0,"cell 0 sink");
  const auto b=map_cell(127,g); require(b.sink && b.page_id==31,"cell 127 sink last page");
  const auto c=map_cell(128,g); require(!c.sink && c.tile_id==0 && c.lane_offset==0,"cell 128 first tile");
  const auto d=map_cell(131,g); require(!d.sink && d.tile_id==0 && d.lane_offset==0,"cell 131 first page lane");
  const auto e=map_cell(132,g); require(!e.sink && e.tile_id==0 && e.lane_offset==4,"cell 132 second page lane");
  const auto f=map_cell(255,g); require(!f.sink && f.tile_id==0 && f.lane_offset==124,"cell 255 last tile page");
  const auto h=map_cell(256,g); require(!h.sink && h.tile_id==1 && h.lane_offset==0,"cell 256 next tile");
  for(std::size_t page=0;page<32;++page)
    require(map_page(page,g).sink,"all first 32 pages belong to FP16 sink");
  for(std::size_t lane=0;lane<32;++lane) {
    const auto m=map_page(32+lane,g);
    require(!m.sink && m.tile_id==0 && m.lane_offset==lane*4,"all 32 pages map to tile zero");
  }
  for(std::size_t lane=0;lane<32;++lane) {
    const auto m=map_page(64+lane,g);
    require(!m.sink && m.tile_id==1 && m.lane_offset==lane*4,"all 32 pages map to tile one");
  }
  require(map_cell(133,g).lane_offset==4,"cell interior preserves page lane base");
  require(resident_fp16_page_bytes(g)==8192,"expanded FP16 resident page bytes");
  require(q4_0_page_bytes(g)==2304,"Q4_0 resident page bytes");
  require(canonical_tile_bytes_per_layer(g)==65536,"canonical tile bytes per QSA layer");
  require(canonical_bytes_per_token(g)==5120,"canonical bytes per token across 10 QSA layers");

  bool bad=false;
  auto malformed=g; malformed.record_bytes_per_head--;
  try{validate(malformed);}catch(const std::invalid_argument&){bad=true;}
  require(bad,"reject K4V2 record stride mismatch");
  bad=false;
  malformed=g; malformed.head_dim=std::numeric_limits<std::size_t>::max()-3;
  try{(void)resident_fp16_page_bytes(malformed);}catch(const std::length_error&){bad=true;}
  require(bad,"reject resident page byte overflow");
  bad=false;
  malformed=g; malformed.head_dim=260;
  malformed.record_bytes_per_head=expected_k4v2_record_bytes(malformed);
  try{(void)q4_0_page_bytes(malformed);}catch(const std::invalid_argument&){bad=true;}
  require(bad,"reject non-block-aligned Q4_0 head dimension");

  TileLifecycle life(g);
  life.append_draft(127); require(life.accept_pending()==0,"127 tokens do not publish");
  require(life.staging_tokens()==127 && life.tail_is_partial(),"127-token partial tail");
  life.append_draft(1); require(life.accept_pending()==1,"128th token publishes one tile");
  require(life.published_tiles()==1 && life.staging_tokens()==0,"tile publication boundary");
  life.append_draft(129); require(life.pending_tokens()==129,"pending draft tokens");
  life.reject_pending(); require(life.published_tiles()==1 && life.staging_tokens()==0,"rejected draft leaves committed tile state unchanged");
  life.append_draft(127); require(life.accept_pending()==0 && life.staging_tokens()==127,"partial next tile remains staged");
  life.append_draft(1); require(life.accept_pending()==1 && life.published_tiles()==2,"second tile publishes only when complete");
  std::cout<<"KVarN QSA page mapping: PASS\n"
           <<"resident_fp16_page_bytes="<<resident_fp16_page_bytes(g)<<"\n"
           <<"q4_0_page_bytes="<<q4_0_page_bytes(g)<<"\n"
           <<"canonical_bytes_per_token="<<canonical_bytes_per_token(g)<<"\n";
  return 0;
 }catch(const std::exception& e){std::cerr<<"KVarN QSA mapping: FAIL: "<<e.what()<<"\n";return 1;}
}
