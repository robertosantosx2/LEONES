# Strata PR #9539 — upstream drift and CI follow-up audit

**Audit date:** 2026-12-13  
**PR:** https://github.com/Niko1221/Strata/pull/9539  
**Audited PR head:** `b3ac1eb37f697aeb4928dab2a84b634c8472b424`  
**Current upstream main at audit time:** `68d642db54d4e41054f74ff09d9d173dbcaa446d`

## Repository state

The PR remains open and unmerged. Its head is unchanged at the audited SHA above. Comparing the PR head with current upstream `main` reports:

- PR branch: 1 commit ahead.
- PR branch: 25 commits behind.
- History: diverged.
- Merge base: `7db50583baa0cb355bcb156cd51651260c771546`.

The PR should be rebased or otherwise updated against current upstream `main` before merge. This audit did not modify the PR branch or its base.

## Generated settings documentation

The PR adds `STRATA_ADAPT_FETCH_DMA` and `STRATA_ZERO_COPY_COMBINE` to both:

- `terminal/data/settings-register.json`
- `docs/SETTINGS.md`

The documentation explicitly identifies itself as generated from the settings register. Since upstream `main` has moved 25 commits beyond the PR's merge base, the safe follow-up is to rebase/update the register first and regenerate `docs/SETTINGS.md` from that updated register. Do not resolve this by blindly retaining the PR's generated snapshot.

## GitHub Actions state

The five workflow runs associated with the PR head were returned as `completed` with conclusion `action_required`:

| Workflow | Run |
|---|---:|
| Backend compile checks | 49001296332 |
| Docs | 49001296303 |
| Title area | 49001296239 |
| Checks | 49001296202 |
| Metal build | 49001296238 |

No job summaries were available through the current GitHub integration. These results must **not** be reported as CI passing or failing. Required checks should be run after the branch is updated and access/approval requirements are satisfied.

## DMA failure-path finding remains open

At the audited PR head, `Verifier::fetch_dma()` still contains an unchecked `cudaMemcpyAsync()` submission loop in the `batch_mode == 0 || has_admit` branch, followed by `raise_flag_b_ordered(want)`. The adjacent `copy_expert_blobs()` branch checks its result and aborts on failure before flag B is raised.

This is still a concrete immediate-submission-error concern. The proposed remediation remains:

1. Check every immediate `cudaMemcpyAsync()` return value.
2. Fail closed before publishing flag B after any rejected submission.
3. Add deterministic failure-injection coverage for staging-only, direct-`dst2`, and mixed batches.
4. Verify that failed/incomplete transfers cannot publish a cache slot as valid.

The finding does not claim that every asynchronous execution error necessarily follows this exact path.

## RTX 3050 validation evidence

The original validation report remains authoritative for the local hardware/build/test evidence:

https://github.com/robertosantosx2/LEONES/blob/main/experiments/strata-pr9539-zero-copy-dma-rtx3050-20261212/README.md

It records the isolated RTX 3050 Laptop `sm_86` build (993/993 targets) and selected CTest subsets across four flag configurations. It also documents that these tests do not prove execution of the new `dst2` or mapped-host zero-copy branches, end-to-end inference parity, or performance gains.

## Actions attempted from this audit

- Re-fetched PR metadata, current upstream main, changed-file list, comments, review threads, commit status and workflow runs.
- Attempted to update the existing PR comment and add a concise follow-up comment. Both writes were rejected by GitHub with HTTP 403 `Resource not accessible by integration`.
- No PR comment, branch, code, PR metadata, review state or merge state was changed by this audit.

## Recommendation

Keep both optimizations opt-in. Before merge, update the branch against current `main`, regenerate settings documentation, obtain actual required CI results, and resolve/test the DMA submission failure path. Dedicated runtime-path tests and representative end-to-end measurements are still needed.
