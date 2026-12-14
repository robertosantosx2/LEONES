// SPDX-License-Identifier: Apache-2.0
#include "kvarn_k4v2_reference.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace leones::kvarn;

template<class T>
std::vector<T> load(const std::string& dir, const std::string& name, std::size_t n) {
    std::ifstream f(dir + "/" + name + ".bin", std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + name);
    std::vector<T> v(n);
    f.read(reinterpret_cast<char*>(v.data()), static_cast<std::streamsize>(n * sizeof(T)));
    if (!f || f.peek() != std::char_traits<char>::eof())
        throw std::runtime_error("wrong byte count in " + name);
    return v;
}

float compare_float(const std::string& name, const std::vector<float>& got,
                    const std::vector<float>& ref, float atol, float rtol) {
    if (got.size() != ref.size()) throw std::runtime_error(name + ": size mismatch");
    float max_abs = 0.0f, max_rel = 0.0f;
    std::size_t bad = 0;
    for (std::size_t i=0;i<got.size();++i) {
        const float e = std::fabs(got[i]-ref[i]);
        const float r = e / std::max(std::fabs(ref[i]), 1e-12f);
        max_abs = std::max(max_abs,e); max_rel = std::max(max_rel,r);
        if (e > atol + rtol*std::fabs(ref[i])) ++bad;
    }
    std::cout << name << ": max_abs=" << max_abs << " max_rel=" << max_rel
              << " outside_tolerance=" << bad << "/" << got.size() << "\n";
    return bad == 0 ? max_abs : std::numeric_limits<float>::infinity();
}

