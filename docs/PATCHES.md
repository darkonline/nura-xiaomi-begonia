# What our changes do and where they go

English · [Русский](PATCHES.ru.md) · [Español](PATCHES.es.md) · [Português (Brasil)](PATCHES.pt-BR.md)

This beta is postmarketOS (Nura) v26.12 with Plasma Mobile, plus our changes. They sit at different levels of the system. The level decides who would have to accept a change for it to reach everyone (the Linux kernel, Mesa, KDE, the distribution, an app author) and what has to be rebuilt when that project releases a new version.

| Level | What it is | Upstream project |
|---|---|---|
| **Kernel** | Patches to Linux 6.16.4: drivers and the device tree (the hardware description) | Linux (mainline), postmarketOS MT6785 kernel |
| **Kernel module** | Drivers built outside the kernel tree, mostly ported from MediaTek's Android sources | MediaTek (no mainline counterpart yet) |
| **Library / system** | Changes to other projects' packages: Mesa, libcamera, ModemManager, iio-sensor-proxy | Each project |
| **OS** | Our services, scripts and settings in the `begonia-support` package | postmarketOS device package |
| **DE** | Plasma Mobile: settings, quick settings tiles, Discover, the on-screen keyboard | KDE |
| **App** | Our own small apps, and a change to COSMIC Camera | Our own / the app's author |

None of the changes has been submitted upstream yet.

## At a glance

