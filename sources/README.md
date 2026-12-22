# Sources / Исходники

| Path | What | Build |
|---|---|---|
| `kernel/` | pmaports package `linux-postmarketos-mediatek-mt6785` (APKBUILD, config, patches against 6.16.4) | put into `pmaports/device/testing/`, add `../extmod/begonia-extmod-*.tar.xz` next to the APKBUILD, `pmbootstrap build linux-postmarketos-mediatek-mt6785` |
| `extmod/` | out-of-tree modules built by the kernel package: MediaTek CONNSYS (btif, connadp, wmt, gen4m Wi-Fi, BT, FM, GPS), CCCI modem, TFA98xx amplifier | from the kernel APKBUILD |
| `begonia-support/` | pmaports package with the system services; its source tarball is `begonia-config` staged with `deploy.sh --stage` plus the firmware | `pmbootstrap build begonia-support` |
| `begonia-config/` | services, scripts, configs, NFC app, charging screen, NVRAM import | `deploy.sh --stage DIR` |
| `begonia-wifi/` | `wmt_tool`, `bt_bridge`, `fm_tool` (static aarch64 C), services, FM app | `aarch64-linux-gnu-gcc -static -O2 -o X X.c` |
| `begonia-modem/` | `md_fsd`, `md_rpcd`, `ccci_mdinit`, `at_chat` and the modem services | same |
| `begonia-gps/` | GNSS: stock `mnld` chroot setup, NMEA bridge to GeoClue, property shim | see `make-root.sh` |
| `begonia-audio/` | ALSA UCM for mt6785-mt6359 | copy to `/usr/share/alsa/ucm2/` |
| `packages/` | ModemManager plugin `mtk-ccci` (based on karagos01/plinius-mainline, GPL), libcamera 0.7 and 0.8 with begonia sensors, COSMIC Camera | `pmbootstrap build <name>` |

Comments and notes inside are partly in Russian. / Комментарии и заметки частично на русском.
