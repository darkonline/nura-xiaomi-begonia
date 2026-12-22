# Linux (postmarketOS / Nura) on the Xiaomi Redmi Note 8 Pro — beta

[Русский](README.ru.md)

An unofficial [postmarketOS](https://postmarketos.org) (Nura) build for the **Redmi Note 8 Pro (begonia, MediaTek Helio G90T / MT6785)**: a mainline 6.16.4 kernel with about a hundred patches, and the Plasma Mobile shell.

**Version 0.78** — beta. The version number is the kernel build (`6.16.4-r78` → 0.78). Releases without a new kernel are numbered 0.78.1, 0.78.2, …

## What works

Wi-Fi, Bluetooth, audio (speakers, headphones, microphones), deep sleep and autosleep (≈ 15 mA), battery and charging, modem (SIM, 2G/3G/4G, SMS), GPS, FM radio, NFC, IR, all five cameras, sensors, and the power-off charging screen.

Not done yet: fast charging, the fingerprint reader, hardware video decoding, full 64 MP, and a system compass. Calls and mobile data are not tested yet.

The details, with sub-items, are in **[Hardware status](docs/HARDWARE.md)**.

## Installation

**[Installation guide](docs/INSTALL.md)**: fastboot, three commands. You need an unlocked bootloader and MIUI 12.5 on the phone before you install.

## Wi-Fi, Bluetooth, FM

How they work and where the sources are: **[Wi-Fi, Bluetooth and FM radio](docs/WIFI-BT-FM.md)**.

## Repository layout

| Path | Contents |
|---|---|
| `docs/` | Documentation (EN/RU) |
| `sources/kernel/` | Kernel package: APKBUILD, config, patches 0001–0099 against 6.16.4 |
| `sources/extmod/` | Out-of-tree modules (MediaTek Wi-Fi/BT/FM/GPS, CCCI modem, TFA98xx amplifier) |
| `sources/begonia-support/` | The package with the system services |
| `sources/begonia-config/` | Services, scripts and configs (sources of the `begonia-support` package) |
| `sources/begonia-wifi/` | Wi-Fi/BT/FM tools and services (`wmt_tool`, `bt_bridge`, `fm_tool`, the FM app) |
| `sources/begonia-modem/` | Open replacements for the MediaTek modem daemons (`md_fsd`, `md_rpcd`, `ccci_mdinit`) |
| `sources/packages/` | Our other packages: the ModemManager plugin, libcamera, COSMIC Camera |

The images and `.apk` packages are in [Releases](../../releases).

## Proprietary components

The release includes stock firmware taken from the MIUI `vendor` partition: for the Wi-Fi/BT/FM chip, the speaker amplifier, and the GNSS daemon `mnld` (32-bit Android libraries, run in a chroot). It belongs to MediaTek, Xiaomi and NXP. It is redistributed as is; we grant no license for it. The code in this repository is under the licenses of the projects it comes from: GPL-2.0 for the kernel and modules, MIT for the rest unless stated otherwise.

**No phone's own data — radio calibration, MAC addresses, IMEI — is in the image.** On the first boot the system copies it from your own phone's partitions, read-only.

## No warranty

Installing erases your data. A flashing mistake can leave the phone unusable. You do this at your own risk.
