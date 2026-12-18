# Mobile-Home-Servers — device candidate matrix

Status: evidence-bounded cross-project inventory, not a server compatibility certification.

The matrix reuses only device facts already recorded in LEONES. Mobile-LLMs-ARM tests do not automatically prove server behavior. Unknown values remain unknown; no root, unlock, flash or partition operation is implied.

## Candidate inventory

| Device | Confirmed identity / platform facts | Existing evidence | Server-runtime evidence | Initial disposition |
|---|---|---|---|---|
| Samsung Galaxy A30s | SM-A307FN / a30seea; Exynos 7904; ARM64; Android 11; kernel 4.4.177; 3.64 GiB RAM; Mali-G71 | Physical Vulkan compute smoke passed (256 elements, checksum 99712); Termux 0.118.3 + SSH and Debian 13.8 ARM64 PRoot observed on 2026-12-18 | No verified LAN HTTP service, SFTP checksum run, screen-off/Doze persistence, Wi-Fi recovery or endurance run | First candidate for controlled rootless service validation; not accepted |
| Samsung Galaxy S6 Edge+ | SM-G928F / zenlte; Exynos 7420; LineageOS 21 / Android 14; kernel 3.10.108; arm64-v8a; 8 CPUs online; about 3.6 GiB RAM | G0 inventory and ARM64 C++/OpenBLAS, Rust and Go smoke tests; Termux 0.118.3 + SSH observed | No verified LAN HTTP service, SFTP checksum run, screen-off/Doze persistence, Wi-Fi recovery or endurance run | Second candidate for rootless service validation; older kernel and battery condition need attention |
| Xiaomi Mi 9T Pro | raphael; M1903F11G EEA; SM8150 platform; 6 GB class profile in LEONES | Primary Mobile-LLMs-ARM reference; Linux 7.3 research is a separate kernel campaign | Termux and Termux:API were uninstalled for user 0 during the 2026-12-17 cleanup; no current rootless server runtime | Deferred; do not reinstall Termux or alter Android without explicit authorization |

## Current campaign profiles

- [A30s rootless service trial](DEVICE-TRIAL-A30S.md): reuse the existing Debian PRoot baseline; do not repeat installation.
- [S6 Edge+ rootless service trial](DEVICE-TRIAL-S6-EDGE-PLUS.md): exact SM-G928F / zenlte, direct Termux profile.
- [Read-only ADB audit and metrics tools](../../../scripts/mobile-home-servers/README.md): host-side inventory and bounded battery/thermal/memory sampling.

## Suitability dimensions

Score each exact device/OS combination independently. Do not rank devices until the same protocol and workload have been run.

1. **Identity:** model number, codename, region, SoC, RAM and storage.
2. **Software:** Android build, security patch, kernel, ABI, Termux source and package versions.
3. **Runtime:** Termux native service, PRoot distribution and required package compatibility.
4. **Persistence:** screen-off, Doze/idle, process termination, Wi-Fi reconnect and reboot.
5. **Network:** stable LAN address/discovery, throughput, latency, VPN reachability and recovery.
6. **Storage:** usable capacity, filesystem, external storage/USB behavior, sustained writes and backup/restore.
7. **Thermal and energy:** battery health, charging behavior, idle/load temperature, throttling and energy over time.
8. **Security:** supported updates, key-only SSH, service exposure and recovery path.

## Test status vocabulary

- `UNKNOWN`: no evidence.
- `SOURCE_VERIFIED`: supported by a primary source or device inventory, but not tested as a server.
- `TESTED`: exact procedure executed on the named device; retain logs.
- `MEASURED`: quantitative result with workload, duration, environment and artifacts.
- `ACCEPTED`: all project gates met for a declared service profile.
- `REJECTED`: failed a gate, with reason and conditions recorded.

## Explicit exclusions

- No bootloader unlock, root, recovery, ROM, kernel, partition or firmware modification.
- No declaration that any device is suitable for 24/7 operation based on specs, a GPU smoke test, Termux installation or third-party repository claims.
- No battery-health assumptions without direct evidence.
- No Termux reinstall on raphael unless explicitly authorized.
