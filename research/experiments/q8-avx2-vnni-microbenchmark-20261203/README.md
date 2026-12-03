# Q8 AVX2 vs AVX-VNNI isolated microbenchmark

Date: 2026-12-03
Platform: MSI Thin 15 B12UC, Intel Core i7-12650H
Affinity: logical CPU 4 (P-core)
Governor: powersave
ISA: AVX2 and 256-bit AVX-VNNI

## Protocol

K = 256, 288, 320, 352
Formats = Q8 v1 FP32 and Q8 v2 FP16 scales
Rows = 8; warmups = 5; paired samples = 15; iterations = 2000
Paired checksum verification = PASS (120 cells)

Smoke campaign is preserved separately with its metadata and CSV.
Full raw samples and metadata are preserved under raw/q8-microbench-full.

## Paired results

Gain = (AVX2 ns/row / AVX-VNNI ns/row - 1) * 100.

| K | Format | Pairs | Median gain | P10 | P90 | VNNI wins |
|---:|---|---:|---:|---:|---:|---:|
| 256 | Q8 v1 FP32 | 15 | +12.36% | +3.56% | +16.29% | 14/15 |
| 256 | Q8 v2 FP16 | 15 | +12.81% | +8.20% | +15.90% | 14/15 |
| 288 | Q8 v1 FP32 | 15 | +1.56% | -8.09% | +14.29% | 9/15 |
| 288 | Q8 v2 FP16 | 15 | +10.22% | +0.70% | +15.26% | 13/15 |
| 320 | Q8 v1 FP32 | 15 | +8.16% | -0.47% | +13.89% | 13/15 |
| 320 | Q8 v2 FP16 | 15 | +7.82% | -2.53% | +8.80% | 12/15 |
| 352 | Q8 v1 FP32 | 15 | +6.13% | -1.37% | +12.87% | 12/15 |
| 352 | Q8 v2 FP16 | 15 | +8.79% | +3.64% | +16.79% | 15/15 |

VNNI wins in 7/8 scenarios. K=288 Q8 v1 is noisy.
Some P10 values are negative; gains are not guaranteed per execution.

## Independent median ns/row

| K | Format | AVX2 | AVX-VNNI | Gain |
|---:|---|---:|---:|---:|
| 256 | Q8 v1 FP32 | 5.80 | 5.24 | +10.68% |
| 256 | Q8 v2 FP16 | 6.06 | 5.37 | +12.81% |
| 288 | Q8 v1 FP32 | 6.44 | 6.35 | +1.48% |
| 288 | Q8 v2 FP16 | 6.90 | 6.47 | +6.68% |
| 320 | Q8 v1 FP32 | 7.17 | 6.79 | +5.64% |
| 320 | Q8 v2 FP16 | 7.68 | 7.44 | +3.24% |
| 352 | Q8 v1 FP32 | 7.91 | 7.29 | +8.43% |
| 352 | Q8 v2 FP16 | 8.62 | 7.92 | +8.82% |

## Limitations

Single MSI system and one pinned logical CPU, with powersave governor.
This isolated kernel benchmark is not a full-model inference benchmark
and does not establish universal performance gains.

Raw CSV and JSON files are authoritative. Source and available binaries
are included for reproducibility. No model weights are included.
