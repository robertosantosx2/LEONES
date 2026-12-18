# S6 Edge+ — Mobile-Home-Servers rootless service trial

**Device:** Samsung Galaxy S6 Edge+ SM-G928F / zenlte.
**Known state:** LineageOS 21 / Android 14, Termux 0.118.3 and SSH access on TCP 8022 are recorded in the existing device dossier. ARM64 C++/OpenBLAS, Rust and Go smoke tests were reproduced; no local LLM inference is established.
**Campaign state:** development userland observed; server service acceptance not yet tested.

## Objective

Validate a small rootless LAN service profile directly in Termux. This is separate from the S6 Edge+ LLM campaign and does not imply a native Linux port. The exact SM-G928F must not be conflated with the SM-G9280 community Linux port.

## G0 — preflight

1. Run the common read-only ADB audit on the MSI host and capture the exact current Android build, memory, storage, battery and thermal readings.
2. Confirm Termux and the existing SSH service are still installed/operational; do not reinstall or update packages as part of preflight.
3. Check `command -v python`, `command -v sha256sum`, `df -h "$HOME"` and available memory from Termux.
4. Review battery condition carefully. The historical dossier reports about 3.6 GiB physical RAM, approximately 866 MiB available in one sample, and a 3.10.108 kernel. These are historical observations, not current measurements.
5. Stop if the battery is swollen/damaged or thermal behavior is abnormal.

## G1 — SSH/SFTP and integrity

Use the existing Termux SSH path. Transfer a small deterministic fixture from the MSI host into a dedicated test directory with SFTP/SCP, calculate SHA-256 at both ends, retrieve it and compare. Keep IP addresses, keys and unique identifiers out of public evidence.

Acceptance: operator access and both transfer directions work, hashes match, and no personal data is touched. Record whether key-only SSH is configured; do not silently alter sshd configuration.

## G2 — temporary HTTP service

If Python is already installed in Termux, run:

    mkdir -p "$HOME/mhs-s6-smoke"
    printf "LEONES S6 Edge+ service smoke 2026-12-18\n" > "$HOME/mhs-s6-smoke/index.html"
    sha256sum "$HOME/mhs-s6-smoke/index.html"
    python -m http.server 18766 --bind 0.0.0.0 --directory "$HOME/mhs-s6-smoke" > "$HOME/mhs-s6-http.log" 2>&1 &
    echo $! > "$HOME/mhs-s6-http.pid"

Fetch `http://PHONE_LAN_ADDRESS:18766/` from a second trusted LAN host. Do not forward the port from the router or expose it to WAN. Stop the process with `kill "$(cat "$HOME/mhs-s6-http.pid")"` and verify that it is no longer reachable.

If Python is absent or Android networking prevents LAN access, record the subtest as `INCONCLUSIVE` or `FAIL`; do not root the device or modify network policy to force a pass.

## G3 — persistence and recovery

- Run a 30-minute bounded metrics sample at 60-second intervals before considering an 8-hour run.
- Observe screen-on, screen-off and idle/Doze behavior; record process termination and recovery.
- Test Wi-Fi reconnect and DHCP address change without publishing network identifiers.
- Stop the HTTP process and record manual recovery time.
- Perform three operator-supervised reboot cycles only after the user confirms that unsaved data is safe; record manual versus automatic service recovery.
- Keep the 8-hour and 24-hour endurance gates separate. No 24/7 claim follows from a successful smoke test.

## G4 — evidence and promotion

Retain environment metadata, audit report, metrics CSV, service log, healthchecks, checksums, failures and exact commands in a dated run directory. Mark every gate `PASS`, `FAIL` or `INCONCLUSIVE`. Report the exact device/OS combination; do not generalize to other S6 variants.

## Current known limitations

- The kernel 3.10.108 and limited free-memory sample make sustained operation a specific risk to measure, not a reason to assume failure.
- Battery health, current storage, Doze behavior, service persistence, network recovery and thermal endurance need fresh measurements.
- No GPU compute, LLM inference, native Debian boot or server 24/7 behavior is established by the current dossier.
- No root, bootloader, recovery, partition, kernel, ROM or firmware change is authorized or required.

## Evidence references

- [S6 Edge+ device plan](../Mobile-LLMs-ARM/devices/SAMSUNG-GALAXY-S6-EDGE-PLUS-PLAN.md)
- [S6 Edge+ hardware dossier](../../../hardware/SAMSUNG-GALAXY-S6-EDGE-PLUS.md)
- [Mobile-Home-Servers validation protocol](VALIDATION-PROTOCOL.md)
