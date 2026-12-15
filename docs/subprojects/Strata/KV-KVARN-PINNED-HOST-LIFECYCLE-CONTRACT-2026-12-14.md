# KVarN pinned-host canonical-store lifecycle contract

**Status:** allocator design and audit checklist; no pinned allocation or Strata runtime implementation is claimed.

## Why a separate allocator is required

The existing ordinary QSA streaming allocator treats page-oriented host storage as authoritative and refills whole page-sized byte runs into VRAM. Its `runs_of()` path assumes host and device residency share page granularity and byte layout.

KVarN's canonical host unit is instead one 128-token tile per KV head (32,768 bytes/head for D=256/G=128), while QSA residency remains four tokens/page. The initial proposed resident representation is expanded FP16, not the packed canonical bytes. Consequently the existing generic host pool and byte-run refill cannot be reused unchanged.

## Ownership domains

The allocator must represent separate allocations and lifetimes for:

| Domain | Ownership / extent |
|---|---|
| FP16 sink | First 128 tokens, immutable after initialization except explicit restore |
| FP16 tail staging | Accepted tokens after the last complete tile, 0..127 |
| Canonical records | Complete packed K4V2 records, indexed by layer/tile/head |
| Encode scratch | Temporary FP16/quantization workspace; never reader-visible |
| Resident pages | Four-token expanded FP16 pages in the QSA VRAM arena |
| Descriptors/control | Geometry, offsets, generations, validity and completion metadata |

For the q4_lite target (10 QSA layers, two KV heads, D=256), canonical storage is 5,120 bytes/token across all QSA layers. The first 128-token FP16 sink is 2.5 MiB. A maximum 127-token FP16 tail capacity is approximately 2.48 MiB across all layers. One complete 128-token model tile is 640 KiB compressed across all layers. These figures exclude allocator metadata and transient scratch.

## Allocation and lifetime rules

- Derive every byte count from validated geometry using checked 64-bit arithmetic.
- Allocate canonical host records and FP16 staging separately from QSA resident VRAM slots.
- If host memory must be device-mapped, choose one supported allocation/registration strategy per platform and record its ownership semantics. Never register the same range twice.
- Pair every successful host registration/allocation with exactly one matching unregister/free operation.
- Keep the canonical host copy authoritative across QSA CLOCK eviction and resident reset.
- Snapshot restore must validate the complete envelope before mutating live storage; successful restore invalidates all resident generations.
- Conversation swap and destruction must quiesce in-flight DMA before releasing mapped host memory.
- A failed allocation or registration must unwind already-created resources in reverse order without publishing a partially initialized store.

## Required allocator tests

1. Geometry and overflow: zero dimensions, huge dimensions, mismatched record stride, alignment overflow.
2. Partial construction failure at each allocation/registration stage with leak-free rollback.
3. Repeated create/destroy and reset cycles.
4. Eviction and refill preserving canonical bytes.
5. Snapshot restore and conversation swap with in-flight work drained.
6. Multi-layer independence and exact accounting of capacity versus committed payload.
7. Host-memory registration limits and failure behavior on the target platform.

## Platform boundary

The design must not assume that `cudaHostAllocMapped`, `cudaHostRegister`, or device-mapped host access has identical semantics on every platform. The implementation must follow Strata's existing allocator conventions and prove the selected path with the supported CUDA toolkit/driver combination.

## Not established

No pinned-host allocation, CUDA DMA, GPU page refill, allocator teardown, hardware compatibility or performance result is claimed by this document. The first implementation milestone remains mode-1 main-session QSA only; MTP mode 2 and Radix remain separate.

## Pinned-host allocator behavior in the audited Strata source

Pinned to `Niko1221/Strata@68d642db54d4e41054f74ff09d9d173dbcaa446d`:

- `QsaState` records one layer's host CPU base, device alias and allocation byte count.
- `qsa_state_init()` obtains one host KV allocation per streamed QSA layer, then derives the format-specific pool pointers from the mapped device alias.
- `kv_host_alloc()` prefers `cudaHostAllocMapped | cudaHostAllocPortable` on ordinary platforms and falls back to anonymous `mmap` + `cudaHostRegisterPortable | cudaHostRegisterMapped`. On WSL it normally tries registration first; `STRATA_KV_HOST_REGISTER` can force the order. The Windows branch uses the `cudaHostAlloc` path.
- `cudaHostGetDevicePointer()` supplies the device alias after backing allocation/registration.
- The source comment explicitly describes this KV copy as process-lifetime. `session_release()` releases owned RoPE tables but does not free/unregister the QSA host KV allocation; no matching KV-host unregistration/free path appears in the audited `layer.cpp` / `session.cpp` path.

This matters for KVarN ownership. A runtime port must make an explicit choice: preserve process-lifetime pool ownership, or introduce a new owner whose teardown is called only after request submission stops and every DMA/reader is drained. It must not attach an ordinary destructor to a buffer that CUDA may still read. The current Strata behavior is not evidence that a KVarN allocation can be freed at session release.

## Host-only resource owner model

`kvarn_qsa_pinned_resources.hpp` models the fallback policy through injected operations (no CUDA calls). It uses **one mapped-pinned allocation per QSA layer**, matching the upstream `QsaState` allocation granularity, with stable offsets for:

1. FP16 sink;
2. reserved FP16 tail;
3. fixed-capacity canonical K4V2 records.

The owner records the CPU pointer, device alias, backing strategy and byte extent. It handles both allocation orders, falls back between `cudaHostAlloc` and `mmap + cudaHostRegister`, and unwinds a backing allocation if registration or device-alias acquisition fails. Building all layer allocations is transactional: a failure in a later layer releases every earlier candidate allocation and leaves the existing owner untouched. Reinitialization is refused until the caller explicitly drains and releases the current owner.

The model's `release_after_external_drain()` is deliberately a caller contract, not a GPU synchronization primitive. The fake-backend tests exercise fallback ordering, alias failure, partial ten-layer construction, checked capacity and exactly-once release. They do not prove CUDA driver behavior, actual pinned-memory limits, mapped visibility or stream quiescence.
