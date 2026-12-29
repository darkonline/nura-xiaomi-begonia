# Sources / Исходники

| Path | What | Build |
|---|---|---|
| `kernel/` | pmaports package `linux-postmarketos-mediatek-mt6785` (APKBUILD, config, patches against 6.16.4) | put into `pmaports/device/testing/`, add `../extmod/begonia-extmod-*.tar.xz` next to the APKBUILD, `pmbootstrap build linux-postmarketos-mediatek-mt6785` |
| `extmod/` | out-of-tree modules built by the kernel package: MediaTek CONNSYS (btif, connadp, wmt, gen4m Wi-Fi, BT, FM, GPS), CCCI modem, TFA98xx amplifier, video decoder (VCODEC, VCU), VPU | from the kernel APKBUILD |
| `begonia-support/` | pmaports package with the system services; its source tarball is `begonia-config` staged with `deploy.sh --stage`: `rootfs/` without `/lib/firmware`, and `firmware/` with the stock firmware and the GNSS and video decoder chroot templates (`begonia-gps/make-root.sh`, `begonia-vcodec/make-vpud-root.sh`) | `pmbootstrap build begonia-support` |
| `begonia-config/` | services, scripts, configs, NFC app, charging screen, NVRAM import | `deploy.sh --stage DIR` |
| `begonia-wifi/` | `wmt_tool`, `bt_bridge`, `fm_tool` (static aarch64 C), services; `fmapp/` — the FM Radio app (C++/QML, Kirigami) | `aarch64-linux-gnu-gcc -static -O2 -o X X.c`; `fmapp/` — the package `packages/begonia-fm-radio` |
| `begonia-modem/` | `md_fsd`, `md_rpcd`, `ccci_mdinit`, `at_chat` and the modem services | same |
| `begonia-gps/` | GNSS: stock `mnld` chroot setup, NMEA bridge to GeoClue, property shim | see `make-root.sh` |
| `begonia-audio/` | ALSA UCM for mt6785-mt6359 | copy to `/usr/share/alsa/ucm2/` |
| `packages/` | our versions of Nura/Alpine packages (v26.12): ModemManager with the built-in `mtk-ccci` plugin (based on karagos01/plinius-mainline, GPL), libcamera with the begonia sensors, software-ISP autofocus and the GPU debayer, COSMIC Camera, Mesa (Panfrost MediaTek tiles), libfprint (`begonia_fpc`), iio-sensor-proxy (compass), Discover (faster apk backend), plasma-keyboard, Plasma Mobile (PIN unlock without Enter, a headphones icon in the status bar), hunspell-ru, firmware-xiaomi-begonia (touchscreen firmware of both panel variants, CSOT and Tianma; the kernel picks the one of the panel the bootloader reports), begonia-fm-radio (the FM Radio app; its source tarball is `begonia-wifi/fmapp`) | `pmbootstrap build <name>` |
| `begonia-fp/` | fingerprint: `fpcd` (runs the stock FPC trusted app in a process; the TA itself, `fpc-ta.elf`, is not here — `begonia-import` copies it from the phone), service, fprintd/PAM config, the libfprint driver | `aarch64-linux-gnu-gcc -static -O2` |
| `begonia-vcodec/` | hardware video decoding: `begonia-vpud` service (stock `vpud` in a chroot; `make-vpud-root.sh` builds it from images of the stock system/vendor partitions — a backup of your own phone; the blobs are not here), notes. The kernel modules are in `extmod/` | see `make-vpud-root.sh` |
| `begonia-vpu/` | AI processor (VPU): udev rule for `/dev/vpu` and `vpuctl`, a test tool (power, firmware start, the sample algorithm). The driver is in `extmod/vpu`; the bootloader (LK) loads the stock VPU firmware into memory. `npu/` — neural networks with MediaTek's stock NeuroPilot runtime: `install.sh [host]` builds a chroot from images of the stock system/vendor partitions (a backup of your own phone; the blobs are not here) with our helpers — `libnpushim.so` (the stock VPU/ION interface on top of our driver), `tflite_run`, `neuron_bench`, `neuron_probe` — and copies it to the phone; `dist/begonia-npu` runs them (`sudo begonia-npu tflite_run -m neuron MODEL.tflite INPUT`); `demo/vpu-photo-demo.sh` names what is in new camera photos (MobileNet v1 quant from the TensorFlow model storage, not here) | `vpuctl`: `aarch64-linux-gnu-gcc -static -O2 -o vpuctl vpuctl.c`; `npu/`: `build.sh` (Android NDK r30, see `ndk-unpack.sh`) |
| `begonia-camera/` | portrait mode of COSMIC Camera, not in the image. `portrait/`: `depthcam` streams the depth camera (GC5035) on the second capture block next to libcamera and keeps its frames with their start-of-frame times, the app asks for the one taken with the photo (`begonia-depthcam` sets up the sensor link); `begonia-portrait` makes the depth map from the photo and that frame with OpenCV and blurs the background — the subject is a tap, else the largest face (OpenCV Haar cascade: `haarcascade_frontalface_alt2.xml` is OpenCV data under the Intel licence inside the file), else the centre. `stereo/`: the one-time stereo calibration of your phone (a ChArUco board full-screen on a PC monitor: `pc-calib.sh`, `calib.py`) and depth tests. Needs `py3-opencv`, `begonia-camsv1.conf` (module option `camsv1=1`) and the calibration in `/var/lib/begonia-camera/stereo-s5kgw1-gc5035.yml` | `depthcam`, `stereo/dualgrab.c`: `aarch64-linux-gnu-gcc -static -O2` |

