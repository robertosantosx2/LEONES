# Mobile-Home-Servers — source review (2026-12-18)

Status: preliminary source review. This is repository-level documentary inspection, not a deployment or security audit.

## Review criteria

A candidate is not promoted because it has stars or a persuasive README. Review the exact repository for:
- License file and scope; do not assume dependencies share the same license.
- Recent activity, releases, issue/PR health and maintainer responsiveness.
- Exact deployment tier (Termux, PRoot, root/chroot or native Linux).
- Device/OS evidence and whether it is a reproducible test or author-reported demonstration.
- Security posture of install scripts, remote access, credentials, update and recovery.
- Android-specific limitations: background execution, Doze, mDNS, USB, Bluetooth, thermal behavior and battery.

## Candidate findings

### `mayukh4/linux-android`

- Repository: https://github.com/mayukh4/linux-android
- License displayed by GitHub: MIT.
- Repository page showed 31 commits and recent activity in December 2026 at review time.
- Includes a rootless Termux desktop setup and a separate Home Assistant Core setup using Ubuntu via PRoot-Distro.
- README lists author-reported device examples: OnePlus 5T, OnePlus 7 Pro, Galaxy S25 and Galaxy Tab A8. These are upstream claims, not LEONES reproductions.
- README explains that Home Assistant Core in this setup is not Home Assistant OS; it also documents limitations around Bluetooth, USB dongles, mDNS/zeroconf and add-ons.
- Security review needed before reuse: installation examples pipe a remote script into Bash; inspect and pin script revisions before any execution. The README's suggestion to use wake locks and disable battery optimization is not proof of long-term reliability.

Disposition: **priority source for a rootless Home Assistant prototype**, subject to static script review and a controlled device test. Do not copy its 24/7 wording into LEONES evidence.

### `Egebrktn/android-home-server`

- Repository: https://github.com/Egebrktn/android-home-server
- README describes Debian through a real chroot, Navidrome, Nginx and Tailscale.
- README explicitly requires a rooted device and working `su`; its start procedure mounts host filesystems into the chroot.
- README displays an MIT license.

Disposition: **reference only for the privileged chroot tier**. Not a candidate for the rootless-first baseline. Any evaluation requires separate approval, device-specific recovery and a security review.

### `fbratten/android-termux-home-server`

- Repository: https://github.com/fbratten/android-termux-home-server
- README labels the project an experimental MVP and says it is not fully tested on real Android hardware.
- The documented design is rootless Termux, FastAPI, SSH, scheduled status collection, watchdog and token-protected actions.

Disposition: useful **architecture/test-harness reference**, not evidence of stable deployment. Keep its explicit experimental status.

### `sudiptacmd/homedroid`

- Repository: https://github.com/sudiptacmd/homedroid
- Public repository describes a no-root Android home-server application spanning SSH, web hosting, media, photo backup, downloads, Home Assistant and a dashboard.
- The repository page surfaced substantial community activity, including open issues and pull requests, but that is not a quality or security verdict.

Disposition: **high-priority candidate for deeper code, license, release and threat-model audit**. Do not integrate or recommend before that audit.

### `Ziarmex/phone-server`

- Repository: https://github.com/Ziarmex/phone-server
- README describes a Droidian-based headless server with Wi-Fi and USB RNDIS management, Caddy, Cloudflare Tunnel and systemd services.
- The README also lists residual hardware/network issues and includes destructive fastboot flash/recovery commands.

Disposition: **native-Linux case study only**. Device-specific porting and flashing make it unsuitable as a generic Android recipe. Review the exact device, license and recovery path before any further use.

## Source hygiene decisions

- Keep `discovered`, `source_verified`, `tested` and `measured` as separate states.
- Do not treat author-reported devices, star counts or README claims as LEONES hardware validation.
- Do not execute third-party install scripts directly from a mutable branch.
- Record a commit SHA, release/tag and license before pinning any external implementation.
- Revisit this review when candidate repositories change materially.

## Sources

- https://github.com/mayukh4/linux-android
- https://github.com/Egebrktn/android-home-server
- https://github.com/fbratten/android-termux-home-server
- https://github.com/sudiptacmd/homedroid
- https://github.com/Ziarmex/phone-server