| Area | Level | What the change does | Where |
|---|---|---|---|
| Battery and charging | Kernel | MediaTek fuel gauge from the Android kernel; stock battery profile and battery ID; stock charging currents, JEITA temperature rules, USB PD 9 V and the second charger (SMB1351) | patches 0001–0004, 0007–0015, 0017, 0021, 0025, 0028–0030, 0035, 0039, 0064, 0069, 0106–0111, 0113, 0120–0123, 0131, 0140, 0145, 0148 |
| Power, clock, reboot | Kernel | Power off, reboot to fastboot/recovery, real-time clock storage, the PMIC bus | 0016, 0019, 0022, 0024, 0049, 0146 |
| CPU, GPU, thermal | Kernel | Temperature sensors and throttling (also after sleep), CPU idle, GPU capped at the stock 806 MHz, low battery throttling | 0018, 0020, 0023, 0066, 0132, 0136 |
| Display and touch | Kernel | The touch firmware and the panel setup chosen by the panel the bootloader reports (CSOT or Tianma) | 0137–0139, 0147 |
| Deep sleep | Kernel | System suspend through MediaTek's power controller (SPM), power domains and clocks that must stay on | 0034, 0055–0058, 0068, 0133 |
| USB | Kernel | Device mode without a cable, USB after sleep, OTG host after sleep and on unplug | 0059–0062, 0065, 0069, 0103–0105 |
| Wi-Fi, Bluetooth, FM, GPS | Kernel + kernel module | Memory and pins for the connectivity chip (device tree); MediaTek's Wi-Fi, Bluetooth, FM and GPS drivers ported to 6.16 | 0026, 0027, 0054, 0070, 0072, 0129, 0130; `sources/extmod` |
| Modem | Kernel + kernel module + library | Modem memory and power; MediaTek CCCI driver ported to 6.16; open replacements for the modem daemons; a ModemManager plugin for this modem | 0048, 0050, 0051; `sources/extmod`, `sources/begonia-modem`, ModemManager |
| Audio | Kernel + kernel module | Audio front end and machine driver for MT6785, headset jack, microphones, the loudspeaker amplifier (TFA9874) | 0031, 0032, 0037, 0038, 0040–0046, 0063, 0078, 0094; `sources/extmod` |
| Sensors, IR, LEDs, NFC | Kernel | Light and proximity calibration, sensor mounting, IR blaster, flash LED name, an NFC fix; since 0.125.144: the magnetometer scale | 0033, 0036, 0047, 0052, 0053, 0067, 0079, 0112, 0144 |
| Cameras | Kernel + library + app | MediaTek CAMSV capture driver; drivers for the five sensors and the focus motor; libcamera support for them, autofocus and GPU processing; lens buttons in COSMIC Camera | 0071, 0073–0077, 0080–0093, 0095–0099, 0114, 0116–0118, 0124–0128, 0134, 0135, 0141–0143; libcamera; COSMIC Camera |
| Video decoding | Kernel + kernel module + library | Video decoder hardware in the device tree; MediaTek decoder driver ported to 6.16 (with the stock `vpud` daemon); Mesa converts MediaTek tiled frames on the GPU | 0100–0102; `sources/extmod`; Mesa |
| AI processor (VPU) | Kernel + kernel module | VPU node and supply in the device tree; a driver that powers the VPU on demand, starts the stock firmware and runs its algorithms through `/dev/vpu`; since 0.122.140: buffer mappings and raw requests for MediaTek's stock NeuroPilot runtime (neural networks; our NPU tools since 0.123.142) | 0119; `sources/extmod`, `sources/begonia-vpu` |
| Fingerprint reader | Kernel + service + library | SPI bus for the reader; the `begonia-fpcd` service runs the stock reader program (taken from the phone's own vendor partition, not shipped in the release); a libfprint driver for fprintd and the lock screen | 0115; `begonia-fpcd`, libfprint |
| Compass | Library + app | iio-sensor-proxy reads the raw magnetometer and calibrates itself (since 0.125.144: a working self-calibration); the “Compass” app | 0144; iio-sensor-proxy; `begonia-support` |
| System services | OS | Starting Wi-Fi/BT/FM/GPS/modem, autosleep, the power-off charging screen, first-boot copy of the phone's own calibration data, mobile APN by carrier, crash log collection, USB tethering fixes | `begonia-support` |
| Plasma Mobile | DE | Torch tile opens brightness on long press, USB mode and auto brightness tiles, PIN unlock without “Next”, power management without network loss in sleep, keyboard language key and word suggestions, Discover catalog for Alpine packages; since 0.125.144.1: a headphones icon in the status bar | `begonia-support`, plasma-mobile, plasma-keyboard, Discover |
| Apps | App | FM Radio (since 0.125.144.1: a Kirigami app in its own package), NFC, Torch, Level, Compass, USB mode, IR remote | `begonia-support`, `begonia-fm-radio` |

## Kernel patches by area

The patch files are in [`sources/kernel/`](../sources/kernel). Each one is a single change against Linux 6.16.4.

### Battery and charging

- **0001–0002** — fix the MT6359 auxiliary ADC readings.
- **0003–0004, 0007–0013, 0015, 0017** — import MediaTek's fuel gauge and battery manager from the Android kernel and make them build and run on mainline.
- **0014** — the MT6360 charger reports state changes.
- **0021, 0113** — the initial battery level comes from the bootloader's voltage reading, not from the voltage under load; a stale saved level is corrected at boot.
- **0025** — design capacity from the stock battery profile (4466 mAh).
- **0028** — 100 % and “Full” at the end of charging.
- **0029, 0030** — stock charging current by charger type, software JEITA (temperature) rules, USB PD chargers that the USB detection reports as non-standard.
- **0035** — battery status “Charging” when a cable is plugged in.
- **0039** — stock battery ID voltages, so the right battery profile is chosen.
- **0064** — the shown level does not lag far behind the real one after boot.
- **0131** — the shown level returns to the real one after a voltage dip under heavy load (0.120.136).
- **0140** — on discharge the shown level falls at the rate of the real one; it fell up to twice as fast (a unit error in MediaTek's algorithm) (0.121.140).
- **0148** — the fuel gauge's low-voltage check reads the voltage in mV (it divided it by ten, so a dip below 3.4 V under load slid the level to 1 % and powered the phone off).
- **0145** — USB PD at boot: the phone answers the charger's offers first and publishes them in sysfs after the contract; during boot publishing took up to 66 ms, the charger reset PD and the phone stayed at 5 V (0.126.145).
- **0069** — the MT6360 turns its charger detector off after detection (otherwise the PC lost the phone after USB mode changes).
- **0106–0111** — the second charger chip Qualcomm SMB1351 on I2C8, USB PD 9 V / 3 A, stock rules for parallel charging.
- **0120–0123** — charging as stock: battery IR compensation and the main charger's own current (MT6360), the second charger's voltage limit above the main one, parallel charging ends at 0.75 A of the main charger; the SMB1351 is found when charging starts; end-of-charge voltage 4.33 V.
- **0119** — device tree node of the VPU (AI accelerator) and its supply; the driver is a kernel module (`sources/extmod/vpu`).

### Power, clock, reboot

- **0016** — the real-time clock exposes its spare registers (used by the fuel gauge).
- **0019** — the PMIC in the device tree.
- **0022** — power off through the PMIC, as in stock.
- **0146** — power off in the order of the vendor MT6785 kernel: the PMIC and RTC registers are written in process context (they were written with interrupts off, where the PMIC bus may not sleep), then the kernel waits and resets the phone if the PMIC stays on — with a charger attached the phone comes back to the charging screen, as on stock (0.127.146; checked with and without a charger).
- **0024** — `reboot bootloader` and `reboot recovery` set the flags the bootloader reads.
- **0049** — the PMIC bus turns its CRC check off after a CRC error, as in stock (otherwise an interrupt storm).

### CPU, GPU, thermal, kernel core

- **0005–0006** — export `irq_to_desc` again for the imported MediaTek drivers.
- **0018** — the auxiliary ADC in the device tree.
- **0020** — LVTS temperature sensors with calibration from eFuse.
- **0023** — CPU idle state (core off).
- **0066** — the GPU is capped at 806 MHz, as in stock for the G90T.
- **0132** — low battery voltage throttling with the MT6359 LBAT comparator: the CPU below 3.25 V and the GPU below 3.1 V are slowed down, as in stock (0.120.136).
- **0136** — the LVTS temperature controllers are set up again after sleep: the power controller cuts their power, and after the first deep sleep the sensors stopped reading, so throttling worked only until then (0.120.136).

### Display and touch

- **0137, 0138** — the touchscreen firmware is chosen by the panel the bootloader reports, CSOT or Tianma (0.121.140).
- **0139** — the Tianma panel variant: its setup sequence from the mt6785-mainline tree by Dinolek, chosen the same way, so one image serves both variants (0.121.140; touch and display later checked on a Tianma phone by a tester of the Cheip OS port).
- **0147** — the display stops the picture the bootloader left scanning out before the IOMMU starts (fewer IOMMU faults at boot; the rest come from another display block), and switches the bootloader's display interrupts off.

### Deep sleep

- **0034** — the watchdog is pinged in time and stopped during sleep.
- **0055** — clocks of the multimedia power domains, so they can turn off.
- **0056** — a clock that must never be turned off (the phone reset during sleep without it).
- **0057** — system suspend through MediaTek's SPM, with the stock arguments and the SSPM command for turning the 26 MHz clock off.
- **0058** — the connectivity and modem domains stay on in sleep so they can wake the phone.
- **0068** — LED brightness changes wait until the I2C bus is awake.
- **0133** — the SPM watchdog latches are written to the kernel log at boot, to find the cause of a sleep hang (0.120.136).

### USB

- **0059, 0060** — the USB controller starts in device mode and stays stopped without a cable.
- **0061, 0103** — set the USB block up again after sleep cut its power.
- **0062** — report a cable unplug to the USB gadget.
- **0065** — stop the device controller for sleep when no host is connected (sleep on a wall charger).
- **0104, 0105** — the OTG host after a power loss, and on unplug.

### Wi-Fi, Bluetooth, FM, GPS

- **0026, 0027** — memory reserved for the connectivity chip and the Wi-Fi firmware; Wi-Fi/BT supply at 3.3 V.
- **0054** — the FM radio audio path into the sound card.
- **0129, 0130** — Bluetooth voice (SCO) through BTCVSD: the device tree node and the sound card front end "BTCVSD" (0.120.136).
- **0070, 0072** — the GPS antenna amplifier pin.

### Modem

- **0048** — the modem in the device tree, stock supply voltages.
- **0050** — the modem supplies stay on, as in stock.
- **0051** — the modem's data path (DPMAIF).

### Audio

- **0031, 0032** — MT6785 audio front end and the MT6785 + MT6359 machine driver.
- **0037** — the MT6359 volume controls were inverted.
- **0038** — 44.1 kHz recording.
- **0040–0042** — headset jack detection, stock threshold.
- **0043–0045** — the loudspeaker amplifier on I2S3.
- **0046** — DC-coupled microphones (the input saturated before).
- **0063** — the stock headphone volume limit.
- **0078** — mono mix for the single loudspeaker.
- **0094** — no 32-bit memory mode (it gave distorted sound).

### Sensors, IR, LEDs, NFC

- **0033** — the IR blaster.
- **0036, 0047, 0052, 0053** — the light sensor (TSL2591) with calibration against a lux meter; the proximity threshold.
- **0067** — NFC: cards with several protocols (e.g. bank cards) could not be read.
- **0079** — the flash LED name for the standard torch.
- **0112** — accelerometer and compass mounting matrices.
- **0144** — the compass: the AK09918 has no fuse ROM, its sensitivity is a fixed 0.15 µT per unit; the field read 1.5 times too strong (0.125.144).

### Cameras

- **0073, 0074, 0080, 0087** — the multi-channel I2C controllers the cameras sit on, also after sleep.
- **0076, 0082, 0085, 0089, 0096, 0114** — a new MediaTek CAMSV raw capture driver: CSI ports, two sensors behind a switch, C-PHY, 2 pixels per clock, 16-bit output.
- **0116, 0117** — the second capture block CAMSV1 for the depth camera (to stream together with the main camera). Off by default, enabled with the module parameter `camsv1=1`; not tested yet.
- **0118** — the depth camera can be configured again after the main camera was used.
- **0124** — the main camera's focus motor moves one step per settling period of its ringing control: no more quiet clicks.
- **0071, 0075, 0077** — ultra-wide OmniVision OV8856.
- **0081, 0083** — front Samsung S5K3T1 (new driver).
- **0084, 0086** — macro GalaxyCore GC2375 (new driver).
- **0088, 0090** — main Samsung S5KGW1 (new driver).
- **0091–0093, 0095, 0099** — the main camera's focus motor (DW9800): power, speed limit, quiet rest position.
- **0097, 0098** — depth GalaxyCore GC5035 (new driver).
- **0125–0127** — CAMSV: MediaTek packed 10-bit output for the main camera (as stock), cacheable buffers with a 64-byte line step, frames up to 4640×3472, a guard against storms of capture errors.
- **0128** — the 16 MP (4640×3472) mode of the S5KGW1, from the stock preview table.
- **0134, 0135** — the ultra-wide at its full 3264×2448, 30 fps, from the stock capture table; the driver keeps the chosen Bayer order (0.120.136).
- **0141, 0142** — the full 64 MP (9280×6944, 15 fps) mode of the S5KGW1 from the stock tables, behind the module parameter `s5kgw1 modes_64m=1`; CAMSV chooses the pixels per clock from the sensor's link rate (4 for 64 MP, the other cameras as before) and takes frames up to 9280×6944 (0.123.142).
- **0143** — with the second capture block (`camsv1=1`) the links of the sensors to it start disabled, so libcamera can link every camera to the first block and lists all five (the depth camera's link was enabled at start and libcamera saw four); the portrait mode enables it for the depth camera only while it runs (0.124.143).

### Video decoding

- **0100–0102** — the video codec processor and decoder in the device tree, and the clock that keeps the decoder's power domain working.

### Fingerprint reader

- **0115** — the SPI bus of the reader. The reader itself is handled by the `begonia-fpcd` service (see “Our components”).

## Kernel modules built outside the tree

They are built together with the kernel package from [`sources/extmod/`](../sources/extmod): MediaTek Wi-Fi (gen4m), Bluetooth, FM radio, GPS and their common layer (WMT, BTIF); the CCCI modem driver; the NXP TFA98xx amplifier driver; the MediaTek video decoder with its helpers; the VPU (AI processor) driver. They are ports of MediaTek's GPL Android drivers to Linux 6.16, with our fixes (power management, sleep, hotspot, regulatory domains, linear video output; since 0.127.146 also NV12 in one buffer for Firefox).

## Other projects' packages we change

| Package | Level | Our change |
|---|---|---|
| Mesa 26.3 | Library | Panfrost: MediaTek tiled video frames are converted correctly (no crash, right picture) |
| ffmpeg 9.1 | Library | Since 0.127.146: V4L2 decoders hand frames over as DRM PRIME (LibreELEC patches) with the plane offsets from `data_offset`, and timestamps kept when the caller sets no time base — hardware H.264, HEVC and VP9 in Firefox |
| libfprint | Library | `begonia_fpc` driver: fingerprint enrolment and matching through the `begonia-fpcd` service |
| libcamera | Library | MediaTek CAMSV and the five sensors; contrast autofocus; GPU processing of 10-bit sensors and of the MediaTek packed format; stock colour and lens shading tuning for the main camera; since 0.120.136: stock tuning for all five cameras, autofocus on a chosen area, GPU noise reduction and sharpening, white balance on every frame |
| ModemManager | Library | Built-in plugin for the MediaTek CCCI modem (based on the plugin from plinius-mainline): data, network mode, initial LTE APN Since 0.129.148: USSD. |
| iio-sensor-proxy | Library | Compass from the raw magnetometer (AK09918); since 0.125.144: the calibration is kept under the device-tree node and checked against the Earth's field, without the fastest flips and the points next to a magnet |
| Discover | DE | Faster Alpine package backend; app categories; `appstream://` links open the right package Since 0.129.148: opens on the whole catalogue; only phone apps by default (AppStream display length and touch support), a switch shows all. |
| plasma-mobile | DE | The lock screen checks the PIN after its last digit, once its length is known (the PIN itself is not stored); since 0.125.144.1: a headphones icon in the status bar while the sound goes to headphones (the jack, Bluetooth, USB) |
| KWin 6.8 | DE | Since 0.129.148: the rotation lock holds when the screen comes back on (the first orientation reading after the sensor is subscribed again is applied) |
| kscreen 6.8 | DE | Since 0.127.146: the display settings page fits a phone screen (the forms collapse their labels above the fields) |
| plasma-keyboard | DE | The language key switches to the next language; word suggestions in Russian and English |
| hunspell-ru | OS | Russian dictionary for word suggestions |
| COSMIC Camera | App | “0.5 · 1× · 2” lens buttons, auto-macro, the depth and macro cameras in the camera list; RAW at the photo size; since 0.120.136: horizon level, tap to focus, exposure by swiping, photos from the MediaTek packed RAW processed on the GPU; since 0.121.140: the live-photo buffer stops while the screen is locked; since 0.124.143: the Portrait button (background blur by the depth camera, `sources/begonia-camera`); since 0.127.146: 64 MP photos (the “64 MP” button; the sensor switches to the full mode for the shot only) |

## Our own components

- **`begonia-support`** (OS): system services for Wi-Fi/BT/FM, GNSS, the modem, the video daemon, autosleep, the charging screen, first-boot import of calibration data from the phone's own partitions (read-only), mobile APN by carrier, crash logs; configuration for NetworkManager, PipeWire, the firewall, udev and polkit. Sources: [`sources/begonia-config`](../sources/begonia-config).
- **Plasma Mobile settings** (DE): the torch tile opens brightness on long press; USB mode and auto brightness tiles; power management uses our sleep, so Wi-Fi stays connected in sleep; Discover is the app store.
- **Apps** (App): FM Radio (since 0.125.144.1 a Kirigami app, the package `begonia-fm-radio`: found and saved stations, the RDS name, RadioText and programme type, a sound spectrum; sources in [`sources/begonia-wifi/fmapp`](../sources/begonia-wifi/fmapp)), NFC, Torch (brightness), Level, Compass, USB mode, IR remote.
- **Open replacements for MediaTek daemons**: the Wi-Fi/BT launcher, the Bluetooth bridge, the FM tool ([`sources/begonia-wifi`](../sources/begonia-wifi)); the modem file and RPC daemons and init ([`sources/begonia-modem`](../sources/begonia-modem)).
- **`begonia-fpcd`** (OS): the fingerprint service — runs the stock FPC reader program outside the TEE and gives libfprint a simple socket protocol; fingerprint templates stay on the phone, readable by root only ([`sources/begonia-fp`](../sources/begonia-fp)).
- **NPU tools** (since 0.123.142, not in the image): neural networks on the VPU with MediaTek's stock NeuroPilot libraries — a library that gives them the stock VPU interface on top of our driver, a TensorFlow Lite runner, checks against the CPU, a photo demo; the libraries come from a backup of your phone ([`sources/begonia-vpu`](../sources/begonia-vpu)).

Stock binaries that still run: the video daemon `vpud` and the GNSS daemon `mnld` (32-bit Android, in a chroot), plus firmware; with the NPU tools also MediaTek's NeuroPilot libraries (64-bit Android, in a chroot, not shipped). See [Proprietary components](../README.md#proprietary-components).
