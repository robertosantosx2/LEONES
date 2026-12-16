# Deterministic KV residency policy simulator

**Status:** research prototype / CPU-only reference model.  
**Related:** LEONES issue #416, CoRE/APP research archive, upstream Strata PR #9035.

## Purpose

Provide a small deterministic harness for testing policy invariants before changing Strata's live KV scheduler or allocator. It models logical KV blocks across per-instance VRAM caches and a shared host cache.

This is **not** a reproduction of CoRE or APP, does not implement Strata runtime behavior, and does not model CUDA, PCIe, SSD latency, attention kernels, or actual memory pinning.

## Policies

- \`lru\`: evict the oldest local VRAM block; spilled blocks enter the shared host cache, which also uses LRU.
- \`coordinated_app\`: prefer dropping a local duplicate when another instance still holds the same logical block; otherwise prefer stale prefix generations before ordinary LRU eviction. The shared host cache applies the same stale-first ordering.

The second policy is an explicit hypothesis inspired by the *ideas* of coordinated residency and stale-prefix invalidation. It is not claimed to match the paper's algorithm.

## Event model

- \`access(instance, block)\`: local hit, shared-host hit/promotion, or backing-store miss.
- \`rewrite_prefix(prefix, generation)\`: marks older generations of that prefix stale.
- \`access(..., cancelled=True)\`: models cancellation before admission; it must not mutate residency.

Events are applied serially. Interleaving events from multiple instances tests deterministic ordering and shared-state invariants; it is not thread-level concurrency or a race test.

## Metrics

Local/host hits, misses, VRAM/host evictions, duplicate drops, stale evictions, cancellations, and oversize rejections are counted. Capacity and logical-block size invariants are checked after every event.

## Run

\`\`\`bash
python3 -m unittest discover -s research/experiments/kv-residency-simulator-20261216 -p 'test_*.py' -v
\`\`\`

## Current test coverage

- bounded VRAM and host usage under interleaved bursts/churn;
- duplicate-first eviction when another instance retains a copy;
- stale-prefix marking and eviction preference;
- cancellation without residency side effects;
- oversize admission rejection without evicting valid residents.

## Explicitly not covered yet

- thread-level races, asynchronous DMA completion, or cancellation after I/O submission;
- starvation/fairness guarantees under sustained adversarial arrivals;
- SSD tier, actual transfer latency, bandwidth, and memory pressure from non-KV allocations;
- snapshots, restore, prefix-sharing compatibility, or KVarN compressed tile lifecycle;
- quality, throughput, TTFT, or memory-performance claims.

Those gates must be added before using this simulator to justify a runtime policy change.
