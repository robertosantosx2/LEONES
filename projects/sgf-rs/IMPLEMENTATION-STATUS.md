# SGF-RS implementation status

**As of:** 2026-12-14  
**Branch:** `research/semantic-gravity-fields-2026-12-14`  
**Workspace:** `projects/sgf-rs/`

## Delivered in Phase 1 scaffold

- Six-crate Cargo workspace: core, field, store, recall, bench and CLI.
- Rust 1.96.1 toolchain pin; declared MSRV 1.91.
- No third-party Rust dependencies.
- `unsafe` forbidden at workspace and crate level.
- Validated session IDs and non-empty half-open token ranges.
- FIFO exact recent window bounded by record count and payload bytes.
- Append-only orbital store with versioned framing, FNV-1a accidental-corruption check, reopen validation and corruption test.
- Deterministic lexical recall baseline, explicitly not semantic recall.
- Payload-only memory accounting and a store inspection CLI.
- Architecture, algorithm roadmap, storage format and benchmark protocol docs.
- Repository-level GitHub Actions workflow for format normalization, Clippy, tests and release build.

## Not yet demonstrated

The GitHub Actions run initially exposed formatting and Clippy issues. Fixes have been committed to the research branch; the latest run must complete before calling the Rust baseline green. No MSI compile/test, hardware profiling, benchmark, inference adapter or model-quality experiment has been performed.

## Known limitations

- The CI formatting step currently runs `cargo fmt --all` in the runner; it does not yet enforce a clean formatting diff in the committed tree.
- The FNV-1a checksum is not cryptographic.
- The store has no encryption, deletion, compaction, index, crash-tail repair or concurrent-writer protocol.
- The CLI only inspects an existing store; there is no ingest interface yet.
- The lexical recall scorer is a deterministic baseline and may count substring matches; it is not semantic retrieval.
- The workspace does not implement centroid aggregation, mass correction, RoPE mapping, surprisal gates, KV capture/restoration or TensorFold integration.

## Gate to MSI

Only after GitHub CI is green and the code review is complete, run a controlled local validation:
1. `cargo fmt --all`
2. `cargo fmt --all -- --check`
3. `cargo clippy --workspace --all-targets -- -D warnings`
4. `cargo test --workspace --locked`
5. `cargo build --workspace --release --locked`

Capture Rust/Cargo versions, commit SHA, exit codes and logs. No GPU is required for this first validation; use low CPU priority and avoid model loading.
