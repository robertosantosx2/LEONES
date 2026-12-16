# A30s Vulkan compute microbenchmark

A separate performance experiment; it does not replace the deterministic smoke test.

## Measurement contract

- Workloads: 1K, 16K, 256K and 1M uint32 elements (4 KiB to 4 MiB).
- Each sample submits one compute dispatch, waits for its fence, and measures host-observed elapsed time with `steady_clock`.
- Reported latency includes queue submission, GPU execution, completion signaling and host wait. It is **not** a GPU-only timestamp.
- Effective throughput is calculated from 8 bytes per element (one 32-bit read + one 32-bit write) divided by the host-observed interval. It is an effective end-to-end rate, not a claim about peak DRAM bandwidth.
- The output is validated after each workload. The benchmark reports median and p95 sample latency, plus effective throughput at the median.
- The host-visible coherent buffer avoids explicit staging copies; this characterizes this specific unified-memory path.

## Run

Build artifact: `a30s-vulkan-compute-bench-arm64` from the companion GitHub Actions workflow. Push both files:

```bash
adb push a30s-vulkan-compute-bench /data/local/tmp/
adb push a30s-bench.spv /data/local/tmp/
adb shell chmod 755 /data/local/tmp/a30s-vulkan-compute-bench
adb shell /data/local/tmp/a30s-vulkan-compute-bench /data/local/tmp/a30s-bench.spv
```

The program prints one CSV row per workload. Keep the phone cool, unplugged if practical, close foreground workloads, and run at least twice. Do not compare runs with materially different thermal or power conditions.

## Interpretation and limits

This is a first dispatch/readback microbenchmark, not an LLM benchmark. It does not measure energy, temperature, sustained throttling, separate transfer bandwidth, or pure GPU execution time. It does not prove that a production Vulkan LLM backend supports the Mali-G71. The benchmark is intentionally read-only and requires no root or system changes.
