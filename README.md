# Linux (postmarketOS / Nura) on the Xiaomi Redmi Note 8 Pro — beta

[Русский](README.ru.md)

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
| **Core** | Display and touch ✅ · GPU ✅ · CPU and thermal ✅ · Battery ✅ · Charging ✅ · Fast charging 🟡 · Deep sleep ✅ |
| **Wireless** | Wi-Fi ✅ · Bluetooth ✅ · LTE and SMS ✅ · Mobile data 🟡 · Calls ⏳ · GPS ✅ · NFC ✅ · FM radio ✅ · IR ✅ |
| **Audio** | Speaker ✅ · Earpiece ✅ · Headphones ✅ · Microphones ✅ |
| **Sensors** | Motion ✅ · Light ✅ · Proximity ✅ · Compass 🟡 · Fingerprint 🟡 |
| **Cameras** | Main 🟡 · Ultra-wide ✅ · Macro ✅ · Depth 🟡 · Front ✅ · Flash ✅ |
| **Other** | Video decoding 🟡 · USB and OTG ✅ · SD card ✅ · NPU 🟡 |

✅ works · 🟡 partly · ❌ not working · ⏳ not tested. What “partly” means, item by item: **[Hardware status](docs/HARDWARE.md)**.

**[What our patches change](docs/PATCHES.md)** · **[What’s new since 0.105.124](docs/WHATS-NEW.md)**

## Installation

**[Installation guide](docs/INSTALL.md)**: fastboot, three commands. You need an unlocked bootloader and MIUI 12.5 on the phone before you install.

## Wi-Fi, Bluetooth, FM

How they work and where the sources are: **[Wi-Fi, Bluetooth and FM radio](docs/WIFI-BT-FM.md)**.

## Repository layout

| Path | Contents |
|---|---|
| `docs/` | Documentation (EN/RU) |
| `sources/kernel/` | Kernel package: APKBUILD, config, patches against 6.16.4 |
| `sources/extmod/` | Out-of-tree modules (MediaTek Wi-Fi/BT/FM/GPS, CCCI modem, TFA98xx amplifier) |
| `sources/begonia-support/` | The package with the system services |
| `sources/begonia-config/` | Services, scripts and configs (sources of the `begonia-support` package) |
| `sources/begonia-wifi/` | Wi-Fi/BT/FM tools and services (`wmt_tool`, `bt_bridge`, `fm_tool`, the FM app) |
| `sources/begonia-modem/` | Open replacements for the MediaTek modem daemons (`md_fsd`, `md_rpcd`, `ccci_mdinit`) |
| `sources/packages/` | Our other packages: the ModemManager plugin, libcamera, COSMIC Camera |

The images and `.apk` packages are in [Releases](../../releases).

## Proprietary components

The release includes stock firmware taken from the MIUI `vendor` partition: for the Wi-Fi/BT/FM chip, the speaker amplifier, the GNSS daemon `mnld` and the video daemon `vpud` (32-bit Android libraries, run in a chroot). It belongs to MediaTek, Xiaomi and NXP. It is redistributed as is; we grant no license for it. The code in this repository is under the licenses of the projects it comes from: GPL-2.0 for the kernel and modules, MIT for the rest unless stated otherwise.

The NeuroPilot libraries for the AI processor (MediaTek) are not in the release: the NPU tools in the sources take them from a backup of your own phone.

**No phone's own data — radio calibration, MAC addresses, IMEI — is in the image.** On the first boot the system copies it from your own phone's partitions, read-only.

## No warranty

Installing erases your data. A flashing mistake can leave the phone unusable. You do this at your own risk.
