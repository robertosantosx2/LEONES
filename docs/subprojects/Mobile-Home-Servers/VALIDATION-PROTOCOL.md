# Mobile-Home-Servers — validation and acceptance protocol

Status: protocol specification. No physical run is claimed by this document.

## 1. Reproducibility record

Every run must identify:
- Exact model, variant/codename, SoC, RAM and storage.
- Android build/fingerprint, security patch, kernel and ABI.
- Termux source/channel, package versions, PRoot distribution/release if used.
- Service versions, configuration hash, ports/listen addresses and dataset hash.
- Network topology, Wi-Fi band/AP, signal conditions and client host.
- Ambient temperature, battery state/health where available, charging mode and screen state.
- Start/end timestamps, duration, commands, raw logs and machine-readable summary.

Do not combine results from different device variants or OS builds into one acceptance record.

## 2. Gate sequence

### G0 — Identity and safety
- [ ] Verify model/variant, OS, kernel, ABI, storage and battery condition.
- [ ] Confirm no swollen/damaged battery and no abnormal heating.
- [ ] Record recovery path and confirm the campaign is read-only or rootless.
- [ ] Record baseline idle temperature, battery state and free storage.

### G1 — Runtime installation and basic service
- [ ] Install Termux from a declared supported source.
- [ ] Install OpenSSH and one small HTTP service.
- [ ] Bind test services to LAN/local addresses only.
- [ ] Verify SSH public-key login and transfer a checksummed test file.
- [ ] Verify HTTP response and process health from a second LAN device.

### G2 — Persistence and recovery
- [ ] Observe operation with screen on and screen off.
- [ ] Observe Android idle/Doze behavior for a declared interval.
- [ ] Test Wi-Fi disconnect/reconnect and DHCP address change.
- [ ] Stop/kill the service process and document recovery behavior.
- [ ] Reboot and verify whether services return; distinguish manual restart from automatic boot.
- [ ] Repeat at least three reboot/recovery cycles before claiming repeatability.

### G3 — Network and service workload
- [ ] Measure LAN throughput and request latency using a fixed client and payload.
- [ ] Run concurrent requests and file transfers at declared concurrency.
- [ ] Check packet loss, DNS/name resolution and VPN-only remote access.
- [ ] Verify no administrative port is reachable from WAN.
- [ ] Test backup, restore and checksum integrity.

### G4 — Sustained operation and thermal behavior
- [ ] Run a representative low/medium workload for at least 8 hours, then 24 hours before any 24/7 claim.
- [ ] Sample temperature, battery state, memory, CPU load, service uptime and network reachability at fixed intervals.
- [ ] Record throttling, process kills, charging interruptions and unexpected restarts.
- [ ] Stop if temperature or battery behavior becomes abnormal; safety takes precedence over completing a run.

### G5 — Service-profile acceptance
For each proposed workload (SSH/SFTP, static web/API, MQTT, Syncthing, media server, edge inference), define its own resource envelope and acceptance criteria. Passing a small HTTP test does not qualify a media server or LLM inference service.

## 3. Required metrics

| Metric | Definition |
|---|---|
| Availability | Successful health checks / scheduled checks |
| Recovery time | Time from fault/reboot/network restoration to healthy service |
| Throughput | Useful payload bytes / elapsed time |
| Latency | p50, p95 and p99 request/transfer latency |
| Resource use | CPU, RSS, memory pressure and storage occupancy |
| Thermal | Temperature samples and evidence of throttling |
| Energy | Battery percentage change over time; external power measurement if available |
| Integrity | Checksums before/after transfer, backup and restore |
| Security | Open ports, authentication mode, WAN reachability and update state |

Battery percentage is only a coarse proxy for energy. Do not report watts or watt-hours without an external calibrated measurement or a trustworthy device power interface and stated method.

## 4. Comparison baseline

Compare phone vs Raspberry Pi/x86 only with:
- The same service version, dataset, client, network path and request mix.
- Equivalent storage media where possible.
- Separate idle and loaded measurements.
- Explicit power measurement method.
- Repeated runs and variability (median and spread).
- Clear disclosure of differences that cannot be controlled.

A single run or vendor specification is not a comparative benchmark.

## 5. Evidence artifacts

Store per-run artifacts under a dated directory:
- `README.md` — device, purpose, exact procedure and result.
- `environment.json` — identity and environment.
- `metrics.csv` or `metrics.json` — timestamped samples.
- `service.log`, `healthchecks.csv`, `network.log`.
- `checksums.txt` and backup/restore result.
- Optional plots derived from retained raw data.

Include a result summary with `PASS`, `FAIL` or `INCONCLUSIVE` for every gate. Never omit failed runs.

## 6. Acceptance language

- **Rootless service demonstrated:** G0-G1 pass.
- **Recoverable service:** G0-G2 pass.
- **Stable workload profile:** G0-G4 pass for the named workload and duration.
- **24/7 candidate:** at least 24-hour sustained run plus repeated recovery cycles; not a guarantee of long-term reliability.
- **Accepted profile:** all declared service-specific gates pass and evidence is reviewed.

Do not describe a handset as a production-ready server without a declared service profile, duration, limitations and recovery procedure.
