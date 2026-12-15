# Raphael Linux — manifiesto de artefactos para validación offline

**Fecha de captura:** 2026-12-15  
**Dispositivo:** Xiaomi Mi 9T Pro / `raphael` / SM8150  
**Campaña:** LEONES Mobile-LLMs-ARM / LNX-R1  
**Estado:** `DISCOVERED`; ningún archivo se ha descargado ni verificado localmente.

## Objetivo de primera validación

Usar **Debian Server 7.2 Trixie** como rootfs inicial por su menor tamaño y ausencia de entorno gráfico. No preparar todavía Phosh/GNOME ni una instalación en el teléfono.

## A. Conjunto coherente Debian 7.2

| Artefacto | Tamaño | SHA-256 publicado por GitHub |
|---|---:|---|
| rootfs Debian Server 7.2 | 458,670,091 B | `5ef250ada76f7c133370bf2d3c180e5e1cac40d48e67c3b1c7f35ae80489f1c5` |
| linux-image 7.2 | 24,691,314 B | `e864b459f5cedc23e754b53cbd815243e8fbcf987751995bdbb3e14d520e6de6` |
| linux-headers 7.2 | 9,503,818 B | `89f8562f637e95b557cf822ccca2f7d16f75884c1d30e2c2cbb1343e59f0ddd2` |
| firmware 7.2 | 58,677,230 B | `54e4886099c5d0a2b3fe8e93808817f6c2c9a4436ba7ebc324cc8502f1fa5b4f` |
| ALSA 7.2 | 1,804 B | `f3d4ca05d01a7358f29b6c496d1520e647470ca8772588bcfabaf073ac3093da` |

URLs:

- Rootfs: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/download/latest/rootfs-debian-server-7.2-trixie.7z
- Kernel: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/download/kernel-v7.2/linux-image-xiaomi-raphael.deb
- Headers: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/download/kernel-v7.2/linux-headers-xiaomi-raphael.deb
- Firmware: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/download/kernel-v7.2/firmware-xiaomi-raphael.deb
- ALSA: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/download/kernel-v7.2/alsa-xiaomi-raphael.deb

**Caveat:** the SHA-256 values above are GitHub release API `digest` metadata. They are expected values for a future local comparison, not evidence that the files have already been downloaded or checked.

## B. Kernel 7.3 alternative — do not mix yet

Separate repository: https://github.com/GengWei1997/kernel-deb  
Release: https://github.com/GengWei1997/kernel-deb/releases/tag/kernel-v7.3  
Published: 2026-10-09.

| Artefact | Tamaño | SHA-256 publicado por GitHub |
|---|---:|---|
| linux-image 7.3 | 20,344,670 B | `81219dccedfdc346911aeaae2e9b60e8fd9b8c13368910df316bcbd582f90787` |
| linux-headers 7.3 | 9,587,082 B | `8aa4a03b256204efec24a053664bcd92d5f3404df18e99fa7922a33e747efc3c` |
| firmware 7.3 | 58,829,456 B | `84aa7b61efd2e2e4ee20db54f491b80afccfbb78ca165e78a4c6a451868a849d` |
| ALSA 7.3 | 1,798 B | `58d5f60ae6ac23daa9e3f8f520e27c9e4cc95da16cc76fa327bb46ff76646c1a` |

URLs:

- https://github.com/GengWei1997/kernel-deb/releases/download/kernel-v7.3/linux-image-xiaomi-raphael.deb
- https://github.com/GengWei1997/kernel-deb/releases/download/kernel-v7.3/linux-headers-xiaomi-raphael.deb
- https://github.com/GengWei1997/kernel-deb/releases/download/kernel-v7.3/firmware-xiaomi-raphael.deb
- https://github.com/GengWei1997/kernel-deb/releases/download/kernel-v7.3/alsa-xiaomi-raphael.deb

Do not combine these packages with the Debian 7.2 rootfs until offline inspection confirms kernel ABI, module set, firmware paths, initramfs hooks, DTB and GRUB compatibility.

## C. UEFI boot image/source

- Current source repository: https://github.com/Project-Aloha/mu_aloha_platforms
- Current `main` SHA observed: `83350d64ef103417db7e199d0f9fd9081d4b429c`
- Raphael target: https://github.com/Project-Aloha/mu_aloha_platforms/tree/main/Platforms/SurfaceDuo1Pkg/Device/xiaomi-raphael
- Current build workflow: https://github.com/Project-Aloha/mu_aloha_platforms/blob/main/.github/workflows/selected_device.yml
- Historical binary release: https://github.com/Project-Aloha/mu_aloha_platforms/releases/tag/2402.86
- Historical `xiaomi-raphael_NOSB.img`: 3,162,112 B; no GitHub digest published.

Do not use the historical binary as the approved boot image. Prefer a new build from the current source, pinned to a SHA and accompanied by build logs/artifacts. The latest source commit has not yet been shown to produce a Raphael image in a verifiable CI run.

## D. Offline MSI validation checklist

1. Confirm available disk space and target directory before download.
2. Download only the Debian 7.2 Server rootfs and matching 7.2 packages into an isolated research directory.
3. Compute local SHA-256 and compare byte-for-byte with this manifest.
4. Inspect the 7z archive listing before extraction; extract into a disposable directory, never onto the phone.
5. Inspect image metadata/partition table and mount read-only where feasible.
6. Inspect DEB control metadata, package contents, kernel release, module tree, firmware paths, initramfs hooks and GRUB config.
7. Do not run `chroot`, maintainer scripts, service startup, postinst hooks, or binaries from the image.
8. Record exact file hashes, commands, tool versions, exit codes and findings in the LEONES evidence directory.

No ADB/Fastboot writes, bootloader unlock, recovery changes, repartitioning or device-side operations are part of LNX-R1.

## E. Stop conditions

Stop before download/extraction if disk space is insufficient. Stop before any device interaction if the current Android campaign remains authoritative. Stop before any physical boot if the boot chain, partition map, full backup and recovery path are not independently verified and explicitly approved.
