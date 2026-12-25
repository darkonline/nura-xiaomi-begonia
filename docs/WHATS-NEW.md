# What's new in 0.105.124 since 0.78

[Русский](WHATS-NEW.ru.md) · [All versions](../CHANGELOG.md) · [What our changes touch](PATCHES.md)

The previous release is 0.78 (23 December 2026). The level in brackets tells you which part of the system changed.

## Now works

| What | Level |
|---|---|
| **Hardware video decoding**: H.264, HEVC, VP8, VP9, MPEG-2, MPEG-4, H.263; 1080p at 100–130 fps, bit-exact with software decoding | Kernel, kernel module, Mesa |
| **Fast charging**: USB PD 9 V / 3 A with the second charger (Qualcomm SMB1351), stock current rules and the stock way of ending parallel charging | Kernel |
| **USB OTG after sleep**; unplugging a device no longer kills the USB host; **USB audio** (USB-C headsets) | Kernel |
| **More USB devices** over OTG: drivers for fast USB SSDs (UAS), NTFS disks, USB serial adapters, USB Ethernet, Bluetooth and Wi-Fi dongles (not tested with devices yet) | Kernel |
| **Compass**: system-wide (for maps) and the “Compass” app | iio-sensor-proxy, app |
| **Ultra-wide, front, macro and depth cameras in 10 bits** per pixel instead of 8 (processing on the GPU) | Kernel, libcamera |
| **Mobile APN set automatically** from the SIM's carrier | OS |
| **USB modes**: file transfer (MTP) through the standard USB mode switch, the SD card as a second storage; a “USB mode” app and quick settings tile | OS, DE, app |
| **App store — Discover** with the Alpine 3.25 catalog, app categories and a faster package backend; **KDE Connect** for linking with other devices | DE |
| **Keyboard**: the language key switches to the next language; word suggestions in Russian and English | DE |
| **New apps**: Torch (flashlight brightness), Level | App |
| **Fingerprint reader**: service and fprintd driver, lock screen (enrolling a finger is not tested yet) | Kernel, OS, library |
| **FM RDS** tested with an antenna: the station name arrives when the station broadcasts RDS | Test |

## Fixed

| What | Level |
|---|---|
| The battery level no longer stays too low after a boot | Kernel |
| End-of-charge voltage 4.33 V (the gentlest stock step) instead of 4.35 V | Kernel |
| No quiet clicks of the main camera's focus motor | Kernel |
| The modem takes voice calls on its own channels (27.010 multiplexer, as in stock): an outgoing call reaches the network | Kernel module, OS |
| The depth camera can be configured after the main camera was used | Kernel |
| The phone stays awake while the modem recovers from a crash | Kernel module, OS |
| Accelerometer and compass axes come from the device tree | Kernel |
| The video player no longer crashes on opening a video; OpenGL apps get the right picture from the hardware decoder | Mesa |
| USB tethering gives the PC working DNS; the USB network address comes back after a mode change | OS |
| Sound switches to a newly connected device (USB-C headset, Bluetooth); no autosleep while a device is plugged into OTG | OS |
| Torch quick settings tile: a long press opens the brightness | DE |
| COSMIC Camera: the “0.5” button works straight from the macro camera | App |
| More Russian translation in Plasma Mobile and Firefox | DE, app |

## Changed versions

- Kernel `linux-postmarketos-mediatek-mt6785` 6.16.4-r78 → **6.16.4-r105** (patches 0001–0099 → 0001–0124).
- System: Nura v26.06 → **v26.12** (Alpine 3.25, Plasma 6.8, systemd 262, PipeWire 1.6).
- `begonia-support` 0.78 → **0.105.124**.
- Our package changes on top of the distribution: Mesa, libcamera, libfprint, ModemManager, iio-sensor-proxy, Discover, plasma-keyboard, COSMIC Camera — see [What our changes touch](PATCHES.md).

## Still not working

Enrolling a fingerprint and unlocking with it (not tested), full 64 MP and 10 bits on the main camera, the AI processor (NPU). A phone conversation is not tested. Details: [Hardware status](HARDWARE.md).
