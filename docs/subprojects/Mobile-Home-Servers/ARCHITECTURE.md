# Mobile-Home-Servers — reference architecture and deployment baseline

Status: proposed architecture; no handset is certified as a continuously available server by this document.

## 1. Purpose and non-goals

Repurpose supported Android phones as low-power, self-hosted household services or LAN edge nodes. Prefer reversible, rootless deployment and explicit service boundaries.

This project does not assume that a phone can replace a NAS, Raspberry Pi or x86 host. It does not assume Docker, systemd, cgroups, privileged networking, reliable background execution, USB-Ethernet support or 24/7 thermal suitability.

## 2. Deployment tiers

| Tier | Runtime | Privilege | Intended use | Acceptance boundary |
|---|---|---|---|---|
| A | Android + Termux | No root | SSH, sync, small APIs, jobs, monitoring | Android background and reboot behavior tested |
| B | Termux + PRoot-Distro | No root | Debian/Ubuntu userland and compatible services | PRoot limitations documented; no kernel/container claims |
| C | Android root + chroot | Root | Advanced services requiring filesystem control | Separate risk review, recovery plan and explicit device-owner approval |
| D | Native mobile Linux | Device-specific | Linux-native appliance | Exact variant, boot chain, drivers, suspend and recovery independently verified |

Tier A is the default starting point. Move to another tier only when a required capability cannot be met at the lower tier and the exact device supports it.

## 3. Logical service layout

- **Management plane:** SSH key authentication, restricted operator account, update/rollback procedure and local-only administration by default.
- **Service plane:** one process per service; explicit listen address/port; least-privilege storage paths.
- **Data plane:** dedicated data directory, documented backup/export, integrity checks and storage wear monitoring.
- **Network plane:** LAN first. Remote access through a maintained VPN overlay (for example WireGuard/Tailscale) rather than exposing SSH or dashboards directly to the public Internet.
- **Observability plane:** uptime, process health, free storage, memory pressure, battery/charging state where available, temperature and network reachability.

## 4. Recommended first service profile

Start with a low-risk baseline:
1. Termux and OpenSSH with public-key authentication.
2. tmux for operator sessions.
3. A static HTTP page or small Python HTTP/API service bound to the LAN interface only.
4. rsync/SFTP for a small test dataset.
5. A health endpoint and a scheduled integrity/backup check.

Only after reboot, background persistence, network recovery and sustained thermal gates pass should the node host stateful or always-on workloads such as MQTT, Syncthing, Node-RED or media indexing.

## 5. Security requirements

- No password-based SSH where key authentication is available; disable root login.
- Do not expose management interfaces to WAN. Use VPN and firewall/router controls.
- Keep Android security updates and Termux packages current; record source and version.
- Do not store long-lived cloud credentials in shell history or world-readable files.
- Separate service data from application binaries; back up configuration and data.
- Document listening sockets and installed packages.
- Avoid rooting/unlocking/flashing as a prerequisite for the initial project.
- Never operate a handset with a swollen, damaged or abnormally hot battery.

## 6. Reliability constraints specific to phones

Android may kill background processes, restrict wake locks, change network state, pause applications under Doze, or stop services after reboot. Battery charge limits and thermal behavior vary by model and vendor. PRoot emulates userland behavior; it does not provide a separate kernel or full container isolation.

Every deployment profile must therefore declare:
- Android version, build fingerprint, kernel and exact model/variant.
- Termux source/channel and package versions.
- Whether boot persistence is configured and physically verified.
- Whether the process survives screen-off, Wi-Fi changes and idle periods.
- Whether service recovery after process kill/reboot is automatic or manual.
- Data location, backup frequency and recovery test.

## 7. Integration boundaries

- **Mobile-LLMs-ARM:** shares device identity and hardware facts; inference capability is separate from server suitability.
- **NEPENTHES:** can consume the common measurement protocol for latency, throughput, power and thermal observations.
- **REDIL:** may later treat a validated handset as an edge node; discovery alone does not enroll a node.
- **Atlas:** can index source repositories, licenses and release metadata; discovery is not endorsement.

## 8. Promotion gates

A phone is only promoted from candidate to validated server after the exact device profile passes the protocol in `VALIDATION-PROTOCOL.md`. A successful SSH login or a one-off service launch is not a 24/7 reliability claim.

## 9. Decision record

- Default path: Android + Termux, rootless.
- PRoot is an optional compatibility layer, not a container or independent kernel.
- Native Linux and root/chroot remain device-specific advanced paths.
- No Docker capability is assumed.
- Public Internet exposure is out of scope for the baseline.
