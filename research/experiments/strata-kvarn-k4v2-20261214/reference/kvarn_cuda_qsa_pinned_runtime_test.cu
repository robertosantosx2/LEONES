// SPDX-License-Identifier: Apache-2.0
// Runtime test for mapped-pinned canonical bytes and cross-stream QSA ordering.
// This executable requires a CUDA device with mapped host memory support.
#include "kvarn_cuda_qsa_pinned_tile_read.cuh"

#include <cuda_runtime.h>

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <vector>

namespace {
constexpr std::size_t kRecordBytes = 2U * 32768U;

__global__ void encoder_marker_kernel(std::uint8_t* output, std::size_t bytes) {
    const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    if (i < bytes) output[i] = static_cast<std::uint8_t>((i * 13U + 7U) & 0xffU);
}

__global__ void refill_from_mapped_kernel(const std::uint8_t* canonical,
                                          std::uint8_t* resident,
                                          std::size_t bytes) {
    const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    if (i < bytes) resident[i] = canonical[i];
}

__global__ void publish_page_table_kernel(const std::uint8_t* resident,
                                          const std::uint8_t** page_table) {
    if (blockIdx.x == 0 && threadIdx.x == 0) *page_table = resident;
}

__global__ void attention_checksum_kernel(const std::uint8_t* const* page_table,
                                          std::size_t bytes,
                                          unsigned long long* checksum) {
    if (blockIdx.x != 0 || threadIdx.x != 0) return;
    const std::uint8_t* page = *page_table;
    unsigned long long sum = 0;
    for (std::size_t i = 0; i < bytes; ++i) sum += page[i];
    *checksum = sum;
}

struct CudaResources {
    cudaStream_t encoder = nullptr;
    cudaStream_t publication = nullptr;
    cudaStream_t refill = nullptr;
    cudaStream_t page_table = nullptr;
    cudaStream_t attention = nullptr;
    std::uint8_t* encoded = nullptr;
    std::uint8_t* resident = nullptr;
    const std::uint8_t** page_table_device = nullptr;
    unsigned long long* checksum_device = nullptr;

    ~CudaResources() {
        (void)cudaDeviceSynchronize();
        if (checksum_device) (void)cudaFree(checksum_device);
        if (page_table_device) (void)cudaFree(page_table_device);
        if (resident) (void)cudaFree(resident);
        if (encoded) (void)cudaFree(encoded);
        if (attention) (void)cudaStreamDestroy(attention);
        if (page_table) (void)cudaStreamDestroy(page_table);
        if (refill) (void)cudaStreamDestroy(refill);
        if (publication) (void)cudaStreamDestroy(publication);
        if (encoder) (void)cudaStreamDestroy(encoder);
    }
};

struct ResourceRelease {
    leones::kvarn::qsa::pinned::SessionResources* resources = nullptr;
    ~ResourceRelease() {
        if (resources) {
            (void)cudaDeviceSynchronize();
            resources->release_after_external_drain();
        }
    }
};

struct OperationDrain {
    leones::kvarn::cuda::QsaCudaTileRead* operation = nullptr;
    ~OperationDrain() {
        if (operation) (void)operation->drain_and_release();
    }
};

#define CUDA_CHECK(expr) do { \
    const cudaError_t status_ = (expr); \
    if (status_ != cudaSuccess) { \
        std::cerr << "CUDA failure at " << __FILE__ << ':' << __LINE__ \
                  << ": " << cudaGetErrorString(status_) << '\n'; \
        return 1; \
    } \
} while (false)

} // namespace

