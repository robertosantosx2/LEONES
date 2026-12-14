// SPDX-License-Identifier: Apache-2.0
#include "kvarn_qsa_fp16_pages.hpp"
#include <iostream>
#include <stdexcept>
using namespace leones::kvarn;
using namespace leones::kvarn::qsa;
static void req(bool x,const char*m){if(!x)throw std::runtime_error(m);}
static std::vector<std::uint8_t> make(std::size_t heads,std::size_t tokens,std::size_t D,float bias){
 std::vector<std::uint8_t>b(heads*tokens*D*2);
 for(std::size_t h=0;h<heads;++h)for(std::size_t t=0;t<tokens;++t)for(std::size_t d=0;d<D;++d){
  auto x=float_to_half(bias+float(h*100+t*10+d)*0.01f);auto i=((h*tokens+t)*D+d)*2;b[i]=std::uint8_t(x&255);b[i+1]=std::uint8_t(x>>8);
 }return b;
}
int main(){try{
 constexpr std::size_t H=2,D=8;
 auto sk=make(H,128,D,1.f),sv=make(H,128,D,-1.f);
 auto p=decode_sink_page(sk,sv,H,D,128,31);
 req(p.token_count==4&&p.kv_heads==2,"last sink page geometry");
 req(p.k[0]==half_to_float(float_to_half(1.f+1240.f*0.01f)),"sink page starts at token 124");
 auto tk=make(H,5,D,2.f),tv=make(H,5,D,-2.f);
 auto tail=decode_tail_page(tk,tv,H,D,5,1);
 req(tail.token_count==1,"partial tail page returns committed token count");
 req(tail.k.size()==H*D,"partial tail output shape");
 bool bad=false;try{(void)decode_tail_page(tk,tv,H,D,5,2);}catch(const std::out_of_range&){bad=true;}req(bad,"reject tail page beyond committed extent");
 bad=false;try{(void)decode_sink_page(sk,sv,H,D,128,32);}catch(const std::out_of_range&){bad=true;}req(bad,"reject sink page overflow");
 bad=false;try{(void)decode_tail_page(tk,tv,H,D,5,0,0);}catch(const std::invalid_argument&){bad=true;}req(bad,"reject zero page size");
 bad=false;try{(void)decode_fp16_page({}, {}, 2, D, static_cast<std::size_t>(-1), 0, 4);}catch(const std::length_error&){bad=true;}req(bad,"reject source extent multiplication overflow before byte-size use");
 bad=false;try{(void)decode_fp16_page({}, {}, H, D, 0, 0, 4);}catch(const std::invalid_argument&){bad=true;}req(bad,"reject zero committed FP16 extent");
 bad=false;try{(void)decode_fp16_page(sk, sv, H, D, 128, static_cast<std::size_t>(-1), 4);}catch(const std::out_of_range&){bad=true;}req(bad,"reject page-id multiplication overflow");
 bad=false;try{(void)decode_fp16_page(sk, {}, H, D, 128, 0, 4);}catch(const std::invalid_argument&){bad=true;}req(bad,"reject K/V source byte-extent mismatch");
 std::cout<<"KVarN FP16 sink/tail page decoder: PASS\n";return 0;
}catch(const std::exception&e){std::cerr<<"KVarN FP16 sink/tail page decoder: FAIL: "<<e.what()<<"\n";return 1;}}
