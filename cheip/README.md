# Notes for the Cheip OS port of begonia

[Русский](README.ru.md)

**Handover.** These notes are handed over once, with 0.127.146, to the
maintainers of the begonia port in Cheip OS (`devices/xiaomi-begonia/`).
They are not kept up to date here. What we keep: the kernel patches, the
out-of-tree modules, the services and packages in this repository, one tag per
version. Hardware fixes are welcome here; Cheip OS integration is decided in
Cheip OS ([#220](https://github.com/cheipstudio-cmyk/cheip-os/issues/220)).

**No guarantees.** This repository is built and tested on Nura (postmarketOS
with systemd and Plasma Mobile). Nothing in this folder has been run on Cheip
OS. It lists what differs and gives a starting point; check each piece on the
phone.

## What to take from this repository

| What | Where | Notes |
|---|---|---|
| Kernel patches | `sources/kernel/` (`0001`–`0146`) | One series on top of the pmaports `linux-postmarketos-mediatek-mt6785` tag. Apply all of them in order. |
| Out-of-tree modules (Wi-Fi, BT, modem, FM, GPS, audio amp, video decoder, VPU) | `begonia-extmod-<date>.tar.xz` from the release tag | Built together with the kernel, into `/lib/modules/<ver>/extra/`. Take it from the tag by sha512, as `build.sh` does now. |
| FM radio app | `sources/packages/begonia-fm-radio` | Needs PipeWire. |
| Firmware and stock blobs | not in git | `begonia-import` copies them from the phone's own partitions on the first boot. Calibration and NVRAM (MAC, IMEI-related files) are personal: never put them in a repository or image. |
| Service scripts | `sources/begonia-*/dist/` | systemd units. OpenRC versions are in [`openrc/`](openrc/). |

## Differences from Nura

### Init: systemd → OpenRC

[`openrc/`](openrc/) has one script for each hardware service:

| OpenRC script | systemd units | Needs |
|---|---|---|
| `begonia-wmt` | `begonia-wmt.service` | — (CONNSYS for Wi-Fi, BT, FM, GPS) |
| `begonia-wifi` | `begonia-wifi.service` | `begonia-wmt` |
| `begonia-bt` | `begonia-bt.service` | `begonia-wmt`, before `bluetooth` |
| `begonia-modem` | `begonia-modem{,-load,-fsd,-rpcd}.service` | before `modemmanager` |
| `begonia-mnld` | `begonia-mnld.service`, `begonia-gnss.service` | `begonia-wmt` |
| `begonia-fpcd` | `begonia-fpcd.service` | — |
| `begonia-vpud` | `begonia-vpud.service` | — |
| [`periodic/begonia-regdom`](periodic/begonia-regdom) | `begonia-regdom.timer` | crond (`/etc/periodic/15min/`) |

Install them to `/etc/init.d/`, `begonia-notify-wait` to
`/usr/lib/begonia-cheip/`, and add them to the `default` runlevel.

- `wmt_tool launcher`, `bt_bridge` and `ccci_mdinit` report readiness with
  sd_notify (`READY=1`). OpenRC has no such protocol:
  [`openrc/begonia-notify-wait`](openrc/begonia-notify-wait) (Python 3)
  creates the socket, starts the daemon and returns once it is ready. Without
  it, Wi-Fi and BT start before CONNSYS has loaded its firmware.
- On a crash, systemd restarts the modem by itself (`Restart=on-failure`; the
  modem driver recovers in seconds). Here, restart it by hand with
  `rc-service begonia-modem restart`, or move `ccci_mdinit` under
  `supervise-daemon`.
- `begonia-modem.sh` calls `systemctl --no-block try-restart
  ModemManager.service` after a modem restart. On OpenRC use
  `rc-service modemmanager --ifstarted restart`.
- Not ported, systemd only:
  - the charging mode at power-on from a charger (`begonia-kpoc` generator,
    `begonia-charger.target`): check `androidboot.bootreason=usb` on the
    kernel command line early in boot;
  - `begonia-autosleep.sh`, which reads `journalctl`, checks inhibitors through
    logind (`busctl`) and the modem state through `systemctl`;
  - `pstore-keep.service`, which copies crash logs and clears the MediaTek
    `expdb` dump;
  - `begonia-grow-root`, `begonia-import` and `begonia-apn`.

### User and permissions

- Our polkit rule `50-begonia-removable-mounts.rules` names the user `user`.
  Cheip OS uses uid 10000: change the name.
- The udev rules give devices to the seat user (`uaccess`) or to groups
  (`video` for `/dev/vpu`). They do not depend on the uid.
- `sudo` asks for a password on Cheip OS. Our console tools (`begonia-npu`,
  test scripts) assume `sudo` without one.

### Shell

Things done only for Plasma Mobile are not needed: device preset,
powerdevil and KClock drop-ins, our `plasma-mobile` patches, Discover.
PipeWire is needed for audio: our UCM files expect it (speaker, earpiece and
headphones are ports of one output).

### Build

GitHub Actions builds the kernel from the pmaports tag with our patches and
the extmod archive; it is the longest step.

## Patch numbers

Our numbers are one series, `0001`–`0146` today. Each new kernel revision adds
the next numbers. Patches that exist only in Cheip OS should not use these
numbers: use `9001` and up (or a `cheip-` prefix). Then a rebase on a new tag
only adds files.

Cheip OS currently has `0146`–`0150` of its own (touch and power-off). Our
`0146` replaces its `0148`–`0150`; see the changes below.

## Changes by version

### 0.127.146

- **Power-off (`0146`):** the MT6359 sequence now runs in the power-off
  prepare handler (process context): RTC "clear lpsd", then PWRHOLD = 0. The
  atomic handler only waits: 100 ms with a charger, 1.1 s without, then resets
  the SoC (with a charger, LK then starts charging mode). The sequence is taken
  from the vendor MT6785 kernel. Left out, because the stock begonia source
  does not confirm them: the 32K export switch (F32KOB), the TMA key and
  SDN_DLY_ENB, and the TOPRGU "charger" reset. Thanks to vicentolabs for the
  report and the logs.
- **Video decoder (extmod):** linear NV12 in one plane for Firefox
  (`h264_v4l2m2m`, `hevc_v4l2m2m`, `vp9_v4l2m2m` in ffmpeg). Firefox also
  needs our ffmpeg package (`sources/packages/ffmpeg`, r51 or later: DRM
  PRIME output and timestamps without a codec time base — with r50 the
  picture stands still on the first frame).
- **Display settings (`sources/packages/kscreen`):** the KDE display module
  fits a phone screen (three QML fixes). KDE only: not needed with the Cheip
  OS shell.
