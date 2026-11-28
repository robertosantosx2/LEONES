# LookAtMyQuant — upstream research checkout

- Upstream: https://github.com/ShinMegamiBoson/lookatmyquant.git
- Default branch: `main`
- Pinned upstream HEAD inspected on 2026-11-28: `6170110d7f564f2abc825034d6dbb41894206e17`
- Upstream commit: https://github.com/ShinMegamiBoson/lookatmyquant/commit/6170110d7f564f2abc825034d6dbb41894206e17
- License: MIT
- Upstream repository size reported by GitHub: 101000 KB

## Purpose in LEONES

Keep an independent upstream checkout for research and reproducibility. Do not copy upstream source files into LEONES or modify the upstream repository. Local checkout target on the MSI:

`$HOME/LEONES/research/lookatmyquant`

## Initial clone and verification

```bash
mkdir -p "$HOME/LEONES/research"
git clone --branch main https://github.com/ShinMegamiBoson/lookatmyquant.git "$HOME/LEONES/research/lookatmyquant"
git -C "$HOME/LEONES/research/lookatmyquant" rev-parse HEAD
git -C "$HOME/LEONES/research/lookatmyquant" status --short --branch
```

For a reproducible checkout at the inspected revision:

```bash
git -C "$HOME/LEONES/research/lookatmyquant" checkout --detach 6170110d7f564f2abc825034d6dbb41894206e17
```

## Initial technical relevance

The upstream project is a quantization compiler and runtime. Its README documents published Inkling-2-Mini CUDA builds, CUDA runtime support, NVFP4 experts, DSpark speculative decoding, and Qwen3.5-4B / Qwen3.8-27B quantized artifacts. The MSI has an RTX 3050 Laptop GPU with 4 GiB VRAM, so clone and source inspection come first; model downloads, CUDA builds, and inference are separate validation steps and must not be started automatically.

## Provenance

This file records the upstream URL, inspected revision, license, and reproducible local clone path. The upstream repository remains the source of truth; update this record when deliberately pinning a different revision.
