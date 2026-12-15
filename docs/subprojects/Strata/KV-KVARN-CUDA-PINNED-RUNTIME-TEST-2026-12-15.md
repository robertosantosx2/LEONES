# KVarN mapped-pinned CUDA QSA runtime test

Date: 2026-12-15

Status: executable GPU runtime test added; compile/link CI gate only until run on physical CUDA hardware.

## What it exercises

The runtime test allocates the ten-layer pinned resource plan through real CUDA callbacks:
- `cudaHostAllocMapped | cudaHostAllocPortable`;
- `cudaHostGetDevicePointer`;
- `cudaFreeHost`.

For one layer/tile, it then:
1. submits a marker kernel on an encoder stream and records encoder completion;
2. host-synchronizes encoding and atomically publishes a deterministic 64 KiB canonical record while acquiring its reader lease;
3. verifies the active lease blocks same-tile replacement;
4. queues canonical-publication visibility on a separate refill stream;
5. runs a CUDA kernel that reads the mapped device alias and copies all canonical bytes into a resident device buffer;
6. waits on a separate page-table stream, publishes the resident pointer, and records page-table visibility;
7. waits on an attention stream, computes a checksum through the published page-table pointer, and records attention completion;
8. synchronizes attention, releases the reader lease, and verifies that same-tile publication is allowed again;
9. starts a second refill and cancels after kernel submission but before recording its completion event, verifying that cancellation drains the refill stream before releasing the lease.

This tests the real host/device alias path and the event dependency chain across five nonblocking streams. It does not call Strata's production CLOCK resolver or attention implementation.

## CI

The CUDA workflow compiles and links the executable using the CUDA 12.4.1 development container. CI does not execute it because the runner is not a GPU runner. The executable returns 77 with a SKIP message if run on a system without mapped-host-memory CUDA support.

## MSI validation

The reference MSI is RTX 3050 Laptop, SM86. From the LEONES checkout, run:

```sh
bash scripts/run_kvarn_cuda_qsa_pinned_runtime.sh
```

Expected final line:

```
KVarN CUDA pinned tile runtime: PASS; bytes=65536; checksum=<deterministic value>
```

The script compiles for `sm_86` and runs the test. This is the first hardware gate for the event/lease composition. It validates mapped allocation, device alias reads, cross-stream event ordering, page-table publication ordering, attention completion, cancellation drain, and lease release; it does not validate production Strata integration, graph capture, concurrency under multiple requests, model quality, or performance.
