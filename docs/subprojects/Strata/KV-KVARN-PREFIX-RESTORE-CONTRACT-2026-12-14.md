# KVarN prefix restore contract — 2026-12-14

## Purpose

Define prefix restoration independently from full snapshot restore. The critical boundary is that a KVarN record represents 128 tokens, while QSA residency pages represent four tokens. A prefix can therefore end inside a packed record even though the canonical record itself is indivisible.

## Required states

For committed extent T, sink S=128 and group G=128:

- Sink: tokens [0,S) remain FP16.
- Published records: complete groups after the sink are canonical KVarN records.
- Incomplete tail: 0..G-1 tokens after the last published record remain FP16.
- Speculative MTP/draft tokens are not part of T.

The snapshot's committed extent must equal S + published_tile_count*G + tail_tokens. A prefix target must be within [S,T]. A target below S is rejected by this initial format because the sink is a fixed FP16 retention window.

## Prefix boundary behavior

| Requested extent | Required representation |
|---|---|
| 127 | Reject: cuts the fixed sink. |
| 128 | Sink only. |
| 129 | Decode one token from the first packed tile into FP16 tail. |
| 255 | Decode 127 tokens from the first packed tile into FP16 tail. |
| 256 | Sink + one complete packed tile. |
| 257 | Sink + one complete packed tile + one decoded token from next packed tile, if that next tile exists; otherwise copy the current FP16 tail. |
| 384 | Sink + two complete packed tiles. |

A packed record must never be byte-truncated to create a token prefix. When the prefix ends inside a published tile, the exact KVarN inverse path must decode only the requested leading tokens to the same FP16 staging representation used by the append tail. The codec exposes this as an explicit decoder callback; it does not implement a competing decoder.

## Transactional rules

1. Validate source snapshot and requested extent.
2. Build the candidate prefix in temporary storage.
3. Retain complete packed records before the boundary.
4. Decode the partial packed boundary tile, if any, into exactly tail_tokens * fp16_bytes_per_token bytes.
5. If the boundary is already inside the source incomplete tail, copy only the requested leading FP16 bytes.
6. Validate the candidate committed extent and all byte lengths.
7. Publish the new state only after every prior step succeeds.

Any decode failure, wrong output length, allocation/overflow error or invalid extent leaves the source and destination unchanged.

## Residency

Prefix restore invalidates every resident QSA lane from the old canonical generation. It must not preserve a page merely because the same logical page index exists in the prefix: its contents may have changed. The runtime can refill only selected 4-token lanes from the new canonical state, and each resident descriptor must carry the new generation.

## Interaction with other storage modes

- Main-session QSA mode 1: prefix restore targets KVarN canonical host tiles and then refreshes the normal CLOCK residency map.
- MTP mode 2: separate ring restore; do not reinterpret ring pages as KVarN tiles.
- Radix paged arena: prefix mapping must preserve 64-token macro-page ownership, refcounts and CoW semantics; a 128-token tile spans two macro-pages and publication must remain atomic across both.

## Evidence boundary

This document specifies expected behavior for the LEONES host model and future runtime adapter. It does not claim that Strata's current prefix restore supports this representation. CUDA decode, runtime allocation, prefix persistence and model-level equivalence remain unvalidated.
