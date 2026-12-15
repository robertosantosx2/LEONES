// SPDX-License-Identifier: Apache-2.0
// End-to-end fixed-profile CUDA parity: FWHT -> Sinkhorn -> K4V2 packer.
// Inputs and expected canonical record come from the pinned upstream golden NPZ.
#include <cuda_fp16.h>
#include <cuda_runtime.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace leones::kvarn::cuda {
__global__ void fwht256_normalized_f16(const half*, half*, std::size_t);
struct SinkhornWorkspace {
    float *cur, *log_col, *log_row, *best_col, *best_row;
    float *col_std, *row_std, *best_imbalance;
};
cudaError_t launch_kvarn_sinkhorn_k(const float*,float*,float*,float*,SinkhornWorkspace,unsigned,cudaStream_t);
cudaError_t launch_kvarn_sinkhorn_v(const float*,float*,float*,float*,SinkhornWorkspace,unsigned,cudaStream_t);
struct K4V2PackLayout {
    std::size_t k_packed, k_s_col, k_zp, k_s_row;
    std::size_t v_packed, v_s_col, v_s_row, v_zp, record_bytes;
};
cudaError_t launch_pack_k4v2_tile(const float*,const float*,const float*,
    const float*,const float*,const float*,std::uint8_t*,K4V2PackLayout,cudaStream_t);
}

