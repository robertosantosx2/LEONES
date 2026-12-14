# SGF-RS

Independent, clean-room Rust research implementation inspired by the problem statements in Semantic Gravity Fields. No external SGF implementation code is copied or vendored.

**Status:** Phase 1 scaffold and exact-source persistence baseline. Not an inference engine, not a KV replacement, and not a reproduction of the paper.

## Workspace

- `sgf-core`: domain types, provenance, fidelity labels and errors.
- `sgf-field`: bounded exact recent window.
- `sgf-store`: append-only, versioned exact-source store with checksum validation.
- `sgf-recall`: deterministic lexical baseline; not semantic retrieval.
- `sgf-bench`: payload-only accounting helpers.
- `sgf-cli`: store inspection command.

## Development

Rust toolchain is pinned in `rust-toolchain.toml`. From this directory:

```sh
cargo fmt --all -- --check
cargo clippy --workspace --all-targets -- -D warnings
cargo test --workspace --locked
cargo build --workspace --release --locked
```

The workspace intentionally starts with no third-party dependencies. `unsafe` is forbidden at workspace and crate level.

## Storage format v1

The file starts with the 8-byte magic `SGFRS001`. Each frame contains a little-endian u32 body length, a body, and a 32-bit FNV-1a checksum. The body stores record ID, half-open token range, UTF-8 session ID, fidelity tag and opaque payload. The checksum detects accidental corruption; it is **not cryptographic authentication**.

The first version is append-only. A truncated tail is reported as corruption, not silently discarded. There is no compaction, encryption, deletion, concurrent writer protocol or crash-recovery repair yet. Do not store sensitive data in this experimental format.

## Fidelity

- `ExactSource`: original source payload as persisted.
- `ExactKv`: reserved label for a future adapter that can prove exact KV identity.
- `ApproxReconstructed`: approximate reconstruction.
- `SemanticSummary`: semantic summary, not original content.

The store preserves labels; it does not validate the truth of an `ExactKv` claim. Only trusted adapter code should assign that label.

## Non-goals of this phase

No centroid aggregation, RoPE mapping, model adapter, CUDA, GPU kernels, TensorFold integration or claim of bounded total process memory. The recent-window byte metric counts payload bytes only, not allocator overhead.

## License and provenance

This is original LEONES research code, written independently. Repository-level licensing and patent/IP review remain prerequisites before external distribution or commercialization. No patent clearance is implied.
