# Заметки для порта begonia на Cheip OS

[English](README.md)

**Передача.** Эти заметки переданы один раз, с версией 0.127.146,
maintainer'ам порта begonia в Cheip OS (`devices/xiaomi-begonia/`). Здесь
они больше не обновляются. Что ведём мы: патчи ядра, внешние модули, службы
и пакеты этого репозитория, по тегу на версию. Исправления железа — сюда;
интеграция в Cheip OS решается в Cheip OS
([#220](https://github.com/cheipstudio-cmyk/cheip-os/issues/220)).

**Без гарантий.** Этот репозиторий собирается и проверяется на Nura
(postmarketOS с systemd и Plasma Mobile). Ничего из этой папки не
запускалось на Cheip OS. Здесь перечислено, чем системы отличаются, и дана
отправная точка; каждую часть проверяйте на телефоне.

## Что взять из этого репозитория

| Что | Где | Замечания |
|---|---|---|
| Патчи ядра | `sources/kernel/` (`0001`–`0146`) | Одна серия поверх тега `linux-postmarketos-mediatek-mt6785` из pmaports. Применять все по порядку. |
| Внешние модули (Wi-Fi, BT, модем, FM, GPS, усилитель звука, видеодекодер, VPU) | `begonia-extmod-<дата>.tar.xz` из тега выпуска | Собираются вместе с ядром, в `/lib/modules/<версия>/extra/`. Брать из тега по sha512, как сейчас делает `build.sh`. |
| Программа FM-радио | `sources/packages/begonia-fm-radio` | Нужен PipeWire. |
| Прошивки и стоковые блобы | не в git | `begonia-import` при первой загрузке копирует их с разделов самого телефона. Калибровки и NVRAM (MAC, файлы, связанные с IMEI) — личные: никогда не кладите их в репозиторий или образ. |
| Скрипты служб | `sources/begonia-*/dist/` | Юниты systemd. Версии для OpenRC — в [`openrc/`](openrc/). |

## Отличия от Nura

### Запуск: systemd → OpenRC

В [`openrc/`](openrc/) — по скрипту на каждую службу железа:

| Скрипт OpenRC | Юниты systemd | Нужны |
|---|---|---|
| `begonia-wmt` | `begonia-wmt.service` | — (CONNSYS для Wi-Fi, BT, FM, GPS) |
| `begonia-wifi` | `begonia-wifi.service` | `begonia-wmt` |
| `begonia-bt` | `begonia-bt.service` | `begonia-wmt`, перед `bluetooth` |
| `begonia-modem` | `begonia-modem{,-load,-fsd,-rpcd}.service` | перед `modemmanager` |
| `begonia-mnld` | `begonia-mnld.service`, `begonia-gnss.service` | `begonia-wmt` |
| `begonia-fpcd` | `begonia-fpcd.service` | — |
| `begonia-vpud` | `begonia-vpud.service` | — |
| [`periodic/begonia-regdom`](periodic/begonia-regdom) | `begonia-regdom.timer` | crond (`/etc/periodic/15min/`) |

Скрипты — в `/etc/init.d/`, `begonia-notify-wait` — в
`/usr/lib/begonia-cheip/`, затем добавить их в уровень `default`.

- `wmt_tool launcher`, `bt_bridge` и `ccci_mdinit` сообщают о готовности
  через sd_notify (`READY=1`). В OpenRC такого протокола нет:
  [`openrc/begonia-notify-wait`](openrc/begonia-notify-wait) (Python 3)
  создаёт сокет, запускает демона и возвращается, когда он готов. Без него
  Wi-Fi и BT стартуют раньше, чем CONNSYS загрузит прошивку.
- После сбоя systemd сам перезапускает модем (`Restart=on-failure`; драйвер
  модема восстанавливается за секунды). Здесь — вручную,
  `rc-service begonia-modem restart`, либо поставить `ccci_mdinit` под
  `supervise-daemon`.
- `begonia-modem.sh` после перезапуска модема вызывает
  `systemctl --no-block try-restart ModemManager.service`. В OpenRC —
  `rc-service modemmanager --ifstarted restart`.
- Не перенесено, только для systemd:
  - режим зарядки при включении от зарядника (генератор `begonia-kpoc`,
    `begonia-charger.target`): рано при загрузке проверять
    `androidboot.bootreason=usb` в командной строке ядра;
  - `begonia-autosleep.sh`: читает `journalctl`, проверяет ингибиторы через
    logind (`busctl`) и состояние модема через `systemctl`;
  - `pstore-keep.service`: копирует журналы сбоев и очищает дамп MediaTek в
    `expdb`;
  - `begonia-grow-root`, `begonia-import` и `begonia-apn`.

### Пользователь и права

- Наше правило polkit `50-begonia-removable-mounts.rules` называет
  пользователя `user`. В Cheip OS uid 10000: поменяйте имя.
- Правила udev отдают устройства пользователю за местом (`uaccess`) или
  группам (`video` для `/dev/vpu`). От uid они не зависят.
- В Cheip OS `sudo` спрашивает пароль. Наши консольные инструменты
  (`begonia-npu`, тестовые скрипты) рассчитаны на `sudo` без пароля.

### Оболочка

То, что сделано только для Plasma Mobile, не нужно: пресет устройства,
drop-in'ы powerdevil и KClock, наши патчи `plasma-mobile`, Discover. Для звука
нужен PipeWire: на него рассчитаны наши файлы UCM (динамик, разговорный
динамик и наушники — порты одного выхода).

### Сборка

GitHub Actions собирает ядро из тега pmaports с нашими патчами и архивом
extmod; это самый долгий шаг.

## Номера патчей

Наши номера — одна серия, сейчас `0001`–`0146`. Каждая новая ревизия ядра
добавляет следующие номера. Патчи, которые есть только в Cheip OS, не должны
занимать эти номера: используйте `9001` и выше (или префикс `cheip-`). Тогда
переход на новый тег только добавляет файлы.

Сейчас в Cheip OS свои `0146`–`0150` (тачскрин и выключение). Наш `0146`
заменяет их `0148`–`0150`; см. изменения ниже.

## Изменения по версиям

### 0.127.146

- **Выключение (`0146`):** последовательность MT6359 теперь выполняется в
  обработчике подготовки к выключению (контекст процесса): в RTC «clear lpsd»,
  затем PWRHOLD = 0. Атомарный обработчик только ждёт: 100 мс с зарядником,
  1,1 с без него — и сбрасывает SoC (с зарядником LK затем запускает режим
  зарядки). Последовательность взята из ядра вендора для MT6785. Не взяты,
  потому что стоковые исходники begonia их не подтверждают: отключение вывода
  32K (F32KOB), ключ TMA и SDN_DLY_ENB, сброс TOPRGU в режиме «charger».
  Спасибо vicentolabs за отчёт и журналы.
- **Видеодекодер (extmod):** линейный NV12 в одной плоскости для Firefox
  (`h264_v4l2m2m`, `hevc_v4l2m2m`, `vp9_v4l2m2m` в ffmpeg). Firefox нужен также
  наш пакет ffmpeg (`sources/packages/ffmpeg`, r51 или новее: вывод DRM
  PRIME и метки времени без шкалы кодека — с r50 картинка стоит на первом
  кадре).
- **Настройка экранов (`sources/packages/kscreen`):** модуль экранов KDE
  помещается на экран телефона (три правки QML). Только для KDE: с оболочкой
  Cheip OS не нужен.
