# Evidence inventory — MSI campaign 2026-12-02

Campaign directory on the MSI:
`~/.local/state/qwen3-8b-batched-prefill-10pairs-ctx2048-20261202-203650`

The files below are faithful transcriptions of the command output supplied in the project conversation:
- `results.tsv`: all 20 measured rows.
- `summary.txt`: summary values and corrected interpretation.
- `run.state.txt`: initial and terminal state records.
- `run-log-extract.txt`: visible log excerpt from rounds 4–10, not the complete log.

Original MSI inventory reported:
`binary.sha256`, `bin/asm-llm`, `chat.input`, `chat.input.sha256`, `help.txt`, `results.tsv`, `run.log`, `runner.sh`, `run.pid`, `run.state`, `SHA256SUMS`, `source/`.

**Important evidence boundary:** the complete original `run.log`, individual `chat.stdout`/`chat.stderr` files, binary, and original `SHA256SUMS` remain in the MSI campaign directory. They were not included in the terminal output supplied here, so they are not represented as uploaded copies in this repository. Do not treat this evidence folder as a byte-for-byte archive of those omitted files. The source commit and model SHA are recorded in the experiment README.

The reconstructed TSV is transcribed from the user's displayed terminal output. Checksum values for the local executable and full artifact set must be copied from the original `binary.sha256` and `SHA256SUMS` files before claiming an archived binary checksum.
