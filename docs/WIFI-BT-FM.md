# Wi-Fi, Bluetooth and FM radio on the MT6785 (begonia)

English · [Русский](WIFI-BT-FM.ru.md) · [Español](WIFI-BT-FM.es.md) · [Português (Brasil)](WIFI-BT-FM.pt-BR.md)

This document explains how Wi-Fi, Bluetooth and FM radio work in the beta and where the sources are. It is for anyone who wants to bring this work to another kernel, another distribution, or another MT6785 phone.

## Summary

| | Status |
|---|---|
| Wi-Fi 2.4/5 GHz (802.11ac), client | ✅ |
| Hotspot | ✅ (no client at the same time) |
| Wake-on-WLAN during sleep | ✅ |
| Recovery after a chip crash | ✅ (~9 s, no reboot) |
| Bluetooth (BR/EDR, LE), A2DP, AVRCP | ✅ |
| Bluetooth headset voice (HFP: CVSD, mSBC) | ✅ since 0.120.136 (not in the 0.109.128 images) |
| FM radio: tuning, station scan | ✅ |
| FM radio sound under PipeWire | ✅ since 0.125.144.1 (in 0.109.128 it slows down and turns into noise after a while) |
| RDS: station name, RadioText, programme type | ✅ since 0.125.144.1, on stations that broadcast RDS (in 0.109.128 the name does not always arrive) |

Everything runs on kernel **6.16.4** (mainline plus patches), with no Android and no closed MediaTek daemons. Only the chip firmware stays closed: it is loaded into the chip itself and does not run on the phone's CPU.

## How it fits together

Wi-Fi, Bluetooth, FM and GNSS on the MT6785 are one block, **CONNSYS** (the MT6631 combo chip plus a subsystem in the SoC). On Android it is driven by MediaTek drivers and closed daemons. There is no mainline driver for it.

```
               user space
 NetworkManager      BlueZ            FM Radio (Kirigami)
      │                │                    │
   nl80211        hci_vhci ◄── bt_bridge    fm_tool
      │                          │          │
 wlan_drv_gen4m      bt_drv (/dev/stpbt)  fmradio_drv (/dev/fm)
      │                          │          │
 wmt_chrdev_wifi ────────── wmt_drv (WMT: power, patches, STP) ── wmt_tool launcher
      │                          │
   connadp                    btif_drv (UART-like channel to CONNSYS)
                              Linux kernel
```

### Kernel modules (out of tree, built together with the kernel package)

| Module | Origin | Role |
|---|---|---|
| `btif_drv` | MTK BSP (`MTK_kernel_modules`) | BTIF channel to CONNSYS |
| `connadp` | MTK BSP | Platform adapter: clocks, EMI |
| `wmt_drv` | MTK BSP | WMT: CONNSYS power-up, ROM/RAM patch download, the STP protocol, chip reset |
| `wmt_chrdev_wifi` | MTK BSP | Switches Wi-Fi on at the driver's request |
| `wlan_drv_gen4m_6785` | MTK BSP (gen4m) | Wi-Fi driver, cfg80211/nl80211 |
| `bt_drv_6785` | MTK BSP | `/dev/stpbt`: HCI over STP |
| `fmradio_drv` | MTK BSP | `/dev/fm`: the MT6631 tuner, RDS |
| `gps_drv` | MTK BSP | `/dev/stpgps` (for GNSS) |

The main changes made when porting to 6.16:

- CONNSYS power goes through the **mainline power domain** (`pm_runtime`) instead of direct SPM register writes. The bus protection bits were checked against stock.
- **PMIC**: LP modes and clkbuf are stubs. There are no direct PMIC writes; stock does not switch XO_WCN either.
- BTIF no longer hangs when the device is missing.
- gen4m:
  - our own `plat_priv.c` and a WEXT stub;
  - the init event offset is fixed (RXD 16);
  - the firmware enters WoW mode from a PM notifier;
  - the full AKM list in AP mode (WPA2/WPA3, PSK-SHA256);
  - the AP role is created on `wlan0`;
  - no rtnl deadlock on a regulatory domain change.
- FM: the `CONNSYS_I2S` back end feeds `Capture_2` in the MT6785 sound driver (kernel patch 0054); debug logging is set by the `dbg_level` parameter.

### Device tree

Kernel package patches `0026`, `0027` and `0070`:

