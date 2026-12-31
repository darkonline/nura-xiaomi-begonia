# Linux (postmarketOS / Nura) on the Xiaomi Redmi Note 8 Pro — beta

English · [Русский](README.ru.md) · [Español](README.es.md) · [Português (Brasil)](README.pt-BR.md)

For those CheipOS builders — please credit me as the author.

An unofficial [postmarketOS](https://postmarketos.org) (Nura) build for the **Redmi Note 8 Pro (begonia, MediaTek Helio G90T / MT6785)**: a mainline 6.16.4 kernel with about a hundred patches, and the Plasma Mobile shell.

<p align="center">
  <img src="docs/images/home.jpg" width="30%" alt="Home screen">
  <img src="docs/images/apps.jpg" width="30%" alt="Applications">
  <img src="docs/images/about.jpg" width="30%" alt="About the system">
</p>

## What works

| | |
|---|---|
| **Core** | Display and touch ✅ · GPU ✅ · CPU and thermal 🟡 → ✅ 0.120.136 · Battery ✅ · Charging ✅ · Fast charging 🟡 → ✅ 0.126.145 · Deep sleep ✅ |
| **Wireless** | Wi-Fi ✅ · Bluetooth ✅ · LTE and SMS ✅ · Mobile data 🟡 · Calls ⏳ · GPS ✅ · NFC ✅ · FM radio 🟡 → ✅ 0.125.144.1 · IR ✅ |
| **Audio** | Speaker ✅ · Earpiece ✅ · Headphones ✅ · Microphones ✅ |
| **Sensors** | Motion ✅ · Light ✅ · Proximity ✅ · Compass 🟡 → ✅ 0.125.144 · Fingerprint 🟡 → ✅ 0.126.145 |
| **Cameras** | Main 🟡 · Ultra-wide ✅ · Macro ✅ · Depth 🟡 · Front ✅ · Flash ✅ |
| **Other** | Video decoding 🟡 · USB and OTG ✅ · SD card ✅ · NPU 🟡 |

✅ works · 🟡 partly · ❌ not working · ⏳ not tested · **🟡 → ✅ 0.120.136** — partly in beta 0.109.128, works since the version shown (sources, no images yet). What “partly” means, item by item: **[Hardware status](docs/HARDWARE.md)**.

After beta 0.109.128 (no images yet): the Bluetooth headset microphone (HFP), thermal protection after deep sleep, 16 MP photos and tap to focus — 0.120.136; the Tianma panel variant — 0.121.140; neural networks on the AI processor — 0.123.142; the portrait mode — 0.124.143; the compass — 0.125.144; FM radio with a new app — 0.125.144.1; fingerprint unlock and USB PD at boot — 0.126.145; hardware H.264, HEVC and VP9 in Firefox, mpv apps, 64 MP photos, power-off with a charger attached, display settings that fit the screen — 0.127.146; USSD, the Neural Camera app, a rotation lock that holds when the screen comes back, phone apps first in Discover, the AI processor twice as fast — 0.129.148. Each version in full: **[Changelog](CHANGELOG.md)**.

**[What our patches change](docs/PATCHES.md)** · **[What’s new since 0.105.124](docs/WHATS-NEW.md)**

## Installation

**[Installation guide](docs/INSTALL.md)**: fastboot, three commands. You need an unlocked bootloader and MIUI 12.5 on the phone before you install.

## Wi-Fi, Bluetooth, FM

How they work and where the sources are: **[Wi-Fi, Bluetooth and FM radio](docs/WIFI-BT-FM.md)**.

## Repository layout

| Path | Contents |
|---|---|
| `docs/` | Documentation (EN/RU/ES/PT-BR) |
| `sources/kernel/` | Kernel package: APKBUILD, config, patches against 6.16.4 |
| `sources/extmod/` | Out-of-tree modules (MediaTek Wi-Fi/BT/FM/GPS, CCCI modem, TFA98xx amplifier) |
| `sources/begonia-support/` | The package with the system services |
| `sources/begonia-config/` | Services, scripts and configs (sources of the `begonia-support` package) |
| `sources/begonia-wifi/` | Wi-Fi/BT/FM tools and services (`wmt_tool`, `bt_bridge`, `fm_tool`, the FM app sources) |
| `sources/begonia-modem/` | Open replacements for the MediaTek modem daemons (`md_fsd`, `md_rpcd`, `ccci_mdinit`) |
| `sources/begonia-gps/` | GNSS: the stock `mnld` in a chroot, NMEA bridge to GeoClue |
| `sources/begonia-audio/` | ALSA UCM for the sound card |
| `sources/begonia-fp/` | Fingerprint service (runs the stock FPC trusted app) and the libfprint driver |
| `sources/begonia-vcodec/` | Hardware video decoding service (the stock `vpud` in a chroot) |
| `sources/begonia-vpu/` | AI processor: VPU tools, the NPU tools (neural networks, not in the image) and the Neural Camera app |
| `sources/begonia-camera/` | Portrait mode of COSMIC Camera and the 64 MP module option (not in the image) |
| `sources/packages/` | Our versions of Nura/Alpine packages: ModemManager, libcamera, COSMIC Camera, Mesa, ffmpeg, libfprint, iio-sensor-proxy (compass), Discover, Plasma Mobile, kscreen, KWin, the FM radio app, the Neural Camera app and others |

What each path holds and how to build it: [sources/README.md](sources/README.md).

The images and `.apk` packages are in [Releases](../../releases).

## Proprietary components

The release includes stock firmware taken from the MIUI `vendor` partition: for the Wi-Fi/BT/FM chip, the speaker amplifier, the GNSS daemon `mnld` and the video daemon `vpud` (32-bit Android libraries, run in a chroot). It belongs to MediaTek, Xiaomi and NXP. It is redistributed as is; we grant no license for it. The code in this repository is under the licenses of the projects it comes from: GPL-2.0 for the kernel and modules, MIT for the rest unless stated otherwise.

The NeuroPilot libraries for the AI processor (MediaTek) are not in the release: the NPU tools in the sources take them from a backup of your own phone.

**No phone's own data — radio calibration, MAC addresses, IMEI — is in the image.** On the first boot the system copies it from your own phone's partitions, read-only.

## No warranty

Installing erases your data. A flashing mistake can leave the phone unusable. You do this at your own risk.
