# A30s — Mobile-Home-Servers rootless service trial

**Device:** Samsung Galaxy A30s SM-A307FN / a30seea.
**Known state:** Termux 0.118.3, OpenSSH access on TCP 8022 and Debian GNU/Linux 13.8 ARM64 via proot-distro 5.11.0 are recorded as operational in the 2026-12-18 device baseline.
**Campaign state:** userspace observed; server service acceptance not yet tested.

## Objective

Promote the existing A30s Debian PRoot setup from a working userland to a measured, reversible LAN service profile. Do not reinstall Termux/PRoot or repeat the Debian bootstrap. Do not conflate this with the separate Vulkan compute or LLM inference campaigns.

## G0 — preflight

1. Connect the phone over authorized ADB and run `scripts/mobile-home-servers/adb-readonly-audit.sh` on the MSI host.
2. Review battery health/temperature, free storage, MemAvailable and exact Android build. Stop if battery is damaged/swollen or temperature is abnormal.
3. Confirm SSH to the already configured Termux service still works. Do not publish the phone IP or ADB serial.
4. From the existing Debian PRoot session, record `uname -m`, `cat /etc/os-release`, `proot --version` (where available), `command -v python3`, `command -v sha256sum`, and free space. Remember that PRoot kernel reporting is not the physical Android kernel.
5. If Python is absent, mark the HTTP subtest unavailable; do not install packages as part of this read-only preflight.

## G1 — SSH/SFTP and integrity

Use the already configured SSH path and an operator-controlled test directory. From the MSI host, transfer a small deterministic text fixture to the phone using SFTP/SCP, calculate SHA-256 at both ends, retrieve it, and compare hashes. Keep credentials and IP addresses out of the committed evidence. Record cipher/authentication mode without recording keys.

Acceptance: key-based operator access works (if key auth is configured), upload/download both complete, hashes match, and no unrelated personal data is touched. If password SSH is the only existing setup, record that as a security gap; do not silently change sshd configuration.

## G2 — temporary HTTP service (only if Python already exists)

Inside the existing Debian PRoot shell:

    mkdir -p "$HOME/mhs-a30s-smoke"
    printf "LEONES A30s service smoke 2026-12-18\n" > "$HOME/mhs-a30s-smoke/index.html"
    sha256sum "$HOME/mhs-a30s-smoke/index.html"
    python3 -m http.server 18765 --bind 0.0.0.0 --directory "$HOME/mhs-a30s-smoke" > "$HOME/mhs-a30s-http.log" 2>&1 &
    echo $! > "$HOME/mhs-a30s-http.pid"

From a second trusted LAN host, fetch `http://PHONE_LAN_ADDRESS:18765/` and compare the payload/hash. Do not expose the port through router port-forwarding or WAN. Record the LAN firewall/network conditions. Stop the temporary service after the test with `kill "$(cat "$HOME/mhs-a30s-http.pid")"` and verify the port is no longer reachable.

If PRoot cannot bind/reach the LAN interface, record the failure; do not switch to privileged networking or root as a workaround.

## G3 — persistence and recovery

- Run the bounded ADB metrics sampler at 60-second intervals for a 30-minute smoke, then 8 hours only after the smoke is clean.
- Repeat health checks with screen on and screen off; record Doze/idle duration and any process termination.
- Test Wi-Fi reconnect and DHCP address change from the operator host; do not publish addresses.
- Stop the temporary HTTP process and measure manual recovery time.
- Perform three operator-supervised reboot cycles only after data is saved and the user is present; record whether SSH/service recovery is manual or automatic. No reboot is initiated by the audit scripts.

## G4 — evidence and promotion

Store a dated run directory with environment metadata, audit report, metrics CSV, service log, healthcheck timestamps, transfer checksums, failures and exact commands. Report `PASS`, `FAIL` or `INCONCLUSIVE` per gate. A single HTTP response is not a stable-service claim; 8-hour and 24-hour claims require their corresponding full-duration runs.

## Current known limitations

- Debian PRoot is a userland sharing the Android host kernel, not native Debian, a VM or a full container.
- Existing baseline does not establish Python availability, LAN service binding, reboot persistence, battery health, thermal endurance or 24/7 suitability.
- The separate Mali-G71 Vulkan compute smoke does not establish server or LLM acceleration suitability.
- No root, bootloader unlock, recovery, partition, kernel, ROM or firmware change is authorized or required.

## Evidence references

- [A30s Debian PRoot / LLM CPU baseline](../Mobile-LLMs-ARM/devices/SAMSUNG-A30S-DEBIAN-PROOT-LLM-BASELINE-2026-12-18.md)
- [A30s hardware and Vulkan research dossier](../Mobile-LLMs-ARM/devices/SAMSUNG-GALAXY-A30S-RESEARCH-2026-12-16.md)
- [Mobile-Home-Servers validation protocol](VALIDATION-PROTOCOL.md)
