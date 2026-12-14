// SPDX-License-Identifier: Apache-2.0
// FP16 sink and incomplete-tail page reader for the KVarN/QSA host contract.
#pragma once
#include "kvarn_k4v2_reference.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>
namespace leones::kvarn::qsa {
struct Fp16Page {
    std::size_t kv_heads=0, token_count=0, head_dim=0;
    std::vector<float> k,v; // [head][token][channel]
};
inline Fp16Page decode_fp16_page(const std::vector<std::uint8_t>& k_bytes,
                                 const std::vector<std::uint8_t>& v_bytes,
                                 std::size_t kv_heads,std::size_t head_dim,
                                 std::size_t extent_tokens,std::size_t page_id,
                                 std::size_t page_tokens=4) {
    if(!kv_heads||!head_dim||!extent_tokens||!page_tokens)
        throw std::invalid_argument("invalid FP16 page geometry");
    if(page_id>static_cast<std::size_t>(-1)/page_tokens) throw std::out_of_range("FP16 page offset overflow");
    const std::size_t offset=page_id*page_tokens;
    if(offset>=extent_tokens) throw std::out_of_range("FP16 page starts beyond committed extent");
    const std::size_t count=std::min(page_tokens,extent_tokens-offset);
    const std::size_t max=static_cast<std::size_t>(-1);
    if(kv_heads>max/extent_tokens)
        throw std::length_error("FP16 page size overflow");
    const std::size_t head_tokens=kv_heads*extent_tokens;
    if(head_tokens>max/head_dim)
        throw std::length_error("FP16 page size overflow");
    const std::size_t elems=head_tokens*head_dim;
    if(elems>max/2)
        throw std::length_error("FP16 page size overflow");
    const std::size_t expected=elems*2;
    if(k_bytes.size()!=expected||v_bytes.size()!=expected) throw std::invalid_argument("FP16 source byte extent mismatch");
    // The full source extent check above also bounds this selected-page extent.
    const std::size_t output_elems=kv_heads*count*head_dim;
    Fp16Page out{kv_heads,count,head_dim,std::vector<float>(output_elems),std::vector<float>(output_elems)};
    for(std::size_t head=0;head<kv_heads;++head) for(std::size_t t=0;t<count;++t) for(std::size_t d=0;d<head_dim;++d){
        const std::size_t src=((head*extent_tokens+offset+t)*head_dim+d)*2;
        const std::size_t dst=(head*count+t)*head_dim+d;
        const auto kh=static_cast<std::uint16_t>(k_bytes[src]|(std::uint16_t(k_bytes[src+1])<<8));
        const auto vh=static_cast<std::uint16_t>(v_bytes[src]|(std::uint16_t(v_bytes[src+1])<<8));
        out.k[dst]=half_to_float(kh); out.v[dst]=half_to_float(vh);
    }
    return out;
}
inline Fp16Page decode_sink_page(const std::vector<std::uint8_t>& k,const std::vector<std::uint8_t>& v,
                                 std::size_t heads,std::size_t D,std::size_t sink_tokens,
                                 std::size_t page_id,std::size_t page_tokens=4) {
    return decode_fp16_page(k,v,heads,D,sink_tokens,page_id,page_tokens);
}
inline Fp16Page decode_tail_page(const std::vector<std::uint8_t>& k,const std::vector<std::uint8_t>& v,
                                 std::size_t heads,std::size_t D,std::size_t committed_tail_tokens,
                                 std::size_t page_id,std::size_t page_tokens=4) {
    return decode_fp16_page(k,v,heads,D,committed_tail_tokens,page_id,page_tokens);
}
} // namespace leones::kvarn::qsa
