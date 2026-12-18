# Mobile-Home-Servers — device candidate matrix

Status: preliminary cross-project inventory, not a server compatibility certification.

The matrix deliberately reuses only device facts already recorded in LEONES. Mobile-LLMs-ARM tests do not automatically prove server behavior. Unknown values remain unknown; no root, unlock, flash or partition operation is implied.

## Candidate inventory

| Device | Confirmed identity / platform facts | Existing evidence | Server-runtime evidence | Initial disposition |
|---|---|---|---|---|
| Samsung Galaxy A30s | SM-A307FN / a30seea; Exynos 7904; ARM64; Android 11; kernel 4.4.177; 3.64 GiB RAM; Mali-G71 | Physical Vulkan compute smoke passed (256 elements, checksum 99712); C++/Vulkan artifact executed on handset | Termux/PRoot service persistence, SSH uptime, network recovery, storage and thermal endurance not established by that GPU test | Strong candidate for a controlled rootless server trial; not validated |
| Samsung Galaxy S6 Edge+ | SM-G928F / zenlte; Exynos 7420; LineageOS 21 / Android 14; kernel 3.10.108; arm64-v8a; 8 CPUs online; about 3.6 GiB RAM | G0 inventory and ARM64 C++/OpenBLAS, Rust and Go smoke tests recorded | Termux/SSH presence is recorded, but long-running service behavior, reboot persistence, thermal/energy and network reliability remain unmeasured | Candidate for rootless service trial; older kernel and battery condition need attention |
| Xiaomi Mi 9T Pro | raphael; SM8150 platform; 6 GB class profile in LEONES | Primary Mobile-LLMs-ARM reference; Linux 7.3 research is a separate kernel campaign | Current Android server runtime, Termux availability and sustained service behavior are not established in this dossier | Keep as reference candidate; do not infer server readiness from kernel CI |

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

## Next device campaign

Start with A30s and S6 Edge+ using rootless Termux only. Capture the full identity tuple before installing services. Run a low-risk SSH + static HTTP + file-transfer profile; do not enable boot scripts until manual behavior and recovery are understood. The Mi 9T Pro can join after its current Android state and no-root constraints are rechecked.

## Explicit exclusions

- No bootloader unlock, root, recovery, ROM, kernel, partition or firmware modification.
- No declaration that any device is suitable for 24/7 operation based on specs, a GPU smoke test or third-party repository claims.
- No battery-health assumptions without direct evidence.
