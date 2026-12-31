# Installing beta 0.109.128

English · [Русский](INSTALL.ru.md) · [Español](INSTALL.es.md) · [Português (Brasil)](INSTALL.pt-BR.md)

> **This is a beta.** Installing erases everything on the phone. Only go ahead if you are ready to return to Android by flashing MIUI through fastboot. A clean install from these images has not been tested end to end (see [known issues](#known-issues)). If something goes wrong, open an Issue.

## What you need

- A **Redmi Note 8 Pro (begonia)** with an **unlocked bootloader**: officially with Mi Unlock, or with [mtkclient](https://github.com/bkerler/mtkclient).
- **MIUI 12.5 (Android 11) on the phone before you install.** The system relies on what MIUI leaves behind: the bootloader, the modem firmware and the calibration partitions. Tested with V12.5.3.0.RGGRUXM.
- A PC with Linux, macOS or Windows, and `fastboot` (Android platform-tools).
- `vbmeta.img` from the **official MIUI fastboot ROM** for your region. It is in the `images` folder of the archive.
- From the release: `boot.img`, `begonia-0.109.128-rootfs.img.zst` and `SHA256SUMS`.
- `zstd` to unpack (Linux: the `zstd` package; Windows: [zstd](https://github.com/facebook/zstd/releases) or 7-Zip-zstd).

## Before you start: back up (strongly recommended)

The `nvram`, `nvdata`, `nvcfg`, `persist`, `proinfo`, `protect1` and `protect2` partitions hold **data unique to your phone**: IMEI, MAC addresses and radio calibration. The installation does not touch them. But if they are ever damaged, there is nowhere to get them back from. Back them up with mtkclient:

```bash
python3 mtk.py r nvram,nvdata,nvcfg,persist,proinfo,protect1,protect2 nvram.bin,nvdata.bin,nvcfg.bin,persist.bin,proinfo.bin,protect1.bin,protect2.bin
```

Keep the backup in two places.

## Never do this

- **Never relock the bootloader** (`fastboot flashing lock`, or "clean all and lock" in MiFlash). With a non-stock system that bricks the phone, and only BROM can bring it back.
- Do not flash or erase any partition other than `boot`, `userdata` and `vbmeta`.

## Installation

1. Check the files:
   ```bash
   sha256sum -c SHA256SUMS
   ```
2. Unpack the system image:
   ```bash
   zstd -d begonia-0.109.128-rootfs.img.zst
   ```
3. Put the phone into fastboot: power it off, then hold **Volume down + Power** until the FASTBOOT bunny appears. Connect the cable and check:
   ```bash
   fastboot getvar product
   ```
   It must say `product: begonia`.
4. Flash the system to `userdata`. This erases all Android data:
   ```bash
   fastboot flash userdata begonia-0.109.128-rootfs.img
   ```
5. Flash the kernel:
   ```bash
   fastboot flash boot boot.img
   ```
6. Disable signature verification. Without this the phone ends up in a boot loop:
   ```bash
   fastboot --disable-verity --disable-verification flash vbmeta vbmeta.img
   ```
7. Reboot the phone:
   ```bash
   fastboot reboot
   ```

The first boot takes longer than usual, up to 2–3 minutes. During it the system grows to fill the partition and copies the radio calibration (see below).

## First login

- User **`user`**, password (PIN) **`147147`**. **Change it right away:** run `passwd` in the terminal (QMLKonsole).
- Language: Settings → Language & Region.
- Over USB the phone shows up as a network card: `ssh user@172.16.42.1`.
- To copy files from the PC, switch USB to the file mode (MTP): the “USB mode” app or the quick settings tile → “File transfer”. The phone then is not a network card; the SD card shows up as a second storage. Back: “Network with a computer”. The same from a terminal:

   ```bash
   gdbus call --system --dest com.meego.usb_moded --object-path /com/meego/usb_moded --method com.meego.usb_moded.set_mode mtp_ffs_mode
   ```

   Back to the network: the same command with `developer_mode`.

## What the first boot does

The `begonia-import` service **only reads** the partitions MIUI left behind, and copies from them into `/var/lib`:

- the Wi-Fi and Bluetooth calibration and MAC addresses (`nvdata`);
- the modem NVRAM (`nvdata`, `protect1`, `protect2`) and the modem configuration (`vendor`);
- the GPS file (`nvdata`);
- the program of the fingerprint reader (`vendor`; it belongs to the phone's firmware and is not shipped in the image).

Nothing is written to those partitions. Your data (IMEI, MACs) is not in the image: every phone has its own. If the service cannot find a partition (for example because it was erased), the journal says so: `journalctl -u begonia-import`. To run it again: `sudo /usr/lib/begonia-import/begonia-import.sh --force`.

## Mobile network

For LTE the modem needs your carrier's access point name (APN). By hand it is set like this:

```bash
sudo mmcli -m any --3gpp-set-initial-eps-bearer-settings="apn=internet,ip-type=ipv4v6"
```

Usually you do not need this: once per SIM, the `begonia-apn` service looks up the APN of the SIM's carrier in the mobile-broadband-provider-info database and sets it. Set it by hand if the carrier is not in the database or the APN is wrong; replace `internet` with your carrier's APN. Mobile data is set up in Settings → Mobile network → Access points.

## Updates

- **Never run `sudo apk upgrade -a`.** It replaces our kernel and packages with the versions from the postmarketOS repository, and you lose Wi-Fi, the modem, sleep and the cameras.
- A plain `sudo apk upgrade` is safe as long as the postmarketOS repository has no `linux-postmarketos-mediatek-mt6785` package newer than `6.16.4-r109`. Check before you upgrade: `apk version linux-postmarketos-mediatek-mt6785`.
- New beta versions come out here, as images and `.apk` packages. Install packages with `sudo apk add --allow-untrusted <file>.apk`. The 0.109.128 packages are built for Nura v26.12. From 0.105.124, download all `.apk` files of the release into one folder and install them together: `sudo apk add --allow-untrusted *.apk`, then reboot. Do not install them on 0.78 (v26.06) — moving from 0.78 needs a clean install from the images.

## Known issues

- A clean install from these images has not been tested end to end. The packages themselves (the kernel and the services) run on the developer's phone, and the image is built from the same packages.
- About 10 `mtk-iommu ... fault` lines appear in the boot log: the display is still reading the bootloader's picture. They are harmless.
- Sometimes the USB PD charger does not agree on 9 V at boot, and the phone charges at 5 V. Re-plug the cable. Fixed in 0.126.145.
- If the phone was turned on by plugging in a charger, it shows the charging screen. To boot the system, hold the power button for 2 s. There is no boot splash yet: for about 20 s after the bootloader logo the screen stays black with the backlight on. This is normal.
- The system USB mode panel disappears right after the cable is plugged in; change the mode with the “USB mode” app or tile instead.
- Discover: the “All catalog” page first shows only a few apps; the full list is under “All catalog → More”.
- The display settings page does not fit the screen; automatic brightness has its own quick settings tile. Fixed in 0.127.146.
- Under a very heavy load (about 2.5 A, e.g. two camera apps at once) the battery level can fall to 0 % within minutes while the battery is half full. The phone keeps running; the level comes back after a reboot. Fixed in 0.120.136.
- SSH is enabled and open on every network, Wi-Fi included, with the password `147147`. **Change the password before joining Wi-Fi**, or turn SSH off: `sudo systemctl disable --now sshd`.

## Back to Android

Flash the official MIUI fastboot ROM with MiFlash in **"clean all"** mode (not "clean all and lock"), or with `flash_all.sh` / `flash_all.bat` (not `flash_all_lock`).
