# Wi-Fi, Bluetooth и FM-радио на MT6785 (begonia)

[English](WIFI-BT-FM.md) · Русский · [Español](WIFI-BT-FM.es.md) · [Português (Brasil)](WIFI-BT-FM.pt-BR.md)

Здесь описано, как устроены Wi-Fi, Bluetooth и FM-радио в бете и где лежат исходники. Документ для тех, кто хочет перенести эту работу на другое ядро, дистрибутив или другой телефон на MT6785.

## Кратко

| | Статус |
|---|---|
| Wi-Fi 2,4/5 ГГц (802.11ac), клиент | ✅ |
| Точка доступа | ✅ (без одновременного клиента) |
| Wake-on-WLAN во сне | ✅ |
| Восстановление после сбоя чипа | ✅ (~9 с, без перезагрузки) |
| Bluetooth (BR/EDR, LE), A2DP, AVRCP | ✅ |
| Голос Bluetooth-гарнитур (HFP: CVSD, mSBC) | ✅ с 0.120.136 (в образах 0.109.128 нет) |
| FM-радио: настройка, поиск станций | ✅ |
| Звук FM-радио под PipeWire | ✅ с 0.125.144.1 (в 0.109.128 через некоторое время замедляется и переходит в шум) |
| RDS: название станции, RadioText, тип программы | ✅ с 0.125.144.1, на станциях, которые передают RDS (в 0.109.128 название приходит не всегда) |

Всё работает на ядре **6.16.4** (mainline с патчами), без Android и без закрытых демонов MediaTek. Закрытыми остаются только прошивки чипа: они грузятся в сам чип, на процессоре телефона не исполняются.

## Устройство

Wi-Fi, Bluetooth, FM и GNSS в MT6785 — один блок **CONNSYS** (комбо-чип MT6631 плюс подсистема в SoC). В Android им управляют драйверы MediaTek и закрытые демоны. Mainline-драйвера для него нет.

```
             пространство пользователя
 NetworkManager      BlueZ            FM-радио (Kirigami)
      │                │                    │
   nl80211        hci_vhci ◄── bt_bridge    fm_tool
      │                          │          │
 wlan_drv_gen4m      bt_drv (/dev/stpbt)  fmradio_drv (/dev/fm)
      │                          │          │
 wmt_chrdev_wifi ────────── wmt_drv (WMT: питание, патчи, STP) ── wmt_tool launcher
      │                          │
   connadp                    btif_drv (UART-подобный канал к CONNSYS)
                             ядро Linux
```

### Модули ядра (вне дерева, собираются вместе с пакетом ядра)

| Модуль | Откуда | Что делает |
|---|---|---|
| `btif_drv` | MTK BSP (`MTK_kernel_modules`) | Канал BTIF к CONNSYS |
| `connadp` | MTK BSP | Адаптер платформы: тактирование, EMI |
| `wmt_drv` | MTK BSP | WMT: включение CONNSYS, загрузка ROM-/RAM-патчей, протокол STP, сброс чипа |
| `wmt_chrdev_wifi` | MTK BSP | Включение Wi-Fi по команде драйвера |
| `wlan_drv_gen4m_6785` | MTK BSP (gen4m) | Драйвер Wi-Fi, cfg80211/nl80211 |
| `bt_drv_6785` | MTK BSP | `/dev/stpbt`: HCI поверх STP |
| `fmradio_drv` | MTK BSP | `/dev/fm`: тюнер MT6631, RDS |
| `gps_drv` | MTK BSP | `/dev/stpgps` (для GNSS) |

Основные правки при переносе на 6.16:

- Питание CONNSYS идёт через **домен питания mainline** (`pm_runtime`), а не через прямые записи в регистры SPM. Биты защиты шины сверены со стоком.
- **PMIC**: режимы LP и clkbuf — заглушки. Прямых записей в PMIC нет; XO_WCN и в стоке не переключается.
- BTIF больше не зависает, если устройства нет.
- gen4m:
  - свой `plat_priv.c` и заглушка WEXT;
  - исправлено смещение init-события (RXD 16);
  - переход прошивки в режим WoW из PM-notifier;
  - полный список AKM в режиме точки доступа (WPA2/WPA3, PSK-SHA256);
  - роль AP создаётся на `wlan0`;
  - нет взаимоблокировки rtnl при смене региона.
- FM: BE `CONNSYS_I2S` → захват `Capture_2` в звуковом драйвере MT6785 (патч ядра 0054); журнал отладки по параметру `dbg_level`.

### Дерево устройства

Патчи `0026`, `0027`, `0070` пакета ядра:

