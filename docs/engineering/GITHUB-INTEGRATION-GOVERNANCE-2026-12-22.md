# GitHub Integration and Release Governance

**Status:** implementation baseline / audit-backed proposal  
**Date:** 2026-12-22  
**Repository:** `robertosantosx2/LEONES`

## 1. Goals

Establish a predictable integration path with bounded CI latency, dependency-aware test selection, deterministic migration ordering, explicit flaky-test quarantine, and a protected production release path.

## 2. Branch topology

- `main`: production and GitHub Pages source. No direct feature integration.
- `develop`: integration branch; created from the current `main` head on 2026-12-22.
- `release/*`: frozen release candidates cut from a reviewed `develop` checkpoint. Only these branches may target `main`.
- `feature/*`, `fix/*`, `docs/*`, `research/*`: short-lived work branches; PR target is `develop` unless an explicitly documented release hotfix applies.

Do not enable enforcement until required check names are stable and have been observed on representative PRs. Existing open PRs targeting `main` must be inventoried and intentionally retargeted or grandfathered; do not silently invalidate them.

## 3. Merge queue and auto-merge

Target policy for `develop`:
- Enable repository auto-merge and a merge queue after required checks are validated.
- Queue batch size: 2–3 PRs.
- Maximum parallel merge-group builds: 3.
- Require the fast pre-merge suite on the merge-group commit, not only on the PR head.
- Prefer squash merges for routine changes unless history or release provenance requires merge commits.

GitHub repository settings currently report `allow_auto_merge=false`. The existing repository ruleset `leoninas` is disabled and only contains deletion/non-fast-forward restrictions. These settings are audit findings, not proof that no other branch protection exists.

## 4. Two-stage CI

### Pre-merge (target: 90–120 seconds)

Run only deterministic, low-cost checks:
- changed-file and dependency impact calculation;
- formatting, lint, static validation and documentation/link checks;
- schema and migration syntax/contract checks;
- focused tests for directly affected modules and their dependants;
- workflow/configuration validation.

Publish stable, uniquely named required checks. Avoid marking path-skipped jobs as successful required checks unless the workflow emits an explicit aggregate result.

### Post-merge (complete)

After integration into `develop`, run:
- complete unit and integration suites;
- browser and public-site checks;
- broader migration and schema validation;
- scheduled or hardware-dependent suites where appropriate.

On failure, alert with the failing commit, workflow/run URL, affected paths and rollback/revert guidance. Do not automatically revert unrelated work.

## 5. Dependency-aware test selection

Build an explicit dependency graph from production/source files to tests and fixtures. Selection must be based on changed source paths and transitive dependants, not only test filename conventions.

- A change to a leaf module runs its direct tests plus dependants.
- A change to a public contract, shared fixture, test harness, global configuration or dependency manifest expands the selection deliberately.
- Remove broad helper dependencies that cause unrelated tests to run; split shared helpers by domain where safe.
- Keep a periodic full-suite run to detect gaps in the dependency graph.
- Record why each test was selected or skipped for auditability.

## 6. Migration ordering and flaky tests

Migration order must be derived from the Git history and explicit dependency metadata, not timestamps or lexical filenames alone. Detect parallel branches that introduce conflicting migration identifiers before merge; resolve by rebasing/resequencing before integration.

Flaky tests may be quarantined only with:
- an owner, issue link, failure signature and expiry/review date;
- a separate non-blocking quarantine job;
- continued visibility in reports and trend tracking;
- no blanket suppression of the affected test suite.

A quarantine is not a permanent pass and must not hide deterministic regressions.

## 7. Production release gate

- `main` accepts PRs only from frozen `release/*` branches.
- Release candidates must originate from a recorded `develop` checkpoint.
- Require successful pre-merge and release checks, review, and a clean merge queue before promotion.
- Public pages must be compared automatically between DEV and PROD: canonical URL inventory, HTTP status, navigation/link integrity, required assets and normalized content differences.
- The production deploy workflow must run only after an approved release reaches `main`; it must not be used as a substitute for PR validation.

The current `.github/workflows/pages.yml` deploys on pushes to `main` and also on a successful `workflow_run`. The release path and DEV-vs-PROD comparison therefore need to be introduced without breaking the existing publishing behavior until the replacement is proven.

## 8. Rollout sequence

1. Stabilize branch topology and publish this policy.
2. Inventory all current workflows, check names, branch targets, path filters, runtime and recent failure rates.
3. Add the fast pre-merge aggregate check and complete post-merge workflow.
4. Add dependency-aware test selection with a scheduled full-suite safety net.
5. Add migration conflict detection and managed flaky-test quarantine.
6. Add DEV-vs-PROD public-site comparison and release-only deployment.
7. Observe check stability, then enable auto-merge, merge queue and branch enforcement.

## 9. Current audit snapshot (2026-12-22)

- Default branch: `main`; no `develop` branch existed at audit start. `develop` has now been created from `main`.
- Repository auto-merge: disabled.
- Existing ruleset `leoninas`: enforcement disabled; rules are deletion and non-fast-forward restrictions.
- Branch-protection read endpoints returned HTTP 403 to the connected GitHub integration. Protection state must be verified by an administrator-capable connection before enforcement changes.
- The repository contains numerous specialized Actions workflows, including `contract-tests.yml`, `rc3-release-gate.yml`, `rc4-release-gate.yml`, `v1-complete-gate.yml` and `pages.yml`. These currently overlap in test responsibilities and are not yet a unified two-stage CI.
- `pages.yml` deploys from `main`; DEV-vs-PROD public-site comparison is not yet part of the inspected deployment workflow.
- There are many open PRs currently targeting `main`; they require a deliberate migration plan before `main` is restricted to `release/*`.

## 10. Safety constraints

- Do not change production branch protection or deployment triggers until the required checks exist, pass, and their names are stable.
- Do not retarget or close existing PRs automatically.
- Do not label tests flaky without repeatable evidence.
- Keep hardware- or credential-dependent checks out of the 90–120 second pre-merge budget.
- Every enforcement change must be introduced by a reviewable PR and accompanied by a rollback procedure.