int main() {
    const cudaError_t map_flags = cudaSetDeviceFlags(cudaDeviceMapHost);
    if (map_flags != cudaSuccess && map_flags != cudaErrorSetOnActiveProcess) {
        if (map_flags == cudaErrorNoDevice) {
            std::cout << "KVarN CUDA pinned tile runtime: SKIP (no CUDA device)\\n";
            return 77;
        }
        std::cerr << "Unable to enable mapped host memory: "
                  << cudaGetErrorString(map_flags) << '\\n';
        return 1;
    }

    int device_count = 0;
    const cudaError_t count_status = cudaGetDeviceCount(&device_count);
    if (count_status != cudaSuccess || device_count == 0) {
        std::cout << "KVarN CUDA pinned tile runtime: SKIP (no CUDA device)\n";
        return 77;
    }

    cudaDeviceProp properties{};
    CUDA_CHECK(cudaGetDeviceProperties(&properties, 0));
    if (!properties.canMapHostMemory) {
        std::cout << "KVarN CUDA pinned tile runtime: SKIP (mapped host memory unavailable)\n";
        return 77;
    }
    CUDA_CHECK(cudaSetDevice(0));

    CudaResources cuda;
    CUDA_CHECK(cudaStreamCreateWithFlags(&cuda.encoder, cudaStreamNonBlocking));
    CUDA_CHECK(cudaStreamCreateWithFlags(&cuda.publication, cudaStreamNonBlocking));
    CUDA_CHECK(cudaStreamCreateWithFlags(&cuda.refill, cudaStreamNonBlocking));
    CUDA_CHECK(cudaStreamCreateWithFlags(&cuda.page_table, cudaStreamNonBlocking));
    CUDA_CHECK(cudaStreamCreateWithFlags(&cuda.attention, cudaStreamNonBlocking));
    CUDA_CHECK(cudaMalloc(reinterpret_cast<void**>(&cuda.encoded), kRecordBytes));
    CUDA_CHECK(cudaMalloc(reinterpret_cast<void**>(&cuda.resident), kRecordBytes));
    CUDA_CHECK(cudaMalloc(reinterpret_cast<void**>(&cuda.page_table_device), sizeof(std::uint8_t*)));
    CUDA_CHECK(cudaMalloc(reinterpret_cast<void**>(&cuda.checksum_device), sizeof(unsigned long long)));

    auto backend = std::make_shared<leones::kvarn::qsa::pinned::BackendOps>();
    backend->cuda_host_alloc_mapped = [](std::size_t bytes) -> void* {
        void* pointer = nullptr;
        if (cudaHostAlloc(&pointer, bytes, cudaHostAllocMapped | cudaHostAllocPortable) != cudaSuccess)
            return nullptr;
        return pointer;
    };
    backend->cuda_free_host = [](void* pointer) { (void)cudaFreeHost(pointer); };
    backend->cuda_host_get_device_pointer = [](void* pointer) -> void* {
        void* device_pointer = nullptr;
        if (cudaHostGetDevicePointer(&device_pointer, pointer, 0) != cudaSuccess)
            return nullptr;
        return device_pointer;
    };

    leones::kvarn::qsa::pinned::SessionResources resources;
    ResourceRelease resource_release{&resources};
    leones::kvarn::qsa::CanonicalGeometry geometry;
    if (!resources.create(geometry, 1, backend,
                          leones::kvarn::qsa::pinned::Preference::host_alloc_only)) {
        std::cerr << "Failed to allocate ten mapped-pinned QSA layers\n";
        return 1;
    }

    std::vector<std::uint8_t> record(kRecordBytes);
    unsigned long long expected_checksum = 0;
    for (std::size_t i = 0; i < record.size(); ++i) {
        record[i] = static_cast<std::uint8_t>((i * 29U + 11U) & 0xffU);
        expected_checksum += record[i];
    }

    {
        leones::kvarn::qsa::pinned::QuiescentCanonicalStore store(resources);
        leones::kvarn::cuda::QsaCudaTileRead operation;
        OperationDrain operation_drain{&operation};
        CUDA_CHECK(operation.initialize());

        constexpr unsigned threads = 256;
        const unsigned blocks = static_cast<unsigned>((kRecordBytes + threads - 1) / threads);
        encoder_marker_kernel<<<blocks, threads, 0, cuda.encoder>>>(cuda.encoded, kRecordBytes);
        CUDA_CHECK(cudaGetLastError());
        CUDA_CHECK(operation.record_encode_done(cuda.encoder));

        CUDA_CHECK(operation.publish_and_acquire(store, 0, 0, record, cuda.publication));
        if (!operation.lease_active() || operation.generation() != 1 ||
            operation.canonical_view() == nullptr ||
            operation.canonical_device_view() == nullptr ||
            operation.canonical_device_view()->data == nullptr ||
            operation.canonical_device_view()->bytes != kRecordBytes) {
            std::cerr << "Canonical host/device views or reader lease are invalid\n";
            return 1;
        }
        if (store.try_publish(0, 0, record)) {
            std::cerr << "Same-tile publication was not blocked by the active reader\n";
            return 1;
        }

        CUDA_CHECK(operation.wait_canonical_published(cuda.refill));
        refill_from_mapped_kernel<<<blocks, threads, 0, cuda.refill>>>(
            operation.canonical_device_view()->data, cuda.resident, kRecordBytes);
        CUDA_CHECK(cudaGetLastError());
        CUDA_CHECK(operation.record_refill_done(cuda.refill));

        CUDA_CHECK(operation.wait_refill_done(cuda.page_table));
        publish_page_table_kernel<<<1, 1, 0, cuda.page_table>>>(
            cuda.resident, cuda.page_table_device);
        CUDA_CHECK(cudaGetLastError());
        CUDA_CHECK(operation.record_page_table_visible(cuda.page_table));

        CUDA_CHECK(operation.wait_page_table_visible(cuda.attention));
        attention_checksum_kernel<<<1, 1, 0, cuda.attention>>>(
            cuda.page_table_device, kRecordBytes, cuda.checksum_device);
        CUDA_CHECK(cudaGetLastError());
        CUDA_CHECK(operation.record_attention_done(cuda.attention));
        CUDA_CHECK(operation.complete_attention());

        unsigned long long observed_checksum = 0;
        CUDA_CHECK(cudaMemcpy(&observed_checksum, cuda.checksum_device,
                              sizeof(observed_checksum), cudaMemcpyDeviceToHost));
        if (observed_checksum != expected_checksum) {
            std::cerr << "Mapped-pinned refill checksum mismatch: expected "
                      << expected_checksum << ", got " << observed_checksum << '\n';
            return 1;
        }
        if (operation.lease_active() || !store.try_publish(0, 0, record)) {
            std::cerr << "Reader lease was not released after attention completion\n";
            return 1;
        }

        // Cancellation after refill submission but before its completion event
        // is recorded must synchronize the refill stream before releasing lease.
        {
            leones::kvarn::cuda::QsaCudaTileRead cancelled;
            OperationDrain cancelled_drain{&cancelled};
            CUDA_CHECK(cancelled.initialize());
            encoder_marker_kernel<<<blocks, threads, 0, cuda.encoder>>>(cuda.encoded, kRecordBytes);
            CUDA_CHECK(cudaGetLastError());
            CUDA_CHECK(cancelled.record_encode_done(cuda.encoder));
            CUDA_CHECK(cancelled.publish_and_acquire(store, 0, 0, record, cuda.publication));
            CUDA_CHECK(cancelled.wait_canonical_published(cuda.refill));
            refill_from_mapped_kernel<<<blocks, threads, 0, cuda.refill>>>(
                cancelled.canonical_device_view()->data, cuda.resident, kRecordBytes);
            CUDA_CHECK(cudaGetLastError());
            if (!cancelled.lease_active()) {
                std::cerr << "Cancellation test lost its reader lease before drain\n";
                return 1;
            }
            CUDA_CHECK(cancelled.drain_and_release());
            if (cancelled.lease_active() || !store.try_publish(0, 0, record)) {
                std::cerr << "Cancellation drain did not release the pinned reader lease\n";
                return 1;
            }
        }
    }

    std::cout << "KVarN CUDA pinned tile runtime: PASS; bytes=" << kRecordBytes
              << "; checksum=" << expected_checksum << '\n';
    return 0;
}