Comments and notes inside are partly in Russian. / Комментарии и заметки частично на русском.

## Using these sources in another distribution

Other systems built on postmarketOS (for example the Cheip OS port of begonia) can use this tree as their base instead of copying it:

- **Pin a tag.** Every kernel revision gets a tag, also when there are no images for it; updates without a new kernel get one too. Download `https://github.com/darkonline/nura-xiaomi-begonia/archive/refs/tags/<tag>.tar.gz`, check its sha512, and take `sources/` from it. A newer base is a one-line change of the tag and the sum.
- **Licenses.** The kernel patches, `kernel/` and the modules in `extmod/` are **GPL-2.0-only** (like Linux) and stay so; they cannot be relicensed GPL-3.0. Everything else of ours is MIT: keep `LICENSE` (Copyright (c) 2026 Kreata Media) with any copy. Code by others keeps its own authors and licenses (see the file headers and the `From:` lines of the patches).
- **Fixes to the common part** (kernel, modules, services, packages) — please send them here as pull requests or patches, so that both systems get them. Only what is specific to your system stays in your tree.

## Использование в другой системе

Другие системы на основе postmarketOS (например, порт begonia для Cheip OS) могут брать это дерево как основу, а не копировать его:

- **Ссылайтесь на тег.** Каждая ревизия ядра получает тег, даже без образов; обновления без нового ядра — тоже. Скачайте `https://github.com/darkonline/nura-xiaomi-begonia/archive/refs/tags/<тег>.tar.gz`, сверьте sha512 и возьмите из архива `sources/`. Новая основа — замена одной строки: тега и суммы.
- **Лицензии.** Патчи ядра, `kernel/` и модули из `extmod/` — **GPL-2.0-only** (как Linux) и такими остаются; перелицензировать их под GPL-3.0 нельзя. Остальное наше — MIT: храните `LICENSE` (Copyright (c) 2026 Kreata Media) вместе с любой копией. Чужой код сохраняет своих авторов и лицензии (заголовки файлов и строки `From:` в патчах).
- **Исправления общей части** (ядро, модули, службы, пакеты) присылайте сюда — pull request или патчем, чтобы они попали в обе системы. У себя оставляйте только то, что относится к вашей системе.
