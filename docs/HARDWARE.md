# Hardware status — 0.129.148

English · [Русский](HARDWARE.ru.md) · [Español](HARDWARE.es.md) · [Português (Brasil)](HARDWARE.pt-BR.md)

Legend: ✅ works · 🟡 partly works · ❌ does not work or not done · ⏳ not tested. Status of the latest version, 0.129.148. “Since 0.120.136” and the like mark what changed after beta 0.109.128; each version’s changes are in the [changelog](../CHANGELOG.md).

Everything below was tested on one phone: a Redmi Note 8 Pro (begonia), global/Russian variant, with MIUI 12.5 (Android 11) before installation. Other units may differ. Please report in Issues.

## Core

| Device | Status | Details |
|---|---|---|
| Display, backlight, touch — CSOT panel (DSI), TI LM36274 backlight, Novatek NT36672A touch | ✅ | CSOT panel. Since 0.121.140: the touch firmware and the panel setup follow the panel the bootloader reports, so the Tianma variant uses the same image (touch and display checked on a Tianma phone by a tester of the Cheip OS port). Other panels are untested |
| GPU — ARM Mali-G76 MC4 | ✅ | Panfrost. Clock capped at 806 MHz, like stock for the G90T |
| Buttons (MT6359 PMIC keys, MT6779 keypad), vibration motor | ✅ | |
| CPU MediaTek Helio G90T (MT6785T): 2× Cortex-A76 + 6× Cortex-A55 — frequency scaling, idle | ✅ | 8 cores, frequency follows load; core idle (cpu-off) |
| Thermal protection — LVTS (MT6785) | ✅ | 8 sensors, throttling from 75 °C, like stock. 20 min of full load on 8 cores while charging: cores held at 76–78 °C, battery at most 41 °C. Known issue in 0.109.128: after the first deep sleep the sensors stop reading, so throttling and the emergency shutdown work only until then — fixed in 0.120.136 |
| Battery level — MT6359P fuel gauge | ✅ | Percentage, voltage, temperature. Stock battery profile. Known issue in 0.109.128: under a very heavy load (about 2.5 A) the shown level could fall to 0 % within minutes while the battery was half full — fixed in 0.120.136 (the level returns to the measured charge). Since 0.120.136: below 3.25 V the CPU and below 3.1 V the GPU are slowed down, as in stock. Since 0.121.140: on discharge the level falls at the real rate (it could fall up to twice as fast) Since 0.129.148: under load at about 20 % the level no longer slides to 1 % with the phone powering off (a low-voltage check read the voltage ten times too low; a charger stopped it). |
| Charging — MediaTek MT6360 (charger, Type-C/PD) | ✅ | Currents from the stock device tree: PC port 0.5 A; wall/PD up to 2 A input, 1.8 A charge |
| └ 18 W fast charging | ✅ | USB PD 9 V / 3 A: the contract and the second charger (Qualcomm SMB1351) work, with the stock current rules; the second charger stops as in stock (when the main charger's current falls to 0.75 A; above 80 % only the main charger). Measured on 0.126.145 with a 45 W PD charger: from 29 % the battery takes 3.3 A at 4.33 V ≈ 14.5 W (about 1 % a minute), ≈ 16 W from the charger (an estimate). PE+ (MediaTek Pump Express chargers) is not done. PD at boot: since 0.126.145 it agrees on 9 V (before, the phone sometimes stayed at 5 V) |
| └ End-of-charge voltage | ✅ | 4.33 V — the lowest step of the stock rule (stock lowers 4.39 → 4.33 V as the battery wears; the cycle count of a used battery is unknown, so the gentlest step is used). Higher only with your own build |
| Power-off charging screen | ✅ | Like stock: percentage and animation. Hold power 2 s to boot; unplugging the charger powers off |
| Sleep | ✅ | Deep sleep ≈ 13–16 mA with Wi-Fi, Bluetooth and modem on. Autosleep 20 s after the screen turns off |
| └ Wake on network | ✅ | Wi-Fi Wake-on-WLAN: incoming connections wake the phone |
| └ Alarm from sleep | ✅ | KClock wakes the phone |
| Power off, reboot | ✅ | Including `reboot bootloader` and `reboot recovery`. Since 0.127.146 the power-off follows the vendor kernel: with a charger attached the phone comes back to the charging screen |
| Real-time clock — MT6359P RTC | ✅ | |
| Crash logs (pstore) | ✅ | After a crash: `/var/lib/pstore-archive/` |

## Connectivity

| Device | Status | Details |
|---|---|---|
| Wi-Fi 2.4/5 GHz — MediaTek MT6631 (CONNSYS) | ✅ | Connecting, power saving, recovery after a chip crash. Details: [Wi-Fi, Bluetooth, FM](WIFI-BT-FM.md) |
| └ Hotspot | ✅ | The standard Plasma/NetworkManager hotspot. No client Wi-Fi while it is on |
| Bluetooth — MediaTek MT6631 | ✅ | Scanning, pairing, A2DP headphones, AVRCP, mouse |
| └ Headset microphone and calls (HFP) | ✅ since 0.120.136 | On this chip the Bluetooth voice goes through the connectivity chip's memory, not over HCI (MediaTek BT-CVSD): the kernel gets a "BTCVSD" sound device and `bt_bridge` moves the voice between it and BlueZ. CVSD and mSBC, both directions, checked by ear |
| └ Keyboard | ⏳ | No device to test with |
| FM radio — MediaTek MT6631 | ✅ since 0.125.144.1 | “FM Radio” app (a Kirigami app since 0.125.144.1): tuning, station scan, found and saved stations; the headphone cable is the antenna. In 0.109.128 the sound under PipeWire slows down and turns into noise after a while; since 0.125.144.1 the app plays through its own PipeWire source (checked by ear) |
| └ RDS | ✅ | The station name arrives when the station broadcasts RDS (plug in headphones — they are the antenna); since 0.125.144.1 also RadioText (the current track) and the programme type. Many stations send no RDS |
| NFC — NXP (NCI, nxp-nci-i2c driver) | ✅ | "NFC" app: card type and UID, reading and writing NDEF tags |
| └ Contactless payments | ❌ | Impossible: they need closed keys in the TEE |
| GPS / GLONASS / Galileo / BeiDou — MediaTek MT6631 (GNSS) | ✅ | Through GeoClue (maps, weather). Needs open sky |
| IR blaster — PWM-driven IR LED | ✅ | The “IR remote” app (LG TV tested on an LG NANO896PC, Toshiba CT-90405 built in; your own remotes as ir-keytable TOML files) and `ir-ctl` on `/dev/lirc0` |
| USB: network, MTP, charging — MediaTek MTU3 controller, MT6360 Type-C | ✅ | USB network to the PC (172.16.42.1) by default. Files (MTP) are a separate USB mode, see [INSTALL](INSTALL.md#first-login); the SD card shows up there as a second storage |
| └ OTG: flash drive | ✅ | Through a USB-C → USB-A adapter. The phone does not sleep while a device is plugged in |
| └ OTG: USB-C headset | ✅ | Audio, microphone, volume and play/pause buttons. Sound switches to it when it is plugged in |
| └ OTG: keyboard, mouse | ✅ | |
| └ OTG: Bluetooth dongle | ✅ | Tested with a CSR8510: a second adapter next to the built-in one |
| └ OTG: Wi-Fi dongles | ✅ | Tested with a TP-Link on Ralink RT5370: a second Wi-Fi in NetworkManager next to the built-in one, 2.4 GHz, about 30 Mbit/s down and 19 up. Drivers for Realtek, MediaTek, Ralink and Atheros (ath9k_htc, carl9170) USB chips are in the kernel. The firmware is not in the image: `sudo apk add linux-firmware-other linux-firmware-rtlwifi linux-firmware-rtw88 linux-firmware-ath9k_htc` |
| └ OTG: USB Ethernet, USB serial adapters, NTFS disks, fast USB SSDs (UAS) | ⏳ | Drivers are in the kernel, not tested with devices |
| SD card — MediaTek MSDC | ✅ | |

## Modem

| Feature | Status | Details |
|---|---|---|
| MT6785 modem (integrated LTE Cat.12, CCCI): SIM, 2G/3G/4G registration | ✅ | ModemManager; network mode selection in Settings |
| Incoming SMS | ✅ | |
| Mobile data | 🟡 | The data path works both ways. Full internet access is not tested: our SIM is roaming. The LTE APN is set automatically from the SIM, see [INSTALL](INSTALL.md#mobile-network) |
| Calls | ⏳ | A call reaches the network (modem channel multiplexer, as in stock); a conversation is not tested |
| Outgoing SMS | ⏳ | Not tested |
| USSD | ✅ since 0.129.148 | Balance requests and other codes from the Phone app (Plasma Dialer) and ModemManager |
| SIM Toolkit (carrier menu) | ❌ | The modem sends no menu |
| Modem restart after a crash | ✅ | Automatic, in seconds |

## Audio

| Device | Status | Details |
|---|---|---|
| Loudspeaker — NXP TFA9874 amplifier | ✅ | TFA9874 amplifier. The stock speaker-protection algorithm is missing, so volume is capped (≈ −6 dB from stock) |
| Earpiece — MediaTek MT6359 codec | ✅ | |
| 3.5 mm headphones, auto switching — MT6359 (ACCDET) | ✅ | Since 0.125.144.1 the status bar shows a headphones icon while the sound goes to them |
| └ Headset buttons and microphone | ⏳ | Not tested |
| Microphones (2) — MT6359 | ✅ | |

## Sensors

| Sensor | Status | Details |
|---|---|---|
| Accelerometer, gyroscope — Bosch BMI120 | ✅ | Auto-rotation |
| Ambient light — AMS TSL2591 | ✅ | Auto-brightness, switched by the “Auto brightness” quick settings tile (and, since 0.127.146, on the display settings page, which now fits the screen). Calibrated against a lux meter |
| Proximity — Sensortek STK3332 (stk3310 driver) | ✅ | |
| Magnetometer (compass) — AKM AK09918 | ✅ since 0.125.144 | System compass (iio-sensor-proxy with support for this sensor) and the “Compass” app. Since 0.125.144: checked against an iPhone — within about 5° in all four directions. The self-calibration needs 1–2 minutes of turning the phone every way (screen down too) with the Compass open and leaves out the points taken next to a magnet; the field strength is right (it read 1.5 times too strong). The heading is magnetic north. In 0.109.128 the heading can be far off (up to 150°): the self-calibration rejects the measurements |
| Fingerprint reader — FPC (rear, capacitive) | ✅ since 0.126.145 | Enrolling a finger and unlocking the lock screen work (fprintd; a touch unlocks in 0.1–1.5 s), also after sleep. The reader does not wake a dark screen. The stock reader program is taken from the phone's own vendor partition on first boot Since 0.129.148 the lock screen keeps listening for the finger while it is shown (before, only for its first 30 s); not confirmed on screen yet. |

## Cameras

All cameras work through libcamera with software processing. The app is **COSMIC Camera**, with "0.5 · 1× · 2" buttons and auto-macro; since 0.120.136 also a horizon level, tap to focus, exposure by swiping up and down, noise reduction and sharpening on the GPU, and stock colour tuning for all five cameras. There is no stock-style processing (HDR, night mode): it needs MediaTek's closed ISP and APU. Since 0.124.143: a portrait mode of our own, see the depth camera below.

| Camera | Status | Details |
|---|---|---|
| Main 64 MP — Samsung S5KGW1, DW9800 focus motor | 🟡 | Photos and RAW 4640×3472 (16 MP), viewfinder and video 2320×1736 (4 MP), 30 fps; autofocus (quiet focus motor); 10 bits per pixel; stock colour and lens shading tuning. Known issue in 0.109.128: COSMIC Camera does not know the packed 10-bit RAW format yet, so it runs the main camera as a single 2048×1536 stream — the viewfinder stutters and photos are only 3 MP (16 MP works with libcamera's `cam`); fixed in 0.120.136 (16 MP photos from the RAW, processed on the GPU). Full 64 MP: since 0.123.142 the kernel has the 9280×6944 mode (15 fps) behind the module option `s5kgw1 modes_64m=1`; since 0.127.146 COSMIC Camera takes 64 MP photos (the “64 MP” button: the viewfinder stays at 16 MP, the sensor switches for the shot, the viewfinder pauses for about 1.5 s) |
| Ultra-wide 8 MP — OmniVision OV8856 | ✅ | 1632×1224, 30 fps, 10 bits. Colour correction not calibrated. Since 0.120.136: the full 3264×2448 at 30 fps (8 MP photos) and the stock colour tuning |
| Macro 2 MP — GalaxyCore GC2375 | ✅ | 10 bits |
| Depth 2 MP — GalaxyCore GC5035 | 🟡 | Streams. Since 0.124.143: the portrait mode of COSMIC Camera — background blur by depth, the face stays sharp; it needs a one-time stereo calibration of your phone, the tools are in the sources (`begonia-camera`), not in the image |
| Front 20 MP — Samsung S5K3T1 | ✅ | 2592×1940, 30 fps, 10 bits |
| Flash / torch — MT6360 LEDs | ✅ | Torch in quick settings |
| Video recording | ✅ | In COSMIC Camera |

## Other

| Item | Status | Details |
|---|---|---|
| Hardware video decoding — MediaTek VCODEC | 🟡 | H.264, HEVC, VP8, VP9, MPEG-2, MPEG-4 and H.263 in GStreamer (`v4l2h264dec` and others); 1080p H.264/HEVC ≈ 100–130 fps, the output matches software decoding bit for bit. The codec logic is the stock closed daemon `vpud`, run in a chroot. Apps that draw through OpenGL get the MediaTek tiled frames converted on the GPU (our Mesa fix); the GNOME “Video Player” (Showtime) no longer crashes, its on-screen picture is not checked yet. Since 0.120.136: the decoder outputs plain NV12 by default, so ffmpeg (`h264_v4l2m2m` and others) works too, bit for bit; Xvid in MP4/AVI plays as MPEG-4. Since 0.127.146: Firefox decodes H.264, HEVC and VP9 in hardware (our ffmpeg package and the decoder's NV12 in one buffer), mpv apps such as PlasmaTube use the decoder (`v4l2m2m-copy`). In Firefox HEVC drops more frames than H.264 and VP9 (163 of ~720 over 25 s), and after the source of a playing video is switched, HEVC and VP9 fall back to the CPU |
| AI processor — MediaTek APU 2.0 (2× Cadence Vision P6) | 🟡 | The driver is in the kernel package: power on demand, the stock firmware (loaded by the bootloader) starts on both cores, `/dev/vpu` for the video group; the sample algorithm gives correct results in ≈ 0.85 ms (`vpuctl` in the sources). No apps use it; neural networks need MediaTek's closed libraries. Since 0.123.142: neural networks run on it with MediaTek's own NeuroPilot libraries — TensorFlow Lite models (8-bit), MobileNet v1 in ≈ 16 ms with the same result as on the CPU — through the NPU tools in the sources; the libraries are not in the image, the tools take them from a backup of your phone. Since 0.129.148 the VPU runs at 624 MHz (stock: up to 750 MHz): MobileNet v1 in ≈ 9 ms instead of ≈ 16 ms, the same results; the Neural Camera app (its own package) recognises objects in the camera picture live |
| Android apps (Waydroid) | ✅ | Install separately (`sudo apk add waydroid`); GPU-accelerated |
| Widevine L1, banking apps, games with anti-cheat | ❌ | Impossible without a certified TEE |
