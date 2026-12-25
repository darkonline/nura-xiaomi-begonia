# Changelog / Изменения

What changed since the previous release, grouped by level: [What’s new](docs/WHATS-NEW.md) · [Что нового](docs/WHATS-NEW.ru.md)

## Next / следующая — not released yet / ещё не выпущена

- “IR remote” app: a remote control for TVs and other devices through the IR blaster; remotes are ir-keytable TOML files (your own go to `~/.local/share/begonia-ir-remote/remotes`). Built in: LG TV (tested on an LG NANO896PC) and Toshiba CT-90405.
- “Auto brightness” quick settings tile: KWin's automatic brightness on and off (the display settings page does not fit the phone screen, so there was no way to switch it on). The brightness slider teaches it the level you like for the current light.
- Discover: the “no internet” warning closes by itself once the network is up.
- AI processor (VPU): an experimental driver, not in the packages yet — on-demand power, firmware start on both cores, the sample algorithm runs correctly; no apps use it.
- Known issue: the compass can be far off (up to 150°) — its self-calibration rejects the measurements; to be fixed.

---

- Программа «ИК-пульт»: пульт для телевизора и других устройств через ИК-передатчик; пульты — файлы TOML в формате ir-keytable (свои — в `~/.local/share/begonia-ir-remote/remotes`). Встроены: телевизор LG (проверено на LG NANO896PC) и Toshiba CT-90405.
- Плитка быстрых настроек «Автояркость»: включает и выключает автоматическую яркость KWin (страница настроек экрана не помещается на экран телефона, включить было нечем). Ползунок яркости запоминает удобный уровень для текущего освещения.
- Discover: предупреждение «нет интернета» закрывается само, когда сеть появилась.
- Нейропроцессор (VPU): экспериментальный драйвер, в пакеты ещё не входит — питание по запросу, запуск прошивки на обоих ядрах, пробный алгоритм считает верно; программ, которые им пользуются, нет.
- Известная проблема: компас может сильно ошибаться (до 150°) — автокалибровка отвергает измерения; будет исправлено.

## 0.105.124 — second beta / вторая бета (2026-12-25)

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

---

- Ядро 6.16.4-r105:
  - аппаратное декодирование видео (MediaTek VCODEC со стоковым `vpud`): H.264, HEVC, VP8, VP9, MPEG-2, MPEG-4, H.263 в GStreamer; быстрее копирование кадров 1080p;
  - быстрая зарядка: USB PD 9 В / 3 А и второй зарядник Qualcomm SMB1351, правила токов — стоковые; второй зарядник работает как в стоке (его предел напряжения выше основного, выключается, когда собственный ток основного падает до 0,75 А), компенсация сопротивления батареи — как в стоке; второй зарядник находится, даже если телефон загрузился без зарядки;
  - напряжение конца заряда 4,33 В — нижняя ступень стокового правила (сток снижает 4,39 → 4,33 В по циклам заряда; число циклов у б/у батареи неизвестно);
  - больше нет тихих щелчков мотора фокуса основной камеры: один шаг за период его гашения колебаний;
  - узел VPU (ИИ-ускоритель) в дереве устройств; драйвера пока нет, питание не подаётся;
  - USB OTG после сна (флешки не определялись после первого сна); отключение USB-устройства больше не роняет USB-хост; USB-звук (USB-C гарнитуры);
  - заряд батареи после загрузки больше не остаётся заниженным (сверка с напряжением, измеренным загрузчиком);
  - при сбое модема телефон не засыпает, пока модем не поднимется;
  - оси акселерометра и компаса — из дерева устройств;
  - драйверы для большего числа USB-устройств через OTG: UAS, NTFS3, USB-COM, USB-Ethernet, Bluetooth- и Wi-Fi-донглы;
  - шина SPI сканера отпечатков;
  - драйвер модема мультиплексирует канал AT (3GPP 27.010, как стоковый `gsm0710muxd`): голосовые вызовы модем обрабатывает только на каналах мультиплексора, исходящий вызов теперь уходит в сеть;
  - необязательный второй блок захвата CAMSV для камеры глубины (параметр модуля `camsv1=1`, по умолчанию выключен, пока не проверен); камера глубины снова настраивается после работы основной.
- Сканер отпечатков: служба `begonia-fpcd` запускает стоковую программу сканера FPC (копируется с раздела vendor самого телефона при первой загрузке, в релиз не входит) и драйвер libfprint для fprintd и экрана блокировки. Проверены касание, захват, ответ «нет совпадений» и работа после сна; запись пальца и разблокировка пока не проверены.
- FM-радио: RDS проверен с наушниками-антенной — название станции приходит на станциях, которые передают RDS; `fm_tool` показывает счётчики блоков RDS (`blocks`).
- Камеры: сверхширокая, фронтальная, макро и камера глубины отдают 10 бит на пиксель вместо 8 (libcamera, дебайеризация на GPU). Основная остаётся в 8 битах.
- Система:
  - APN мобильной сети задаётся сам по оператору SIM (один раз для каждой SIM);
  - режим файлов USB (MTP) через штатный переключатель режимов USB, SD-карта видна вторым хранилищем; адрес USB-сети возвращается после смены режима;
  - звук сам переходит на подключённое устройство (USB-C гарнитура, Bluetooth); автосон не срабатывает, пока к OTG подключено устройство;
  - системный компас (iio-sensor-proxy с поддержкой AK09918) и приложение «Компас»;
  - магазин приложений — Discover, с ускоренным модулем пакетов Alpine и каталогом Alpine 3.25; связь с другими устройствами — KDE Connect;
  - режим USB Tethering даёт ПК рабочий DNS (сеть была, интернета не было);
  - COSMIC Camera: кнопка «0,5» срабатывает сразу с макрокамеры;
  - экранная клавиатура: планетка переключает на следующий язык; подсказки слов на русском и английском;
  - программы «Фонарик» (яркость) и «Уровень»; «Компас» снова работает;
  - видеоплеер больше не падает при открытии видео; программы на OpenGL получают от аппаратного декодера верную картинку (Mesa);
  - программа и плитка быстрых настроек «Режим USB»; удержание плитки фонарика открывает яркость; категории программ в Discover;
  - больше русского перевода в Plasma Mobile и в Firefox.

## 0.78 — first beta / первая бета (2026-12-23)

- Kernel `linux-postmarketos-mediatek-mt6785` 6.16.4-r78 (patches 0001–0099).
- `begonia-support` 0.78: services for Wi-Fi/BT/FM, modem, GNSS, sleep, the charging screen, MTP; first-boot import of the phone's own NVRAM (read-only); first-boot root filesystem grow.
- Plasma Mobile, PipeWire, COSMIC Camera (libcamera 0.8 with begonia sensors and contrast AF), KClock.

---

- Ядро `linux-postmarketos-mediatek-mt6785` 6.16.4-r78 (патчи 0001–0099).
- `begonia-support` 0.78: службы Wi-Fi/BT/FM, модема, GNSS, сна, экрана зарядки, MTP; при первой загрузке — копирование NVRAM с самого телефона (только чтение) и растягивание корневой ФС.
- Plasma Mobile, PipeWire, COSMIC Camera (libcamera 0.8 с датчиками begonia и контрастным автофокусом), KClock.
