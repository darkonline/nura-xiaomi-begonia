# What's new in 0.109.128 since 0.105.124

English · [Русский](WHATS-NEW.ru.md) · [Español](WHATS-NEW.es.md) · [Português (Brasil)](WHATS-NEW.pt-BR.md) · [All versions](../CHANGELOG.md) · [What our changes touch](PATCHES.md)

The previous release is 0.105.124 (25 December 2026). The level in brackets tells you which part of the system changed. What changed after this release, version by version (no images yet): [changelog](../CHANGELOG.md).

## Now works

| What | Level |
|---|---|
| **Main camera at 16 MP**: photos and RAW at 4640×3472, viewfinder and video at 4 MP, 30 fps (a 16 MP photo from COSMIC Camera is not checked yet) | Kernel, libcamera, app |
| **Main camera in 10 bits** per pixel, in MediaTek's packed format as in stock (unpacked on the GPU) | Kernel, libcamera |
| **Main camera colours and lens shading** from the stock tuning (colour matrices, white balance, corner shading) | libcamera |
| **Autofocus about twice as fast** (a full sweep 1.2 s instead of 2.4 s) | libcamera |
| **AI processor (VPU)**: the driver is in the kernel package; `/dev/vpu`, the stock firmware runs on both cores. No apps use it yet | Kernel module |
| **“IR remote” app**: TV remotes through the IR blaster (LG tested, Toshiba built in, your own as TOML files) | App |
| **“Auto brightness” quick settings tile** | DE |
| **PIN unlock without “Next”**: the lock screen checks the PIN after its last digit | DE |
| **USB Wi-Fi dongles** on Ralink and Atheros chips (drivers; the firmware is installed separately), a **Bluetooth USB dongle** tested | Kernel |

## Fixed

| What | Level |
|---|---|
| The cameras use 10× less CPU for statistics; the GPU takes frames without a copy | Kernel |
| A storm of camera capture errors no longer floods the system | Kernel |
| Camera statistics are taken over the visible part of the frame (exposure and white balance used the top-left corner) | libcamera |
| Discover: the “no internet” warning closes by itself once the network is up | DE |

## Changed versions

- Kernel `linux-postmarketos-mediatek-mt6785` 6.16.4-r105 → **6.16.4-r109** (patches 0001–0124 → 0001–0128).
- `begonia-support` 0.105.124 → **0.109.128**.
- libcamera r53 → **r59**, COSMIC Camera r6 → **r7**, Discover r53 → **r54**, plasma-mobile — **r50** (our version). See [What our changes touch](PATCHES.md).

## Known issues

- Under a very heavy load (about 2.5 A, e.g. two camera apps at once) the battery level can fall to 0 % within minutes while the battery is half full; the phone keeps running and the level comes back after a reboot. Fixed in 0.120.136.
- The compass can be far off (up to 150°). Fixed in 0.125.144: within about 5° of an iPhone.
- Thermal protection works only until the first deep sleep: after it the temperature sensors stop reading, so there is no throttling and no emergency shutdown until a reboot. Fixed in 0.120.136.
- FM radio under PipeWire: after a while the sound slows down and turns into noise. Fixed in 0.125.144.1: a new FM app plays through its own PipeWire source (checked by ear).
- Fingerprint: enrolling a finger stopped after the first touch, so unlocking could not be used. Fixed in 0.126.145.
- Sometimes the USB PD charger does not agree on 9 V at boot, and the phone charges at 5 V. Fixed in 0.126.145.
- Firefox (0.127.146): HEVC drops more frames than H.264 and VP9; when a page switches the source of a playing video, HEVC and VP9 are decoded by the CPU. Fixed in 0.129.148 for HEVC (18 of 735 frames); switching the source — a Firefox issue, not fixed.
- Under load at about 20 % the battery level could slide to 1 % within minutes and the phone power off (a low-voltage check read the voltage ten times too low); a charger stopped it. Fixed in 0.129.148.
- Fingerprint: the lock screen listened for the finger only during its first 30 s. Fixed in 0.129.148 (not confirmed on screen yet).

## Still not working

Full 64 MP on the main camera (the kernel mode is there since 0.123.142; photos in COSMIC Camera since 0.127.146), a Bluetooth headset microphone (HFP; works since 0.120.136). A phone conversation is not tested. Details: [Hardware status](HARDWARE.md).
