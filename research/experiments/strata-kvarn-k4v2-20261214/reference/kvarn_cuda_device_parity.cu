// SPDX-License-Identifier: Apache-2.0
#include <cuda_fp16.h>
#include <cuda_runtime.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace leones::kvarn::cuda {
__global__ void fwht256_normalized_f16(const half*, half*, std::size_t);
struct K4V2RecordLayout {
    std::size_t k_packed, k_s_col, k_zp, k_s_row;
    std::size_t v_packed, v_s_col, v_s_row, v_zp, record_bytes;
};
cudaError_t launch_decode_k4v2_qsa_lane(
    const std::uint8_t*, std::size_t, K4V2RecordLayout, half*, half*,
    unsigned, unsigned, unsigned, unsigned, unsigned, cudaStream_t);
}

template<class T> std::vector<T> load(const std::string& path, std::size_t count) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + path);
    std::vector<T> v(count);
    f.read(reinterpret_cast<char*>(v.data()), static_cast<std::streamsize>(count*sizeof(T)));
    if (!f || f.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("bad byte count: "+path);
    return v;
}
void save(const std::string& path,const std::vector<half>& v) {
    std::ofstream f(path,std::ios::binary);
    if(!f) throw std::runtime_error("cannot write "+path);
    f.write(reinterpret_cast<const char*>(v.data()),static_cast<std::streamsize>(v.size()*sizeof(half)));
    if(!f) throw std::runtime_error("write failed "+path);
}
void ck(cudaError_t e,const char* where){if(e!=cudaSuccess)throw std::runtime_error(std::string(where)+": "+cudaGetErrorString(e));}

struct Stats { float max_abs=0; std::size_t outside=0; };
Stats compare(const std::vector<half>& got,const std::vector<half>& expected,float atol,float rtol) {
    if(got.size()!=expected.size()) throw std::runtime_error("comparison size mismatch");
    Stats s;
    for(std::size_t i=0;i<got.size();++i){
        const float a=__half2float(got[i]), b=__half2float(expected[i]);
        const float e=std::fabs(a-b); s.max_abs=std::max(s.max_abs,e);
        if(e>atol+rtol*std::fabs(b)) ++s.outside;
    }
    return s;
}
void report(const std::string& name,const Stats& s,std::size_t n) {
    std::cout<<name<<": max_abs="<<s.max_abs<<" outside_tolerance="<<s.outside<<"/"<<n<<"\n";
    if(s.outside) throw std::runtime_error(name+" parity failed");
}
void fwht_test(const std::string& dir,const char* input_name,const char* expected_name,const char* label) {
    constexpr std::size_t vectors=128, width=256, count=vectors*width;
    auto input=load<half>(dir+"/"+input_name,count);
    auto expected=load<half>(dir+"/"+expected_name,count);
    half *di=nullptr,*doo=nullptr;
    ck(cudaMalloc(&di,count*sizeof(half)),"cudaMalloc fwht input");
    ck(cudaMalloc(&doo,count*sizeof(half)),"cudaMalloc fwht output");
    try {
        ck(cudaMemcpy(di,input.data(),count*sizeof(half),cudaMemcpyHostToDevice),"copy fwht input");
        leones::kvarn::cuda::fwht256_normalized_f16<<<vectors,width>>>(di,doo,vectors);
        ck(cudaGetLastError(),"launch fwht");
        ck(cudaDeviceSynchronize(),"sync fwht");
        std::vector<half> got(count);
        ck(cudaMemcpy(got.data(),doo,count*sizeof(half),cudaMemcpyDeviceToHost),"copy fwht output");
        save(dir+"/"+std::string(label)+"_actual_f16.bin",got);
        report(label,compare(got,expected,2.0e-3f,2.0e-3f),count);
    } catch(...) {cudaFree(di);cudaFree(doo);throw;}
    cudaFree(di);cudaFree(doo);
}
void lane_test(const std::string& dir,unsigned page) {
    constexpr unsigned D=256,G=128,H=2,T=4;
    constexpr std::size_t stride=32768, bytes=H*stride, elements=H*T*D;
    auto records=load<std::uint8_t>(dir+"/records_2heads.bin",bytes);
    auto ek=load<half>(dir+"/page_"+std::to_string(page)+"_k_expected_f16.bin",elements);
    auto ev=load<half>(dir+"/page_"+std::to_string(page)+"_v_expected_f16.bin",elements);
    std::uint8_t* dr=nullptr; half *dk=nullptr,*dv=nullptr;
    ck(cudaMalloc(&dr,bytes),"cudaMalloc records");
    ck(cudaMalloc(&dk,elements*sizeof(half)),"cudaMalloc K output");
    ck(cudaMalloc(&dv,elements*sizeof(half)),"cudaMalloc V output");
    try {
        ck(cudaMemcpy(dr,records.data(),bytes,cudaMemcpyHostToDevice),"copy records");
        const leones::kvarn::cuda::K4V2RecordLayout l{
            0,16384,16896,17408,17664,25856,26368,26624,32768};
        ck(leones::kvarn::cuda::launch_decode_k4v2_qsa_lane(
            dr,stride,l,dk,dv,D,G,H,page*T,T,nullptr),"launch lane decoder");
        ck(cudaDeviceSynchronize(),"sync lane decoder");
        std::vector<half> gk(elements),gv(elements);
        ck(cudaMemcpy(gk.data(),dk,elements*sizeof(half),cudaMemcpyDeviceToHost),"copy K output");
        ck(cudaMemcpy(gv.data(),dv,elements*sizeof(half),cudaMemcpyDeviceToHost),"copy V output");
        save(dir+"/page_"+std::to_string(page)+"_k_actual_f16.bin",gk);
        save(dir+"/page_"+std::to_string(page)+"_v_actual_f16.bin",gv);
        report("page "+std::to_string(page)+" K",compare(gk,ek,1.0e-3f,1.0e-3f),elements);
        report("page "+std::to_string(page)+" V",compare(gv,ev,1.0e-3f,1.0e-3f),elements);
    } catch(...) {cudaFree(dr);cudaFree(dk);cudaFree(dv);throw;}
    cudaFree(dr);cudaFree(dk);cudaFree(dv);
}
int main(int argc,char**argv){
 try {
    if(argc!=2) throw std::runtime_error("usage: kvarn_cuda_device_parity <fixture-dir>");
    const std::string dir=argv[1];
    int device=0; cudaDeviceProp prop{}; ck(cudaGetDevice(&device),"get device");
    ck(cudaGetDeviceProperties(&prop,device),"get device properties");
    std::cout<<"GPU: "<<prop.name<<" compute "<<prop.major<<"."<<prop.minor<<"\n";
    fwht_test(dir,"k_input_f16.bin","k_expected_f16.bin","K FWHT");
    fwht_test(dir,"v_input_f16.bin","v_expected_f16.bin","V FWHT");
    for(unsigned p: {0U,1U,15U,30U,31U}) lane_test(dir,p);
    std::cout<<"KVarN CUDA DEVICE PARITY: PASS\n";
    return 0;
 } catch(const std::exception&e){std::cerr<<"KVarN CUDA DEVICE PARITY: FAIL: "<<e.what()<<"\n";return 1;}
}
