# MSI validation transcript — consolidated results

Date: 2026-12-03

Build:
- make bench-q8-kernel-build: successful
- AVX2 and AVX-VNNI binaries built

Smoke:
- K=256, rows=8, warmups=2, samples=2, iterations=200
- Checksum verification PASS (4 cells)

Full:
- K=256,288,320,352
- rows=8, warmups=5, samples=15, iterations=2000
- Checksum verification PASS (120 cells)

Paired results:
| K | Format | Median | P10 | P90 | Wins |
|---:|---|---:|---:|---:|---:|
| 256 | q8_v1_fp32 | +12.36% | +3.56% | +16.29% | 14/15 |
| 256 | q8_v2_fp16 | +12.81% | +8.20% | +15.90% | 14/15 |
| 288 | q8_v1_fp32 | +1.56% | -8.09% | +14.29% | 9/15 |
| 288 | q8_v2_fp16 | +10.22% | +0.70% | +15.26% | 13/15 |
| 320 | q8_v1_fp32 | +8.16% | -0.47% | +13.89% | 13/15 |
| 320 | q8_v2_fp16 | +7.82% | -2.53% | +8.80% | 12/15 |
| 352 | q8_v1_fp32 | +6.13% | -1.37% | +12.87% | 12/15 |
| 352 | q8_v2_fp16 | +8.79% | +3.64% | +16.79% | 15/15 |

This is a consolidated transcript of results supplied in the conversation,
not a byte-for-byte capture of the original terminal stdout/stderr.
Original CSV and JSON outputs are preserved separately.
