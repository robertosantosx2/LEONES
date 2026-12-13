# GSQ-RCO Qwen4 MTP recovery — matched artifact and Strata conversion path (2026-12-13)

**Status:** matched MTP source identified; local extraction and runtime validation still pending.  
**Model:** Qwen4-35B-A3B GSQ-RCO IQ3_XXS.  
**Strata worktree:** `robertosantosx2/Strata`, branch `research/watch-your-norms-qwen4-q4lite-2026-12-12`.

## 1. Matched MTP source found

The authoritative source is the MTP block embedded in the exact ISTA-DASLab GSQ-RCO model shard 1:

- Hub repository: [ISTA-DASLab/Qwen4-35B-A3B-GSQ-RCO-GGUF](https://huggingface.co/ISTA-DASLab/Qwen4-35B-A3B-GSQ-RCO-GGUF)
- IQ3_XXS shard 1: `Qwen4-35B-A3B-GSQ-RCO-IQ3_XXS-00001-of-00002.gguf`
- The GGUF has 40 trunk layers plus the in-file MTP block `blk.40`; the MTP layer is not part of the GSQ-RCO tensor allocation.
- The Hub README states that the current MTP block was updated on 2026-12-07. Files downloaded before that date contain the older MTP block and can be patched in place with the published `mtp-patch/patch_mtp.py` and `mtp-patch-20261207.bin`. The patch script verifies SHA-256 before and after and produces the current Hub file's contents.

This is a matched Qwen4-35B-A3B MTP block associated with the same GSQ-RCO trunk lineage. It supersedes the earlier assessment that no matched MTP source had been identified. It is not the unrelated OMP-v3 MTP or the Inkling MTP.

## 2. Local artifact relationship

The MSI already has:
- Original shard 1: `~/qwen4-gsq/Qwen4-35B-A3B-GSQ-RCO-IQ3_XXS-00001-of-00002.gguf`
- Strata trunk-only view: `~/qwen4-gsq/Qwen4-35B-A3B-GSQ-RCO-IQ3_XXS-trunk40.gguf`

The trunk40 file was deliberately split to exclude `blk.40`. Do not try to recover MTP from the trunk40 file. Use the original shard 1 as the source, preserve it unchanged, and apply the 2026-12-07 MTP patch to a separate copy before conversion.

## 3. Converter and loader compatibility

The WYN branch already contains `terminal/tools/qwen4_mtp_rt.py`. Its GGUF input path:
- accepts either the standalone Qwen4 MTP sidecar or shard 1 containing `blk.<trunk>.*`;
- verifies `general.architecture=qwen4exp` and `nextn_predict_layers >= 1`;
- extracts the in-file MTP block and maps its `nextn.eh_proj`, `nextn.hc_head_*`, hyper-connection, QSA attention, router, shared-expert and routed-expert tensors into Strata's runtime representation;
- supports `--experts native`, preserving the source routed-expert quantized blocks where gate/up formats match;
- writes `dense.bin`, `dense.txt`, `experts.bin` and `experts.txt`.

The WYN branch's `MtpDrafter::load` consumes those runtime files and the draft vocabulary file. The repo's `terminal/data/draft_vocab.bin` must be copied into the generated runtime directory as `draft_vocab.bin`.

The converter's expected output is therefore a Strata runtime pack, not a raw GGUF passed directly to `--mtp`.

## 4. Safe MSI preparation procedure

Do not overwrite the original shard, trunk40 GGUF, existing pack, or build. Use a new isolated evidence directory, copy the original shard, patch only that copy, and convert from that patched copy:

1. Download `mtp-patch/*` from the ISTA-DASLab Hub repository.
2. Copy the original IQ3_XXS shard 1 to the isolated run directory (use a reflink if supported; otherwise allow a normal copy).
3. Run `patch_mtp.py` against the copy, not the original.
4. Run the WYN branch's `terminal/tools/qwen4_mtp_rt.py --gguf <patched-copy> --out <new-runtime-dir> --experts native`.
5. Copy `terminal/data/draft_vocab.bin` to the new runtime directory.
6. Verify the four runtime files, their sizes, the patch script's SHA-256 verification, and the GGUF metadata before attempting GPU inference.

The patched source copy is approximately the same size as the IQ3_XXS model shard; reserve roughly 16 GB of additional disk space plus the runtime pack. No model download is needed if the existing shard is valid and patchable.

## 5. Runtime validation gates

Before claiming MTP support with WYN:
- verify the generated pack's dimensions and native expert layout against Qwen4 geometry (256 experts, training K=8, Qwen4 hidden/FFN dimensions);
- start Strata with the explicit `--mtp <runtime-dir>` option; do not infer MTP activation from `--spec` alone;
- set suffix lookup drafting off (`--suffix-draft 0`) for an MTP-only test, subject to the branch CLI's help/validation;
- confirm the log reports the MTP draft layer loaded and its memory footprint;
- confirm draft proposals are actually generated and accepted during verification;
- repeat with WYN K=8 identity and WYN K=4 under otherwise identical settings, fixed prompts, and equivalent runtime conditions;
- preserve logs, exit codes, model/source hashes, generated runtime manifest and exact CLI invocation.

The MSI RTX 3050 4 GiB may not have enough free VRAM to hold the full target working set plus the MTP runtime. Do not start a GPU run until the pack size and current free VRAM are checked. If the drafter cannot fit, report a resource limitation; do not switch to a different trunk or adapter.

## 6. Evidence references

- [ISTA-DASLab GSQ-RCO model README](https://huggingface.co/ISTA-DASLab/Qwen4-35B-A3B-GSQ-RCO-GGUF/blob/main/README.md) — documents the in-file MTP block, 2026-12-07 update, and patch procedure.
- [ISTA-DASLab MTP patch directory](https://huggingface.co/ISTA-DASLab/Qwen4-35B-A3B-GSQ-RCO-GGUF/tree/main/mtp-patch) — patch binary, JSON manifest and patch script.
- [Strata Qwen4 MTP converter on WYN branch](https://github.com/robertosantosx2/Strata/blob/research/watch-your-norms-qwen4-q4lite-2026-12-12/terminal/tools/qwen4_mtp_rt.py).
- [Strata MTP loader on WYN branch](https://github.com/robertosantosx2/Strata/blob/research/watch-your-norms-qwen4-q4lite-2026-12-12/engine/src/core/mtp.cpp).

**Conclusion:** a matched MTP source exists and the WYN branch contains a converter/loader path for it. Artifact recovery is now a local preparation task; MTP inference and WYN+MTP behavior remain unvalidated until the pack is built and an explicit MTP run succeeds.
