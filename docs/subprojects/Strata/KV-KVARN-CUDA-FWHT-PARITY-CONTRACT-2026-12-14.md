# KVarN CUDA FWHT parity contract

**Status:** implementation gate; source-audit-backed, not yet CUDA-validated.

## Purpose

The CPU K4V2 golden comparator begins with already-rotated K/V tensors. It therefore does not prove that Strata's CUDA FWHT path produces the same basis, orientation, scaling, or FP16 rounding as the pinned KVarN reference. This contract isolates that missing boundary before any CUDA tile encoder is connected.

## Existing Strata transform path

The source audit at `Niko1221/Strata@68d642db54d4e41054f74ff09d9d173dbcaa446d` records this sequence:

1. K is RMSNorm-weighted and RoPE-rotated by `normalize_rotate`; V is projected separately.
2. With `st.kv_rot`, `fwht256_inplace_cuda` transforms both K and V before KV append.
3. The query is transformed in the same basis before attention.
4. Attention output is inverse-transformed after attention; the normalized Hadamard transform is self-inverse.

The KVarN store boundary must consume the post-RMSNorm/RoPE K and projected V after the same 256-point basis transform. The indexer key path is separate and must not be changed.

## Required golden stages

A CUDA parity test must compare the following against a deterministic CPU fixture generated from the normalized Sylvester matrix:

- Matrix/basis ordering and sign convention for all 256 channels.
- Transform normalization (orthonormal (1/\sqrt{256}), not an unnormalized Walsh transform).
- K and V input/output layout and stride.
- FP16 input cast and output scratch cast behavior.
- In-place versus out-of-place aliasing behavior.
- Inverse transform round-trip and query/output basis agreement.

The test must use non-symmetric, channel-distinct inputs; all-ones or impulse-only tests are insufficient to detect every permutation/sign error. Include impulses at multiple channel indices, alternating signs, and deterministic pseudo-random FP16 values.

## Acceptance criteria

1. CPU reference fixture records exact input bits, transformed output bits and expected inverse output.
2. CUDA output is compared elementwise; exact equality is required where the kernel contract is FP16-rounding-defined. Otherwise publish a justified tolerance and report max absolute/relative error.
3. The test verifies both K and V paths and at least one full inverse attention-basis round trip.
4. The test runs on a supported CUDA device in CI or on the target machine and records GPU architecture, driver, toolkit, compiler and source SHA.
5. The existing upstream K4V2 golden test remains unchanged; CUDA FWHT parity is a separate gate.

## Failure policy

Do not route KVarN append through `st.kv_rot` merely because Q4_0 uses that flag. If the CUDA transform differs in basis, orientation or rounding, add a dedicated transform adapter or reject the configuration. Never compensate by changing the KVarN quantizer or the golden fixture.

## Not established

This document does not claim that CUDA FWHT parity has passed, that the RTX 3050 SM86 supports the future KVarN kernels, or that a CUDA graph can capture tile encoding. It defines the evidence needed before runtime integration.
