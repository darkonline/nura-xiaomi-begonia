# begonia-config

System setup of the Xiaomi Redmi Note 8 Pro (begonia, MT6785) on postmarketOS
that is not in any package: services, helper programs, firmware, configs.

    ./deploy.sh --check [user@host]   # list what differs on the phone
    ./deploy.sh [user@host]           # install it (then reboot the phone)

Sources: `rootfs/` here (udev, polkit, NetworkManager, nftables, sudoers,
pstore) and the other repositories under `~/src`: begonia-wifi (Wi-Fi/BT
services, wmt_tool, bt_bridge), begonia-modem/tools (modem services and
daemons), begonia-audio (UCM, PulseAudio port switching); vendor firmware from
`~/src/wifi-fw`, `~/src/begonia-fm/stock` and `~/src/begonia-audio/tfa-fw` (from the user's backup, not
for publication). Static helpers are rebuilt when older than their source.

Kernel modules come with the kernel package since r31.

Not covered (by hand):
- the modem NVRAM copy `/var/lib/begonia-modem` (private; the modem writes it
  at run time, so the copy on the phone is the live one) — restore from the
  backup if missing;
- `/var/lib/begonia-wifi` is installed only if absent (private, from the backup);
- NetworkManager connections, Waydroid images, user applications.
