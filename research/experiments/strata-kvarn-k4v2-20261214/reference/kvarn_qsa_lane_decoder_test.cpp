// SPDX-License-Identifier: Apache-2.0
#include "kvarn_qsa_lane_decoder.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace leones::kvarn;
using namespace leones::kvarn::qsa;
static void require(bool x,const char*m){if(!x)throw std::runtime_error(m);}
static void same(float a,float b,const char*m){if(std::fabs(a-b)>1e-7f)throw std::runtime_error(m);}
static EncodedTile make_tile(std::size_t head) {
    Config c;
    std::vector<float> k(c.head_dim*c.group),v(c.group*c.head_dim);
    for(std::size_t d=0;d<c.head_dim;++d)for(std::size_t t=0;t<c.group;++t){
        k[d*c.group+t]=std::sin(float((d+head*13)*7+t)*0.013f)+float(head)*0.1f;
        v[t*c.head_dim+d]=std::cos(float((t+head*11)*5+d)*0.009f)-float(head)*0.07f;
    }
    return encode_k4v2(k,v,c);
}
int main(){try{
    auto t0=make_tile(0),t1=make_tile(1);
    const auto full=decode_k4v2(t0);
    for(std::size_t page: {std::size_t(0),std::size_t(1),std::size_t(15),std::size_t(30),std::size_t(31)}){
        const auto lane=decode_selected_lane(t0,page*4,4);
        for(std::size_t tok=0;tok<4;++tok)for(std::size_t d=0;d<256;++d){
            same(lane.k[tok*256+d],full.k_rotated[d*128+page*4+tok],"K selected lane differs from full decode");
            same(lane.v[tok*256+d],full.v_rotated[(page*4+tok)*256+d],"V selected lane differs from full decode");
        }
    }
    const auto page=decode_qsa_page({t0,t1},31);
    require(page.kv_heads==2&&page.token_count==4&&page.head_dim==256,"resident page geometry");
    const auto expected0=decode_selected_lane(t0,124,4),expected1=decode_selected_lane(t1,124,4);
    for(std::size_t i=0;i<1024;++i){same(page.k[i],expected0.k[i],"head0 K ordering");same(page.v[i],expected0.v[i],"head0 V ordering");same(page.k[1024+i],expected1.k[i],"head1 K ordering");same(page.v[1024+i],expected1.v[i],"head1 V ordering");}
    auto malformed=t0;
    malformed.layout.v_packed++;
    bool threw=false;try{(void)decode_selected_lane(malformed,0,4);}catch(const std::invalid_argument&){threw=true;}require(threw,"reject forged packed offset inconsistent with geometry");
    malformed=t1;
    malformed.layout.k_s_row++;
    threw=false;try{(void)decode_qsa_page({t0,malformed},0);}catch(const std::invalid_argument&){threw=true;}require(threw,"reject malformed second-head layout");
    threw=false;try{(void)decode_selected_lane(t0,127,4);}catch(const std::out_of_range&){threw=true;}require(threw,"reject lane crossing tile end");
    threw=false;try{(void)decode_qsa_page({t0,t1},32);}catch(const std::out_of_range&){threw=true;}require(threw,"reject invalid QSA page");
    threw=false;try{(void)decode_qsa_page({t0,t1},0,0);}catch(const std::invalid_argument&){threw=true;}require(threw,"reject zero QSA page width");
    threw=false;try{(void)decode_qsa_page({t0,t1},0,129);}catch(const std::out_of_range&){threw=true;}require(threw,"reject page wider than canonical tile");
    threw=false;try{(void)decode_selected_lane(t0,0,0);}catch(const std::out_of_range&){threw=true;}require(threw,"reject empty selected lane");
    auto wrong_bits=t1; wrong_bits.config.value_bits=4;
    threw=false;try{(void)decode_qsa_page({t0,wrong_bits},0);}catch(const std::invalid_argument&){threw=true;}require(threw,"reject inconsistent KV-head bit widths");
    threw=false;try{(void)decode_qsa_page({t0,make_tile(2)},0);}catch(const std::exception&){threw=true;}require(!threw,"equal geometry accepted");
    std::cout<<"KVarN selected QSA lane decoder: PASS\n";return 0;
}catch(const std::exception&e){std::cerr<<"KVarN selected QSA lane decoder: FAIL: "<<e.what()<<"\n";return 1;}}