namespace {
constexpr std::size_t D=256, G=128, N=D*G, RECORD=32768;
__global__ void k_rotated_to_store(const half* rotated, float* store) {
    const std::size_t i=static_cast<std::size_t>(blockIdx.x)*blockDim.x+threadIdx.x;
    if(i<N) {
        const std::size_t d=i/G, t=i%G;
        store[i]=__half2float(rotated[t*D+d]);
    }
}
__global__ void v_rotated_to_store(const half* rotated, float* store) {
    const std::size_t i=static_cast<std::size_t>(blockIdx.x)*blockDim.x+threadIdx.x;
    if(i<N) store[i]=__half2float(rotated[i]);
}
template<class T> std::vector<T> load(const std::string& path,std::size_t count) {
    std::ifstream f(path,std::ios::binary);
    if(!f) throw std::runtime_error("cannot open "+path);
    std::vector<T> v(count);
    f.read(reinterpret_cast<char*>(v.data()),static_cast<std::streamsize>(count*sizeof(T)));
    if(!f || f.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("bad byte count: "+path);
    return v;
}
void ck(cudaError_t e,const char* where) {
    if(e!=cudaSuccess) throw std::runtime_error(std::string(where)+": "+cudaGetErrorString(e));
}
struct DeviceBuffers {
    std::vector<void*> ptrs;
    template<class T> T* alloc(std::size_t n,const char* label) {
        T* p=nullptr; ck(cudaMalloc(reinterpret_cast<void**>(&p),n*sizeof(T)),label);
        ptrs.push_back(p); return p;
    }
    ~DeviceBuffers(){ for(void* p:ptrs) cudaFree(p); }
};
struct WorkspaceBuffers {
    DeviceBuffers& owner;
    leones::kvarn::cuda::SinkhornWorkspace w{};
    explicit WorkspaceBuffers(DeviceBuffers& b):owner(b) {
        w.cur=owner.alloc<float>(N,"alloc Sinkhorn cur");
        w.log_col=owner.alloc<float>(D,"alloc Sinkhorn log_col");
        w.log_row=owner.alloc<float>(D,"alloc Sinkhorn log_row");
        w.best_col=owner.alloc<float>(D,"alloc Sinkhorn best_col");
        w.best_row=owner.alloc<float>(D,"alloc Sinkhorn best_row");
        w.col_std=owner.alloc<float>(D,"alloc Sinkhorn col_std");
        w.row_std=owner.alloc<float>(D,"alloc Sinkhorn row_std");
        w.best_imbalance=owner.alloc<float>(1,"alloc Sinkhorn imbalance");
    }
};
}

int main(int argc,char** argv) {
    try {
        if(argc!=2) throw std::runtime_error("usage: kvarn_cuda_e2e_parity <fixture-dir>");
        const std::string dir=argv[1];
        const auto raw_k=load<half>(dir+"/k_raw_f16.bin",N);
        const auto raw_v=load<half>(dir+"/v_raw_f16.bin",N);
        const auto expected=load<std::uint8_t>(dir+"/record_expected_u8.bin",RECORD);
        int device=0; cudaDeviceProp prop{};
        ck(cudaGetDevice(&device),"get device");
        ck(cudaGetDeviceProperties(&prop,device),"get device properties");
        std::cout<<"GPU: "<<prop.name<<" compute "<<prop.major<<"."<<prop.minor<<"\n";

        DeviceBuffers b;
        auto* dkr=b.alloc<half>(N,"alloc raw K");
        auto* dvr=b.alloc<half>(N,"alloc raw V");
        auto* dkt=b.alloc<half>(N,"alloc rotated K");
        auto* dvt=b.alloc<half>(N,"alloc rotated V");
        auto* dki=b.alloc<float>(N,"alloc K Sinkhorn input");
        auto* dvi=b.alloc<float>(N,"alloc V Sinkhorn input");
        auto* dkb=b.alloc<float>(N,"alloc K balanced");
        auto* dvb=b.alloc<float>(N,"alloc V balanced");
        auto* dksc=b.alloc<float>(G,"alloc K s_col");
        auto* dksr=b.alloc<float>(D,"alloc K s_row");
        auto* dvsc=b.alloc<float>(D,"alloc V s_col");
        auto* dvsr=b.alloc<float>(G,"alloc V s_row");
        auto* dout=b.alloc<std::uint8_t>(RECORD,"alloc packed record");
        WorkspaceBuffers wk(b),wv(b);
        ck(cudaMemcpy(dkr,raw_k.data(),N*sizeof(half),cudaMemcpyHostToDevice),"copy raw K");
        ck(cudaMemcpy(dvr,raw_v.data(),N*sizeof(half),cudaMemcpyHostToDevice),"copy raw V");

        constexpr unsigned vectors=128,width=256,threads=256;
        leones::kvarn::cuda::fwht256_normalized_f16<<<vectors,width>>>(dkr,dkt,vectors);
        ck(cudaGetLastError(),"launch K FWHT");
        leones::kvarn::cuda::fwht256_normalized_f16<<<vectors,width>>>(dvr,dvt,vectors);
        ck(cudaGetLastError(),"launch V FWHT");
        constexpr unsigned blocks=static_cast<unsigned>((N+threads-1)/threads);
        k_rotated_to_store<<<blocks,threads>>>(dkt,dki);
        ck(cudaGetLastError(),"convert/transposed K FWHT output");
        v_rotated_to_store<<<blocks,threads>>>(dvt,dvi);
        ck(cudaGetLastError(),"convert V FWHT output");

        ck(leones::kvarn::cuda::launch_kvarn_sinkhorn_k(
            dki,dkb,dksc,dksr,wk.w,8,nullptr),"launch K Sinkhorn");
        ck(leones::kvarn::cuda::launch_kvarn_sinkhorn_v(
            dvi,dvb,dvsc,dvsr,wv.w,8,nullptr),"launch V Sinkhorn");

        const leones::kvarn::cuda::K4V2PackLayout layout{
            0,16384,16896,17408,17664,25856,26368,26624,RECORD};
        ck(leones::kvarn::cuda::launch_pack_k4v2_tile(
            dkb,dksc,dksr,dvb,dvsc,dvsr,dout,layout,nullptr),"launch K4V2 packer");
        ck(cudaDeviceSynchronize(),"synchronize end-to-end CUDA pipeline");
        std::vector<std::uint8_t> actual(RECORD);
        ck(cudaMemcpy(actual.data(),dout,RECORD,cudaMemcpyDeviceToHost),"copy canonical record");
        std::size_t mismatches=0,first=RECORD;
        for(std::size_t i=0;i<RECORD;++i) if(actual[i]!=expected[i]) {
            if(first==RECORD) first=i;
            ++mismatches;
        }
        std::cout<<"K4V2 end-to-end record byte mismatches: "<<mismatches<<"/"<<RECORD;
        if(first!=RECORD) std::cout<<" first_offset="<<first
            <<" actual="<<unsigned(actual[first])<<" expected="<<unsigned(expected[first]);
        std::cout<<"\n";
        if(mismatches) throw std::runtime_error("end-to-end canonical record parity failed");
        std::cout<<"KVarN CUDA END-TO-END PARITY: PASS\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"KVarN CUDA END-TO-END PARITY: FAIL: "<<e.what()<<"\n";
        return 1;
    }
}
