// SPDX-License-Identifier: Apache-2.0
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
struct K4V2PackLayout {
    std::size_t k_packed, k_s_col, k_zp, k_s_row;
    std::size_t v_packed, v_s_col, v_s_row, v_zp, record_bytes;
};
cudaError_t launch_pack_k4v2_tile(
    const float*, const float*, const float*, const float*, const float*,
    const float*, std::uint8_t*, K4V2PackLayout, cudaStream_t);
}

template<class T>
std::vector<T> load(const std::string& path, std::size_t count) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + path);
    std::vector<T> values(count);
    f.read(reinterpret_cast<char*>(values.data()),
           static_cast<std::streamsize>(count * sizeof(T)));
    if (!f || f.peek() != std::char_traits<char>::eof())
        throw std::runtime_error("bad byte count: " + path);
    return values;
}
void check(cudaError_t e, const char* where) {
    if (e != cudaSuccess)
        throw std::runtime_error(std::string(where) + ": " + cudaGetErrorString(e));
}
int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::runtime_error("usage: kvarn_cuda_pack_parity <fixture-dir>");
        const std::string dir = argv[1];
        constexpr std::size_t D = 256, G = 128, bytes = 32768;
        auto kb = load<float>(dir + "/k_balanced_f32.bin", D * G);
        auto ksc = load<float>(dir + "/k_s_col_f32.bin", G);
        auto ksr = load<float>(dir + "/k_s_row_f32.bin", D);
        auto vb = load<float>(dir + "/v_balanced_f32.bin", G * D);
        auto vsc = load<float>(dir + "/v_s_col_f32.bin", D);
        auto vsr = load<float>(dir + "/v_s_row_f32.bin", G);
        auto expected = load<std::uint8_t>(dir + "/record_expected_u8.bin", bytes);

        float *dkb=nullptr,*dksc=nullptr,*dksr=nullptr,*dvb=nullptr,*dvsc=nullptr,*dvsr=nullptr;
        std::uint8_t* dout=nullptr;
        check(cudaMalloc(&dkb,kb.size()*sizeof(float)),"alloc K balanced");
        check(cudaMalloc(&dksc,ksc.size()*sizeof(float)),"alloc K s_col");
        check(cudaMalloc(&dksr,ksr.size()*sizeof(float)),"alloc K s_row");
        check(cudaMalloc(&dvb,vb.size()*sizeof(float)),"alloc V balanced");
        check(cudaMalloc(&dvsc,vsc.size()*sizeof(float)),"alloc V s_col");
        check(cudaMalloc(&dvsr,vsr.size()*sizeof(float)),"alloc V s_row");
        check(cudaMalloc(&dout,bytes),"alloc output record");
        try {
            check(cudaMemcpy(dkb,kb.data(),kb.size()*sizeof(float),cudaMemcpyHostToDevice),"copy K balanced");
            check(cudaMemcpy(dksc,ksc.data(),ksc.size()*sizeof(float),cudaMemcpyHostToDevice),"copy K s_col");
            check(cudaMemcpy(dksr,ksr.data(),ksr.size()*sizeof(float),cudaMemcpyHostToDevice),"copy K s_row");
            check(cudaMemcpy(dvb,vb.data(),vb.size()*sizeof(float),cudaMemcpyHostToDevice),"copy V balanced");
            check(cudaMemcpy(dvsc,vsc.data(),vsc.size()*sizeof(float),cudaMemcpyHostToDevice),"copy V s_col");
            check(cudaMemcpy(dvsr,vsr.data(),vsr.size()*sizeof(float),cudaMemcpyHostToDevice),"copy V s_row");
            const leones::kvarn::cuda::K4V2PackLayout layout{
                0,16384,16896,17408,17664,25856,26368,26624,32768};
            check(leones::kvarn::cuda::launch_pack_k4v2_tile(
                dkb,dksc,dksr,dvb,dvsc,dvsr,dout,layout,nullptr),"launch K4V2 packer");
            check(cudaDeviceSynchronize(),"sync K4V2 packer");
            std::vector<std::uint8_t> actual(bytes);
            check(cudaMemcpy(actual.data(),dout,bytes,cudaMemcpyDeviceToHost),"copy packed record");
            std::size_t mismatches=0, first=bytes;
            for(std::size_t i=0;i<bytes;++i) if(actual[i]!=expected[i]) {
                if(first==bytes) first=i;
                ++mismatches;
            }
            std::cout << "K4V2 packed record byte mismatches: " << mismatches
                      << "/" << bytes;
            if(first!=bytes) std::cout << " first_offset=" << first
                                      << " actual=" << unsigned(actual[first])
                                      << " expected=" << unsigned(expected[first]);
            std::cout << "\n";
            if(mismatches) throw std::runtime_error("canonical record parity failed");
            std::cout << "KVarN CUDA K4V2 PACK PARITY: PASS\n";
        } catch(...) {
            cudaFree(dkb); cudaFree(dksc); cudaFree(dksr);
            cudaFree(dvb); cudaFree(dvsc); cudaFree(dvsr); cudaFree(dout);
            throw;
        }
        cudaFree(dkb); cudaFree(dksc); cudaFree(dksr);
        cudaFree(dvb); cudaFree(dvsc); cudaFree(dvsr); cudaFree(dout);
        return 0;
    } catch(const std::exception& e) {
        std::cerr << "KVarN CUDA K4V2 PACK PARITY: FAIL: " << e.what() << "\n";
        return 1;
    }
}
