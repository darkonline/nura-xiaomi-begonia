# Sources / Исходники

| Path | What | Build |
|---|---|---|
| `kernel/` | pmaports package `linux-postmarketos-mediatek-mt6785` (APKBUILD, config, patches against 6.16.4) | put into `pmaports/device/testing/`, add `../extmod/begonia-extmod-*.tar.xz` next to the APKBUILD, `pmbootstrap build linux-postmarketos-mediatek-mt6785` |
| `extmod/` | out-of-tree modules built by the kernel package: MediaTek CONNSYS (btif, connadp, wmt, gen4m Wi-Fi, BT, FM, GPS), CCCI modem, TFA98xx amplifier, video decoder (VCODEC, VCU), VPU | from the kernel APKBUILD |
| `begonia-support/` | pmaports package with the system services; its source tarball is `begonia-config` staged with `deploy.sh --stage`: `rootfs/` without `/lib/firmware`, and `firmware/` with the stock firmware and the GNSS and video decoder chroot templates (`begonia-gps/make-root.sh`, `begonia-vcodec/make-vpud-root.sh`) | `pmbootstrap build begonia-support` |
| `begonia-config/` | services, scripts, configs, NFC app, charging screen, NVRAM import | `deploy.sh --stage DIR` |
| `begonia-wifi/` | `wmt_tool`, `bt_bridge`, `fm_tool` (static aarch64 C), services, FM app | `aarch64-linux-gnu-gcc -static -O2 -o X X.c` |
| `begonia-modem/` | `md_fsd`, `md_rpcd`, `ccci_mdinit`, `at_chat` and the modem services | same |
| `begonia-gps/` | GNSS: stock `mnld` chroot setup, NMEA bridge to GeoClue, property shim | see `make-root.sh` |
| `begonia-audio/` | ALSA UCM for mt6785-mt6359 | copy to `/usr/share/alsa/ucm2/` |
| `packages/` | our versions of Nura/Alpine packages (v26.12): ModemManager with the built-in `mtk-ccci` plugin (based on karagos01/plinius-mainline, GPL), libcamera with the begonia sensors, software-ISP autofocus and the GPU debayer, COSMIC Camera, Mesa (Panfrost MediaTek tiles), libfprint (`begonia_fpc`), iio-sensor-proxy (compass), Discover (faster apk backend), plasma-keyboard, Plasma Mobile (PIN unlock without Enter), hunspell-ru | `pmbootstrap build <name>` |
| `begonia-fp/` | fingerprint: `fpcd` (runs the stock FPC trusted app in a process; the TA itself, `fpc-ta.elf`, is not here — `begonia-import` copies it from the phone), service, fprintd/PAM config, the libfprint driver | `aarch64-linux-gnu-gcc -static -O2` |
| `begonia-vcodec/` | hardware video decoding: `begonia-vpud` service (stock `vpud` in a chroot; `make-vpud-root.sh` builds it from images of the stock system/vendor partitions — a backup of your own phone; the blobs are not here), notes. The kernel modules are in `extmod/` | see `make-vpud-root.sh` |
| `begonia-vpu/` | AI processor (VPU): udev rule for `/dev/vpu` and `vpuctl`, a test tool (power, firmware start, the sample algorithm). The driver is in `extmod/vpu`; the bootloader (LK) loads the stock VPU firmware into memory | `aarch64-linux-gnu-gcc -static -O2 -o vpuctl vpuctl.c` |

Comments and notes inside are partly in Russian. / Комментарии и заметки частично на русском.
