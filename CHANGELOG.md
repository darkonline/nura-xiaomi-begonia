# Changelog

English · [Русский](CHANGELOG.ru.md) · [Español](CHANGELOG.es.md) · [Português (Brasil)](CHANGELOG.pt-BR.md)

Newest first. The betas come with images; the other versions are tags without images. The changes since the last beta, grouped by level: [What’s new](docs/WHATS-NEW.md).

## 0.129.148 (2027-01-01)

- Kernel 6.16.4-r129:
  - battery: the fuel gauge's low-voltage check read the voltage ten times too low. A dip below 3.4 V under load (about 20 % charge) armed it, the shown level slid down 1 % every 10 s and the phone powered off with a fifth of its charge left; plugging in a charger stopped it. The check reads millivolts now (patch 0148);
  - AI processor: the VPU runs at 624 MHz instead of 312 (stock: up to 750). MobileNet v1 in 8.8 ms instead of 16.4, the output the same bit for bit as at 312 MHz and on the CPU; a 2-minute stress test (14 041 runs, 5 power cycles) without a mismatch, the VPU at 41 °C. Module option `mt6785_vpu dsp_khz=312000` gives the old clock;
  - display: the picture the bootloader left scanning out is stopped before the IOMMU starts, and the bootloader's display interrupts are switched off (patch 0147). Fewer IOMMU faults at boot; the rest come from another display block, still harmless. Kernel r128 had the first half of this patch only — the display interrupt was disabled by the kernel and the interface stuttered; it was never tagged;
  - `CONFIG_INPUT_JOYDEV=m` for game controllers (`/dev/input/js*`).
- USSD works (ModemManager r51, `sources/packages/modemmanager`): the MediaTek modem rejects the request in UCS-2, so the `mtk-ccci` plugin sends plain ASCII codes as they are; the network's answer that closes the session is read as the answer, not as an error. Checked: a balance request answered from the Phone app (Plasma Dialer) and from `mmcli --3gpp-ussd-initiate`.
- Neural Camera (`begonia-neural-camera` 1.0.0, its own package; source `sources/begonia-vpu/npu/app`): a Kirigami app that names what any camera sees (MobileNet v1), with the time per frame on the VPU or the CPU, a camera menu (remembered; the front camera mirrored), a theme switch and About. The network runs in `begonia-npud`, a socket-activated service around the stock NeuroPilot runtime that quits after a minute idle; it needs the NPU chroot (`npu/install.sh`, from a backup of your phone). Checked on the phone with the user: correct answers, ≈ 9 ms per frame on the VPU.
- Discover r55 (`sources/packages/discover`): opens on the whole catalogue (no “most popular” page, no offline warning); on a phone it shows only apps whose AppStream data says they fit a phone screen (display length up to 360 px or touch support, no larger screen required) — the “Phone apps only” switch in the actions menu shows all of them; it works inside the categories too (left menu).
- ffmpeg 9.1-r52 (`sources/packages/ffmpeg`): HEVC in MKV no longer drops frames in Firefox. Firefox's Matroska demuxer gives a packet the time until the next packet in decoding order, so with B-frames the frames got 133/0/67/0 ms and the hardware path dropped the zero-length ones; the decoder now takes the gap to the previous frame when the packet's duration is empty or off by more than half. Checked over ≈ 25 s: HEVC MKV 18 frames dropped out of 735 (was 143), H.264 10, VP9 22; `hevc_v4l2m2m` output still matches software decoding bit for bit. When a page switches the source of a playing video, the second codec still falls back to the CPU — a Firefox issue.
- KWin 6.8.4-r50 (`sources/packages/kwin`): the rotation lock no longer slips when the screen comes back on. KWin subscribes to the orientation sensor again after the screen wakes, the first reading is “undefined”, and a real reading equal to the last one was not applied, so the screen stayed in the manual orientation. Checked on the phone.
- Fingerprint: the lock screen listened for a finger only during its first 30 s (the default timeout of `pam_fprintd`); a touch after that did nothing. It now listens while the lock screen is shown, 5 tries (`sources/begonia-fp/dist/pam.d/fingerprint-auth`). Not confirmed on screen yet.

## 0.127.146 (2026-12-31)