- резерв памяти consys 4 МБ и wifi 6 МБ;
- узлы `btif`, `consys`, `wifi` из стокового DT;
- регулятор VCN33_1 зафиксирован на 3,3 В, как в стоке;
- пины LNA для GPS.

### Пространство пользователя (открытые замены демонов MediaTek)

- **`wmt_tool`** заменяет закрытые `wmt_loader` и `wmt_launcher`. Протокол восстановлен по исходникам ядра и дизассемблеру стоковых программ. Ioctl к `/dev/wmtdetect` (порядок: chip id → HW init → module init), затем к `/dev/stpwmt`: режим STP, `WMT_SOC.cfg`, список ROM- и MCU-патчей; демон отвечает ядру на запросы `srh_patch` / `srh_rom_patch`.
- **`bt_bridge`** связывает `/dev/stpbt` с `/dev/vhci`, и BlueZ видит обычный HCI-контроллер. При старте мост задаёт адрес из NVRAM и отправляет стоковую команду `0xFC7A` (тайм-аут сна). Без неё Bluetooth не даёт CONNSYS уснуть. С 0.120.136 мост передаёт и голос гарнитур: MT6631 не шлёт SCO по HCI, голос идёт через память CONNSYS, которую ядро показывает как звуковое устройство «BTCVSD» (`hw:0,8`); пока есть синхронное соединение, мост перекладывает голос между этим устройством и пакетами SCO, которых ждёт BlueZ (CVSD и mSBC).
- **`fm_tool`** — тюнер, поиск, RDS через `/dev/fm`. С 0.125.144.1 он сам собирает RadioText и тип программы из сырых групп RDS. Программа «FM-радио» (`begonia-fm-radio`: Kirigami, свой пакет с 0.125.144.1, исходники в `fmapp/`) работает поверх `fm_tool daemon`. Звук идёт через PipeWire: ALSA-источник захвата FM и узел `pw-loopback` с именем `begonia-fm`. Имя должно быть в ASCII: с другими символами pw-loopback 1.6 теряет все свойства, и WirePlumber подключает к нему микрофон.
- **Службы systemd**:
  - `begonia-wmt` — модули и `wmt_tool launcher`;
  - `begonia-wifi` — NVRAM и включение Wi-Fi;
  - `begonia-bt`;
  - `begonia-regdom` — регион Wi-Fi по стране сотовой сети.

### Данные, которые нужны и которых нет в исходниках

| Файл | Откуда | В релизе |
|---|---|---|
| `soc1_0_ram_{mcu,wifi,bt}_2a_1_hdr.bin`, `soc1_0_patch_mcu_2a_1_hdr.bin`, `WIFI_RAM_CODE_soc1_0_2a_1.bin`, `WMT_SOC.cfg`, `wifi.cfg` | раздел `vendor` MIUI (`/vendor/firmware`) | в пакете `begonia-support-firmware` |
| `mt6631_fm_v1_patch.bin`, `mt6631_fm_v1_coeff.bin`, `fm_cust.cfg` | `vendor` MIUI | в пакете `begonia-support-firmware` |
| NVRAM `WIFI` (калибровка, MAC), `BT_Addr` | раздел `nvdata` **вашего** телефона | **нет**: копируется при первой загрузке (`begonia-import`) |

В `wifi.cfg` добавлены строки `Wow 1` (Wake-on-WLAN) и `RegP2pMode 0` (точка доступа на `wlan0`).

## Исходники

- Модули и программы: [`sources/extmod`](../sources/extmod) — архив, из которого собираются модули в пакете ядра; [`sources/begonia-wifi`](../sources/begonia-wifi) — `wmt_tool`, `bt_bridge`, `fm_tool`, службы и программа FM (`fmapp/`, собирается пакетом [`sources/packages/begonia-fm-radio`](../sources/packages/begonia-fm-radio)).
- Патчи ядра: [`sources/kernel`](../sources/kernel).
- Исходники BSP, с которых начинался перенос: [MiCode/MTK_kernel_modules](https://github.com/MiCode/MTK_kernel_modules) (ветка `bsp-warhol-w-oss`), [MiCode/MTK_kernel_device_modules](https://github.com/MiCode/MTK_kernel_device_modules) и [опубликованное ядро Xiaomi begonia](https://github.com/MiCode/Xiaomi_Kernel_OpenSource) (Android 11).

## Перенос на другой телефон с MT6785

Скорее всего, понадобятся:

1. узлы DT `consys`/`btif`/`wifi` и резерв памяти из стокового DT вашего телефона;
2. прошивки из его раздела `vendor`;
3. NVRAM `WIFI` и `BT_Addr` из его `nvdata`.

Модули и программы общие для MT6785.
