// SPDX-License-Identifier: Apache-2.0
#include <cuda_runtime.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace leones::kvarn::cuda {
struct SinkhornWorkspace { float *cur,*log_col,*log_row,*best_col,*best_row,*col_std,*row_std,*best_imbalance; };
cudaError_t launch_kvarn_sinkhorn_k(const float*,float*,float*,float*,SinkhornWorkspace,unsigned,cudaStream_t);
cudaError_t launch_kvarn_sinkhorn_v(const float*,float*,float*,float*,SinkhornWorkspace,unsigned,cudaStream_t);
}
template<class T> std::vector<T> load(const std::string& p,std::size_t n) {
    std::ifstream f(p,std::ios::binary); if(!f) throw std::runtime_error("open "+p);
    std::vector<T> v(n); f.read(reinterpret_cast<char*>(v.data()),static_cast<std::streamsize>(n*sizeof(T)));
    if(!f || f.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("bad extent "+p);
    return v;
}
void ck(cudaError_t e,const char* s){if(e!=cudaSuccess)throw std::runtime_error(std::string(s)+": "+cudaGetErrorString(e));}
struct Metrics { float max_abs=0; std::size_t outside=0; };
Metrics compare(const std::vector<float>& a,const std::vector<float>& b,float tol){
    Metrics m; for(std::size_t i=0;i<a.size();++i){float d=std::fabs(a[i]-b[i]);m.max_abs=std::max(m.max_abs,d);if(d>tol)++m.outside;} return m;
}
void report(const char* label,const Metrics& m,std::size_t n){
    std::cout<<label<<" max_abs="<<m.max_abs<<" outside_tolerance="<<m.outside<<"/"<<n<<"\n";
}
void run(const std::string& dir,bool key){
    constexpr std::size_t D=256,G=128,N=D*G;
    const std::size_t rows=key?D:G, cols=key?G:D;
    const std::string p=dir+(key?"/k_":"/v_");
    auto in=load<float>(p+"input_f32.bin",N);
    auto eb=load<float>(p+"balanced_expected_f32.bin",N);
    auto ec=load<float>(p+"s_col_expected_f32.bin",cols);
    auto er=load<float>(p+"s_row_expected_f32.bin",rows);
    float *di=nullptr,*db=nullptr,*dc=nullptr,*dr=nullptr;
    float *cur=nullptr,*lc=nullptr,*lr=nullptr,*bc=nullptr,*br=nullptr,*cs=nullptr,*rs=nullptr,*imb=nullptr;
    auto alloc=[](float** q,std::size_t n,const char* s){ck(cudaMalloc(reinterpret_cast<void**>(q),n*sizeof(float)),s);};
    alloc(&di,N,"input");alloc(&db,N,"balanced");alloc(&dc,cols,"s_col");alloc(&dr,rows,"s_row");
    alloc(&cur,N,"cur");alloc(&lc,std::max(rows,cols),"log_col");alloc(&lr,std::max(rows,cols),"log_row");
    alloc(&bc,std::max(rows,cols),"best_col");alloc(&br,std::max(rows,cols),"best_row");
    alloc(&cs,std::max(rows,cols),"col_std");alloc(&rs,std::max(rows,cols),"row_std");alloc(&imb,1,"best imbalance");
    try {
        ck(cudaMemcpy(di,in.data(),N*sizeof(float),cudaMemcpyHostToDevice),"copy input");
        leones::kvarn::cuda::SinkhornWorkspace w{cur,lc,lr,bc,br,cs,rs,imb};
        ck(key?leones::kvarn::cuda::launch_kvarn_sinkhorn_k(di,db,dc,dr,w,8,nullptr):
               leones::kvarn::cuda::launch_kvarn_sinkhorn_v(di,db,dc,dr,w,8,nullptr),"launch sinkhorn");
        ck(cudaDeviceSynchronize(),"sync");
        std::vector<float> b(N),c(cols),r(rows);
        ck(cudaMemcpy(b.data(),db,N*sizeof(float),cudaMemcpyDeviceToHost),"read balanced");
        ck(cudaMemcpy(c.data(),dc,cols*sizeof(float),cudaMemcpyDeviceToHost),"read s_col");
        ck(cudaMemcpy(r.data(),dr,rows*sizeof(float),cudaMemcpyDeviceToHost),"read s_row");
        const auto mb=compare(b,eb,5.0e-4f),mc=compare(c,ec,5.0e-4f),mr=compare(r,er,5.0e-4f);
        const char* tag=key?"K":"V";
        report((std::string(tag)+" balanced").c_str(),mb,N);
        report((std::string(tag)+" s_col").c_str(),mc,cols);
        report((std::string(tag)+" s_row").c_str(),mr,rows);
        if(mb.outside||mc.outside||mr.outside) throw std::runtime_error(std::string(tag)+" Sinkhorn tolerance failure");
    } catch(...) {
        cudaFree(di);cudaFree(db);cudaFree(dc);cudaFree(dr);cudaFree(cur);cudaFree(lc);cudaFree(lr);cudaFree(bc);cudaFree(br);cudaFree(cs);cudaFree(rs);cudaFree(imb);throw;
    }
    cudaFree(di);cudaFree(db);cudaFree(dc);cudaFree(dr);cudaFree(cur);cudaFree(lc);cudaFree(lr);cudaFree(bc);cudaFree(br);cudaFree(cs);cudaFree(rs);cudaFree(imb);
}
int main(int argc,char** argv){
    try{if(argc!=2)throw std::runtime_error("usage: kvarn_cuda_sinkhorn_parity <fixture-dir>");
        run(argv[1],true);run(argv[1],false);
        std::cout<<"KVarN CUDA SINKHORN PARITY: PASS\n";return 0;
    }catch(const std::exception& e){std::cerr<<"KVarN CUDA SINKHORN PARITY: FAIL: "<<e.what()<<"\n";return 1;}
}