- Kernel 6.16.4-r127, external modules: the video decoder also offers NV12 in one buffer (`V4L2_PIX_FMT_NV12`), the format Firefox asks for; NV12M and MM21 stay as before, GStreamer keeps NV12M.
- Power off (patch 0146) follows the vendor MT6785 kernel: the PMIC and RTC registers are written in process context, then the kernel resets the phone if the PMIC stays on. Checked: without a cable the phone switches off and starts with the power key, the clock keeps the time; with a charger attached it comes back to the charging screen, as on stock. Shutting down can take up to 90 s when an app does not quit (systemd waits for it). Reported by vicentolabs (Cheip OS port).
- ffmpeg 9.1-r51 (our package, `sources/packages/ffmpeg`): the V4L2 decoders hand their frames over as DRM PRIME (DMA-buf) — the LibreELEC patch set plus two fixes of ours: the plane offsets (`data_offset`), and timestamps for callers that set no time base. Firefox sets none, so every frame used to get timestamp 0 and no duration, and the picture stood still on its first frame. Firefox ESR now plays H.264, HEVC and VP9 in hardware with its default settings — checked on screen with local files (1080p H.264, 720p HEVC and VP9): about 30 fps, 18–20 frames out of ~730 dropped over 25 s for H.264 and VP9; HEVC drops more (163), not solved yet. A profile that once had `media.hardware-video-decoding.enabled` set to false keeps it in `prefs.js`; remove that line. ffmpeg `h264/hevc/vp9_v4l2m2m` output matches software decoding bit for bit.
- Apps built on mpv (PlasmaTube): mpv never picks the V4L2 decoder on its own, and PlasmaTube asks for `hwdec=auto-safe`; a profile in `/etc/skel/.config/mpvqt/mpvqt.conf` switches to `v4l2m2m-copy` once a file is loaded (for an existing user, copy it to `~/.config/mpvqt/`). Checked with libmpv the way PlasmaTube uses it: 1080p H.264 at 30 fps without drops, CPU time over 8 s 7.8 → 1.4 s. PlasmaTube with YouTube is not checked on screen.
- Main camera: 64 MP photos in COSMIC Camera r18. In Photo mode a “64 MP” button on the top bar turns them on (the app hides its format picker there). The viewfinder stays at 16 MP; the shutter switches the sensor to 9280×6944 for one frame: the viewfinder pauses for about 1.5 s, the lens stays where the viewfinder focused it, the frame is taken once the exposure has settled; no live photo or HDR+ burst for these shots. A live viewfinder at 64 MP is not possible: the camera DMA overruns within a second once the interface renders too. Needs the module option `s5kgw1 modes_64m=1` (`sources/begonia-camera/modprobe/begonia-s5kgw1.conf`, installed by `begonia-config`; not in the image).
- Fast charging measured with a USB PD charger (rated 45 W; the phone asks any charger for 9 V / 3 A): from 29 % both chargers run, the battery takes 3.3 A at 4.33 V ≈ 14.5 W, about 1 % a minute, 29 → 32 °C; ≈ 16 W from the charger (an estimate: the second charger's input is not measured). The currents are the stock ones.

- KDE display settings (`kscreen` 6.8.4-r52, our package `sources/packages/kscreen`): the page now fits a phone screen — the labels go above the fields and nothing runs off the right edge (three QML fixes: the panel's scroll view, the separator that fixed the panel's minimum width, and the global settings form that kept its first width). Checked on screen.
- Plasma Mobile device preset (`begonia-config`: `/usr/share/plasma-mobile-device-presets/xiaomi,begonia.conf`): a taller status bar with side paddings and a gap in the middle for the front camera. Not finished: with the date and weekday shown, the icons still reach the camera hole.
- Cheip OS: the notes in [`cheip/`](cheip/) are a one-time handover to the maintainers of the Cheip OS port; they are not kept up to date here after this version.

## 0.126.145 (2026-12-29)

- Kernel 6.16.4-r126: USB PD agrees on 9 V at boot. During boot the kernel took up to 66 ms to publish the charger's offers in sysfs before it answered them; the charger waits about 30 ms, then resets PD, and the phone stayed at 5 V. The phone now answers first and publishes the offers after the contract. Checked: 3 of 3 reboots with a PD charger, 9 V / 3 A.
- Fingerprint unlock on the lock screen works: enrol a finger once in a terminal (`fprintd-enroll`; about 13 touches), then a touch on the reader unlocks the screen in 0.1–1.5 s. Fixed in `begonia-fpcd`: fprintd starts the enrolment right after its duplicate check, while the service still waited for the finger to lift, and the service dropped that command — enrolment stopped after the first touch.

## 0.125.144.1 (2026-12-29)

- FM radio works. The FM Radio app is rewritten as a Kirigami (Qt Quick) app in the KDE style and moved to its own package, `begonia-fm-radio` (`begonia-support` depends on it). Stations found by a scan and saved stations are separate lists: a star saves a station, a saved station stays even when a later scan misses it, deleting can be undone. The station name from RDS (also on stations that scroll it or alternate it with ads, phone numbers and the time), RadioText with the current track and the programme type; a sound spectrum while the window is active. The window fits narrow screens.
- FM sound under PipeWire: the app plays through its own PipeWire source (the FM capture of the sound card); checked by ear on stations with good reception. Fixed: the microphone got into the FM sound — PipeWire's `pw-loopback` drops all its properties when its node name is not ASCII, and WirePlumber linked the microphone into it; the node is named `begonia-fm` now.
- `fm_tool`: RadioText (groups 2A/2B) and the programme type are assembled from the raw RDS groups (the driver's own assembly never completed the text); the scan reports the level in dBm.
- Plasma Mobile r51: a headphones icon in the status bar while the sound goes to headphones (the jack, a Bluetooth or a USB headset); muted, the status bar shows the muted icon as before.

## 0.125.144 (2026-12-29)

- Kernel 6.16.4-r125: compass — the AK09918 magnetometer reads the field at its fixed 0.15 µT per unit; it has no fuse ROM, and the values read there made the field 1.5 times too strong.
- Compass (iio-sensor-proxy r54): the self-calibration works — a fit is checked against the Earth's field in µT, the fastest flips and the points taken next to a magnet are left out, and the result is kept under the device-tree node (it was lost when the I2C bus numbers changed). Checked against an iPhone: within about 5° in all four directions after 1–2 minutes of turning the phone every way (screen down too) with the Compass open. The heading is magnetic north; an iPhone set to true north differs by the local declination.
- Known issues: FM radio — the new audio path of the FM app (since 0.120.136) is not finished: in the last test there was no sound; in 0.109.128 the sound slowed down and turned into noise after a while.

## 0.124.143 (2026-12-29)

- Kernel 6.16.4-r124: cameras — with the second capture block on (module option `mtk_camsv_mt6785 camsv1=1`) libcamera sees all five cameras; the depth camera's link to the second block started enabled, so it listed four. The portrait mode enables that link only while it runs.
- COSMIC Camera r15: a Portrait button for the portrait mode below (shown only when its tools and the calibration are installed); a tap on a camera without autofocus no longer floods the journal with “Control 0x00000025 not found”.
- Portrait mode (`sources/begonia-camera`, not in the image): background blur by the depth camera. The depth camera streams on the second capture block next to the main one; for each photo the frame taken at the same moment (within 25 ms) is matched with OpenCV and a `_portrait.jpg` is written next to the photo (EXIF kept), 4–9 s later. The subject is a tap, else the largest face, else the centre; the in-focus zone covers the face from the nose to the ears. Needs a one-time stereo calibration of your phone (a ChArUco board on a PC monitor; tools in `stereo/`).

## 0.123.142 (2026-12-29)

- Kernel 6.16.4-r123: main camera (S5KGW1) — the full 64 MP mode (9280×6944, 15 fps) behind the module option `s5kgw1 modes_64m=1`; the capture block takes 4 pixels per clock for it (the other cameras as before); apps cannot use it yet.
- NPU tools (`sources/begonia-vpu/npu`, not in the image): neural networks on the VPU with MediaTek's own NeuroPilot libraries, which the tools take from a backup of your phone — a TensorFlow Lite model runner (8-bit models through the stock Neuron delegate), checks against the CPU, a demo that names what is in each new photo, and the `begonia-npu` launcher. MobileNet v1: ≈ 16 ms on the VPU with the same result as on the CPU.

## 0.122.140 (2026-12-29)

- Kernel 6.16.4-r122: AI processor (VPU) — the driver now serves MediaTek's stock NeuroPilot runtime: persistent buffer mappings and the runtime's own requests, on both VPU cores at once (the tools that use it came in 0.123.142).

## 0.121.140 (2026-12-29)

- Kernel 6.16.4-r121:
  - display: the touch firmware and the panel setup follow the panel the bootloader reports, so the CSOT and Tianma variants use the same image (the Tianma setup comes from the mt6785-mainline tree by Dinolek; not tested on a Tianma phone);
  - battery: on discharge the shown level falls at the rate of the measured charge (it could fall up to twice as fast).
- firmware-xiaomi-begonia (Dinolek's package from mt6785-mainline): the touchscreen firmware of both panel variants.
- COSMIC Camera r13: the live-photo buffer stops while the screen is locked (it kept the microphone open, so the phone did not sleep).

## 0.120.136 (2026-12-28)

- Kernel 6.16.4-r120:
  - Bluetooth headset voice (HFP): the sound device "BTCVSD" for the voice path through the connectivity chip's memory; together with the new `bt_bridge`, CVSD and mSBC work in both directions (checked by ear with a Bluetooth headset);
  - thermal protection after sleep: the temperature sensors are set up again on resume — before, they stopped reading after the first deep sleep, so throttling and the emergency shutdown worked only until then (also in 0.109.128);
  - battery: after a voltage dip under heavy load the shown level returns to the measured charge (it could fall to 0 % and stay there until charging);
  - low battery: below 3.25 V the CPU and below 3.1 V the GPU are slowed down, back above 3.4 V — as in stock;
  - Wi-Fi: a Wi-Fi Direct search no longer cuts off the Wi-Fi connection;
  - video decoder: plain NV12 output by default, so ffmpeg (`h264_v4l2m2m` and others) decodes correctly too, not only GStreamer; Xvid in MP4/AVI is decoded as MPEG-4; a stream that ends right after its header (a short `.m4v`) now ends instead of hanging;
  - ultra-wide camera (OV8856): the full 3264×2448 at 30 fps, so 8 MP photos (was 1632×1224);
  - modem: three more channels of the modem multiplexer are available as `wwan0at3`–`wwan0at5` (for diagnostics);
  - quieter kernel log: routine messages of the Wi-Fi, Bluetooth, GPS, modem and video drivers moved to the debug level; the sleep controller's watchdog latches are logged at boot (to find a rare sleep hang).
- Cameras (libcamera r66): stock colour and lens shading tuning for the ultra-wide, front, macro and depth cameras; autofocus on a chosen area; noise reduction and sharpening on the GPU, stronger at high gain; photos are no longer green now and then (the white balance is applied to frames without statistics too); lens shading without a colour cast.
- COSMIC Camera r12: a horizon level, tap to focus (cameras with a focus motor), exposure by swiping up and down (±2 EV), a black and yellow look, no separate “Macro” button (auto-macro stays); the main camera takes 16 MP photos from its MediaTek packed RAW, processed on the GPU (Vulkan) (in 0.109.128 it ran as one 2048×1536 stream with 3 MP photos).
- FM app: a new audio path — its own PipeWire source while it plays, linked to the output by the app; the scan runs muted (sound in the headphones disturbs the reception: their cable is the antenna); station names from the scrolling RDS text. Not finished — see the known issues of 0.125.144.

## 0.109.128 — third beta (2026-12-26)

- Kernel 6.16.4-r109:
  - main camera (Samsung S5KGW1): 10 bits per pixel in the MediaTek packed format, as in stock (unpacked on the GPU); a 16 MP mode (4640×3472, 30 fps) next to the 4 MP one — the viewfinder runs at 4 MP, a photo or RAW is taken at 16 MP; module option `s5kgw1 modes_16m=0` leaves only 4 MP;
  - cameras: cacheable capture buffers with a 64-byte line step — 3A statistics of the main camera 10× cheaper for the CPU, the GPU takes frames without a copy; a storm of capture errors no longer floods the system (the block's interrupts are muted);
  - AI processor (VPU): the driver `mt6785_vpu` is in the kernel package — on-demand power, the stock firmware (loaded by the bootloader) starts on both cores, `/dev/vpu` for the video group; the sample algorithm runs correctly; no apps use it yet;
  - USB Wi-Fi dongles on Ralink (RT2500/RT73/RT2800 USB, e.g. RT5370) and Atheros (ath9k_htc, carl9170) chips; their firmware is in the Alpine packages `linux-firmware-other`, `-ath9k_htc`, `-rtlwifi`, `-rtw88` (not in the image).
- Cameras (libcamera): stock colour matrices, white balance and lens shading tables for the main camera; autofocus twice as fast (statistics every second frame, local refocus first); statistics over the visible part of the frame; the viewfinder and video start at the smallest mode of at least 1080p.
- COSMIC Camera: the RAW stream is requested at the photo size, so photos of the main camera are 16 MP (checked with libcamera; a photo from the app is not checked yet).
- “IR remote” app: a remote control for TVs and other devices through the IR blaster; remotes are ir-keytable TOML files (your own go to `~/.local/share/begonia-ir-remote/remotes`). Built in: LG TV (tested on an LG NANO896PC) and Toshiba CT-90405.
- “Auto brightness” quick settings tile: KWin's automatic brightness on and off (the display settings page does not fit the phone screen, so there was no way to switch it on). The brightness slider teaches it the level you like for the current light.
- Lock screen: after one unlock with the button the PIN is checked as soon as its last digit is typed — no “Next” tap (only the PIN length is remembered, never the PIN).
- Discover: the “no internet” warning closes by itself once the network is up.
- Tested: a Bluetooth USB dongle (CSR8510) works over OTG as a second adapter.
- Known issues: the battery level can drop to 0 % within minutes under a very heavy load (about 2.5 A, e.g. two camera apps at once) while the battery is half full: the stock low-voltage rule takes the level down and it then rises only while charging; a reboot shows the right level (fixed in 0.120.136). The compass can be far off (up to 150°) — its self-calibration rejects the measurements (fixed in 0.125.144). Thermal protection works only until the first deep sleep (fixed in 0.120.136).

## 0.105.124 — second beta (2026-12-25)

- Kernel 6.16.4-r105:
  - hardware video decoding (MediaTek VCODEC with the stock `vpud`): H.264, HEVC, VP8, VP9, MPEG-2, MPEG-4, H.263 in GStreamer; faster frame copy for 1080p;
  - fast charging: USB PD 9 V / 3 A and the second charger Qualcomm SMB1351, with the stock current rules; the second charger works like stock (its voltage limit is above the main one and it stops when the main charger's own current falls to 0.75 A), battery IR compensation as stock; the second charger is found even when the phone booted without a charger;
  - end-of-charge voltage 4.33 V — the lowest step of the stock rule (stock lowers 4.39 → 4.33 V with charge cycles; the cycle count of a used battery is unknown);
  - no more quiet clicks of the main camera's focus motor: one step per settling period of its ringing control;
  - device tree node of the VPU (AI accelerator); no driver yet, nothing is powered;
  - USB OTG after sleep (flash drives were not detected after the first sleep); unplugging a USB device no longer kills the USB host; USB audio (USB-C headsets);
  - the battery level no longer stays too low after a boot (checked against the bootloader's voltage reading);
  - the modem crash handler keeps the phone awake until the modem is back;
  - accelerometer and compass axes come from the device tree;
  - drivers for more USB devices over OTG: UAS, NTFS3, USB serial, USB Ethernet, Bluetooth and Wi-Fi dongles;
  - the SPI bus of the fingerprint reader;
  - the modem driver multiplexes the AT channel (3GPP 27.010, as the stock `gsm0710muxd`): the modem handles voice calls only on its multiplexer channels, an outgoing call now reaches the network;
  - an optional second CAMSV capture block for the depth camera (module parameter `camsv1=1`, off by default, not tested yet); the depth camera can be configured again after the main camera was used.
- Fingerprint reader: the `begonia-fpcd` service runs the stock FPC reader program (copied from the phone's own vendor partition on first boot, not shipped) and a libfprint driver for fprintd and the lock screen. Touch, capture, “no match” and work after sleep are tested; enrolling a finger and unlocking are not tested yet.
- FM radio: RDS checked with headphones as the antenna — the station name arrives on stations that broadcast RDS; `fm_tool` shows RDS block counters (`blocks`).
- Cameras: the ultra-wide, front, macro and depth cameras deliver 10 bits per pixel instead of 8 (libcamera, debayering on the GPU). The main camera stays at 8 bits.
- System:
  - the mobile APN is set automatically from the SIM's carrier (once per SIM);
  - USB file mode (MTP) through the standard USB mode switch, the SD card is shown as a second storage; the USB network address comes back after switching modes;
  - sound switches to a newly connected device (USB-C headset, Bluetooth); no autosleep while a device is plugged into OTG;
  - system compass (iio-sensor-proxy with AK09918 support) and the “Compass” app;
  - Discover is the app store, with a faster Alpine package backend and the Alpine 3.25 catalog; KDE Connect for linking with other devices;
  - USB tethering mode gives the PC working DNS (it had a network but no internet);
  - COSMIC Camera: the “0.5” button works straight from the macro camera;
  - on-screen keyboard: the globe key switches to the next language; word suggestions in Russian and English;
  - Torch (flashlight brightness) and Level apps; the Compass app works again;
  - the video player no longer crashes on opening a video; OpenGL apps get the right picture from the hardware decoder (Mesa);
  - “USB mode” app and quick settings tile; the torch tile opens the brightness on a long press; app categories in Discover;
  - Russian translations for more of Plasma Mobile and for Firefox.

## 0.78 — first beta (2026-12-23)

- Kernel `linux-postmarketos-mediatek-mt6785` 6.16.4-r78 (patches 0001–0099).
- `begonia-support` 0.78: services for Wi-Fi/BT/FM, modem, GNSS, sleep, the charging screen, MTP; first-boot import of the phone's own NVRAM (read-only); first-boot root filesystem grow.
- Plasma Mobile, PipeWire, COSMIC Camera (libcamera 0.8 with begonia sensors and contrast AF), KClock.