- memory reserved for consys (4 MB) and wifi (6 MB);
- the `btif`, `consys` and `wifi` nodes from the stock device tree;
- the VCN33_1 regulator fixed at 3.3 V, like stock;
- the GPS LNA pins.

### User space (open replacements for the MediaTek daemons)

- **`wmt_tool`** replaces the closed `wmt_loader` and `wmt_launcher`. The protocol was recovered from the kernel sources and by disassembling the stock binaries. It sends ioctls to `/dev/wmtdetect` (chip id → HW init → module init), then to `/dev/stpwmt`: the STP mode, `WMT_SOC.cfg`, and the ROM and MCU patch lists. The daemon answers the kernel's `srh_patch` / `srh_rom_patch` requests.
- **`bt_bridge`** connects `/dev/stpbt` to `/dev/vhci`, so BlueZ sees an ordinary HCI controller. On start the bridge sets the address from NVRAM and sends the stock `0xFC7A` command (sleep timeout). Without that command Bluetooth keeps CONNSYS from sleeping. Since 0.120.136 the bridge also carries headset voice: the MT6631 does not send SCO over HCI, it exchanges voice through CONNSYS memory, which the kernel exposes as the sound device "BTCVSD" (`hw:0,8`); while a synchronous link is up, the bridge moves the voice between that device and the SCO packets BlueZ expects (CVSD and mSBC).
- **`fm_tool`** is the tuner, scan and RDS tool on top of `/dev/fm`. Since 0.125.144.1 it assembles RadioText and the programme type from the raw RDS groups itself. The FM Radio app (`begonia-fm-radio`: Kirigami, its own package since 0.125.144.1, sources in `fmapp/`) runs on top of `fm_tool daemon`. The sound goes through PipeWire: an ALSA source of the FM capture and a `pw-loopback` node named `begonia-fm`. Keep that name ASCII: with other characters pw-loopback 1.6 drops all its properties, and WirePlumber links the microphone into it.
- **systemd services**:
  - `begonia-wmt` — the modules and `wmt_tool launcher`;
  - `begonia-wifi` — NVRAM and Wi-Fi power-up;
  - `begonia-bt`;
  - `begonia-regdom` — the Wi-Fi regulatory domain from the cellular network's country.

### Data that is needed but not in the sources

| File | Source | In the release |
|---|---|---|
| `soc1_0_ram_{mcu,wifi,bt}_2a_1_hdr.bin`, `soc1_0_patch_mcu_2a_1_hdr.bin`, `WIFI_RAM_CODE_soc1_0_2a_1.bin`, `WMT_SOC.cfg`, `wifi.cfg` | MIUI `vendor` partition (`/vendor/firmware`) | in the `begonia-support-firmware` package |
| `mt6631_fm_v1_patch.bin`, `mt6631_fm_v1_coeff.bin`, `fm_cust.cfg` | MIUI `vendor` | in the `begonia-support-firmware` package |
| NVRAM `WIFI` (calibration, MAC), `BT_Addr` | the `nvdata` partition of **your** phone | **no**: copied on the first boot (`begonia-import`) |

`wifi.cfg` has two extra lines: `Wow 1` (Wake-on-WLAN) and `RegP2pMode 0` (hotspot on `wlan0`).

## Sources

- Modules and tools:
  - [`sources/extmod`](../sources/extmod) — the archive the kernel package builds its modules from;
  - [`sources/begonia-wifi`](../sources/begonia-wifi) — `wmt_tool`, `bt_bridge`, `fm_tool`, the services and the FM app (`fmapp/`, built by [`sources/packages/begonia-fm-radio`](../sources/packages/begonia-fm-radio)).
- Kernel patches: [`sources/kernel`](../sources/kernel).
- The BSP sources the port started from:
  - [MiCode/MTK_kernel_modules](https://github.com/MiCode/MTK_kernel_modules) (branch `bsp-warhol-w-oss`);
  - [MiCode/MTK_kernel_device_modules](https://github.com/MiCode/MTK_kernel_device_modules);
  - the [published Xiaomi begonia kernel](https://github.com/MiCode/Xiaomi_Kernel_OpenSource) (Android 11).

## Porting to another MT6785 phone

You will most likely need:

1. the `consys`/`btif`/`wifi` device tree nodes and the memory reservations from your phone's stock device tree;
2. the firmware from its `vendor` partition;
3. the `WIFI` and `BT_Addr` NVRAM files from its `nvdata`.

The modules and tools are common to the MT6785.
