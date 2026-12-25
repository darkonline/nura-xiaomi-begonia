# Changelog / Изменения

What changed since the previous release, grouped by level: [What’s new](docs/WHATS-NEW.md) · [Что нового](docs/WHATS-NEW.ru.md)

## 0.99.115 — not released yet / ещё не выпущена

- Kernel 6.16.4-r99:
  - hardware video decoding (MediaTek VCODEC with the stock `vpud`): H.264, HEVC, VP8, VP9, MPEG-2, MPEG-4, H.263 in GStreamer; faster frame copy for 1080p;
  - fast charging: USB PD 9 V / 3 A and the second charger Qualcomm SMB1351, with the stock current rules;
  - USB OTG after sleep (flash drives were not detected after the first sleep); unplugging a USB device no longer kills the USB host; USB audio (USB-C headsets);
  - the battery level no longer stays too low after a boot (checked against the bootloader's voltage reading);
  - the modem crash handler keeps the phone awake until the modem is back;
  - accelerometer and compass axes come from the device tree;
  - drivers for more USB devices over OTG: UAS, NTFS3, USB serial, USB Ethernet, Bluetooth and Wi-Fi dongles;
  - the SPI bus of the fingerprint reader (the reader itself is not done).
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

- Ядро 6.16.4-r99:
  - аппаратное декодирование видео (MediaTek VCODEC со стоковым `vpud`): H.264, HEVC, VP8, VP9, MPEG-2, MPEG-4, H.263 в GStreamer; быстрее копирование кадров 1080p;
  - быстрая зарядка: USB PD 9 В / 3 А и второй зарядник Qualcomm SMB1351, правила токов — стоковые;
  - USB OTG после сна (флешки не определялись после первого сна); отключение USB-устройства больше не роняет USB-хост; USB-звук (USB-C гарнитуры);
  - заряд батареи после загрузки больше не остаётся заниженным (сверка с напряжением, измеренным загрузчиком);
  - при сбое модема телефон не засыпает, пока модем не поднимется;
  - оси акселерометра и компаса — из дерева устройств;
  - драйверы для большего числа USB-устройств через OTG: UAS, NTFS3, USB-COM, USB-Ethernet, Bluetooth- и Wi-Fi-донглы;
  - шина SPI сканера отпечатков (сам сканер не сделан).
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