int main(int argc, char** argv) {
 try {
    if (argc != 2) throw std::runtime_error("usage: kvarn_k4v2_golden_compare <fixture-dir>");
    const std::string dir=argv[1];
    Config cfg; cfg.head_dim=256; cfg.group=128; cfg.key_bits=4; cfg.value_bits=2; cfg.sinkhorn_iters=8;
    auto raw_k=load<float>(dir,"k_raw_f32",128*256);
    auto raw_v=load<float>(dir,"v_raw_f32",128*256);
    auto h_ref_u16=load<std::uint16_t>(dir,"hadamard_f16",256*256);
    auto kr_u16=load<std::uint16_t>(dir,"k_rot_f16",128*256);
    auto vr_u16=load<std::uint16_t>(dir,"v_rot_f16",128*256);
    auto kbal_ref=load<float>(dir,"k_bal_f32",256*128);
    auto kscol_ref=load<float>(dir,"k_sinkhorn_s_col_f32",128);
    auto ksrow_ref=load<float>(dir,"k_sinkhorn_s_row_f32",256);
    auto vbal_ref=load<float>(dir,"v_bal_f32",128*256);
    auto vscol_ref=load<float>(dir,"v_sinkhorn_s_col_f32",256);
    auto vsrow_ref=load<float>(dir,"v_sinkhorn_s_row_f32",128);
    auto kcodes_ref=load<std::uint8_t>(dir,"k_codes_u8",256*128);
    auto vcodes_ref=load<std::uint8_t>(dir,"v_codes_u8",128*256);
    auto ksc_ref_u16=load<std::uint16_t>(dir,"k_s_col_f16",256);
    auto kzp_ref_u16=load<std::uint16_t>(dir,"k_zp_f16",256);
    auto ksr_ref_u16=load<std::uint16_t>(dir,"k_s_row_f16",128);
    auto vsc_ref_u16=load<std::uint16_t>(dir,"v_s_col_f16",256);
    auto vsr_ref_u16=load<std::uint16_t>(dir,"v_s_row_f16",128);
    auto vzp_ref_u16=load<std::uint16_t>(dir,"v_zp_f16",128);
    auto record_ref=load<std::uint8_t>(dir,"record_u8",32768);

    // Upstream exposes rotated K as [G,D], while the K store/Sinkhorn
    // contract is [D,G]. Transpose explicitly; V remains [G,D].
    std::vector<float> kr(128*256), vr(128*256), h(256*256);
    for(std::size_t t=0;t<128;++t) for(std::size_t d=0;d<256;++d) {
      kr[d*128+t]=half_to_float(kr_u16[t*256+d]);
      vr[t*256+d]=half_to_float(vr_u16[t*256+d]);
    }
    for(std::size_t i=0;i<h.size();++i) h[i]=half_to_float(h_ref_u16[i]);
    const auto h_cpp=normalized_hadamard(256);
    std::vector<float> h_cpp_half(h_cpp.size());
    for(std::size_t i=0;i<h_cpp.size();++i) h_cpp_half[i]=half_to_float(float_to_half(h_cpp[i]));
    bool numeric_ok = std::isfinite(compare_float("Hadamard FP16",h_cpp_half,h,0.0f,0.0f));

    const auto rotated=rotate_kv(raw_k,raw_v,128,256);
    numeric_ok &= std::isfinite(compare_float("K rotate FP16",rotated.k_rotated,kr,5e-4f,5e-4f));
    numeric_ok &= std::isfinite(compare_float("V rotate FP16",rotated.v_rotated,vr,5e-4f,5e-4f));

    const auto bk=variance_normalize(kr,256,128,8);
    const auto bv=variance_normalize(vr,128,256,8);
    const float tol=2e-4f;
    numeric_ok &= std::isfinite(compare_float("K Sinkhorn balanced",bk.values,kbal_ref,tol,tol));
    numeric_ok &= std::isfinite(compare_float("K Sinkhorn s_col",bk.s_col,kscol_ref,tol,tol));
    numeric_ok &= std::isfinite(compare_float("K Sinkhorn s_row",bk.s_row,ksrow_ref,tol,tol));
    numeric_ok &= std::isfinite(compare_float("V Sinkhorn balanced",bv.values,vbal_ref,tol,tol));
    numeric_ok &= std::isfinite(compare_float("V Sinkhorn s_col",bv.s_col,vscol_ref,tol,tol));
    numeric_ok &= std::isfinite(compare_float("V Sinkhorn s_row",bv.s_row,vsrow_ref,tol,tol));

    const auto encoded=encode_k4v2(kr,vr,cfg);
    std::size_t code_bad=0;
    for(std::size_t d=0;d<256;++d) for(std::size_t t=0;t<128;++t)
      if(read_packed(encoded.bytes,encoded.layout.k_packed,d,t,128,4)!=kcodes_ref[d*128+t]) ++code_bad;
    for(std::size_t t=0;t<128;++t) for(std::size_t d=0;d<256;++d)
      if(read_packed(encoded.bytes,encoded.layout.v_packed,t,d,256,2)!=vcodes_ref[t*256+d]) ++code_bad;
    std::cout<<"quantized code mismatches="<<code_bad<<"\n";

    auto check_meta=[&](const char* name,std::size_t off,const std::vector<std::uint16_t>& ref){
      std::size_t bad=0;
      for(std::size_t i=0;i<ref.size();++i){
        const std::uint16_t got=static_cast<std::uint16_t>(encoded.bytes[off+2*i]) |
          static_cast<std::uint16_t>(encoded.bytes[off+2*i+1])<<8;
        if(got!=ref[i]) ++bad;
      }
      std::cout<<name<<" FP16 metadata mismatches="<<bad<<"/"<<ref.size()<<"\n";
      return bad;
    };
    std::size_t meta_bad=0;
    const auto& l=encoded.layout;
    meta_bad+=check_meta("K s_col",l.k_s_col,ksc_ref_u16);
    meta_bad+=check_meta("K zp",l.k_zp,kzp_ref_u16);
    meta_bad+=check_meta("K s_row",l.k_s_row,ksr_ref_u16);
    meta_bad+=check_meta("V s_col",l.v_s_col,vsc_ref_u16);
    meta_bad+=check_meta("V s_row",l.v_s_row,vsr_ref_u16);
    meta_bad+=check_meta("V zp",l.v_zp,vzp_ref_u16);

    std::size_t byte_bad=0, first=encoded.bytes.size();
    for(std::size_t i=0;i<encoded.bytes.size();++i) if(encoded.bytes[i]!=record_ref[i]){
      ++byte_bad;if(first==encoded.bytes.size())first=i;
    }
    std::cout<<"record byte mismatches="<<byte_bad<<"/"<<encoded.bytes.size();
    if(byte_bad) std::cout<<" first_offset="<<first<<" got="<<unsigned(encoded.bytes[first])<<" expected="<<unsigned(record_ref[first]);
    std::cout<<"\n";
    const bool pass=numeric_ok && code_bad==0 && meta_bad==0 && byte_bad==0;
    std::cout<<(pass?"UPSTREAM GOLDEN PARITY: PASS":"UPSTREAM GOLDEN PARITY: FAIL")<<"\n";
    return pass?0:2;
 } catch(const std::exception& e){std::cerr<<"golden comparator: "<<e.what()<<"\n";return 1;}
}
