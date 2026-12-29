# Changelog / Изменения

Newest first. **Sources** — a tag with the sources only; the betas also have images. The changes since the last beta grouped by level: [What’s new](docs/WHATS-NEW.md).

Новые сверху. **Исходники** — тег только с исходниками; у бет есть и образы. Изменения после последней беты по уровням: [Что нового](docs/WHATS-NEW.ru.md).

## 0.125.144 — sources / исходники (2026-12-29)

- Kernel 6.16.4-r125: compass — the AK09918 magnetometer reads the field at its fixed 0.15 µT per unit; it has no fuse ROM, and the values read there made the field 1.5 times too strong.
- Compass (iio-sensor-proxy r54): the self-calibration works — a fit is checked against the Earth's field in µT, the fastest flips and the points taken next to a magnet are left out, and the result is kept under the device-tree node (it was lost when the I2C bus numbers changed). Checked against an iPhone: within about 5° in all four directions after 1–2 minutes of turning the phone every way (screen down too) with the Compass open. The heading is magnetic north; an iPhone set to true north differs by the local declination.
- Known issues: FM radio — the new audio path of the FM app (since 0.120.136) is not finished: in the last test there was no sound; in 0.109.128 the sound slowed down and turned into noise after a while.

---

- Ядро 6.16.4-r125: компас — магнитометр AK09918 читает поле со своей постоянной чувствительностью 0,15 мкТл на единицу; fuse ROM у него нет, и прочитанные оттуда значения завышали поле в 1,5 раза.
- Компас (iio-sensor-proxy r54): автокалибровка работает — подгонка проверяется по земному полю в мкТл, самые быстрые перевороты и точки рядом с магнитом отбрасываются, результат хранится по узлу дерева устройств (терялся при смене номеров шин I2C). Сверено с iPhone: в пределах ~5° во всех четырёх направлениях после 1–2 минут вращения телефона во все стороны (и экраном вниз) при открытом «Компасе». Курс — по магнитному северу; iPhone с «истинным севером» отличается на местное склонение.
- Известные проблемы: FM-радио — новый путь звука программы FM (с 0.120.136) не доделан: в последней проверке звука не было; в 0.109.128 звук через некоторое время замедлялся и переходил в шум.

## 0.124.143 — sources / исходники (2026-12-29)

- Kernel 6.16.4-r124: cameras — with the second capture block on (module option `mtk_camsv_mt6785 camsv1=1`) libcamera sees all five cameras; the depth camera's link to the second block started enabled, so it listed four. The portrait mode enables that link only while it runs.
- COSMIC Camera r15: a Portrait button for the portrait mode below (shown only when its tools and the calibration are installed); a tap on a camera without autofocus no longer floods the journal with “Control 0x00000025 not found”.
- Portrait mode (`sources/begonia-camera`, not in the image): background blur by the depth camera. The depth camera streams on the second capture block next to the main one; for each photo the frame taken at the same moment (within 25 ms) is matched with OpenCV and a `_portrait.jpg` is written next to the photo (EXIF kept), 4–9 s later. The subject is a tap, else the largest face, else the centre; the in-focus zone covers the face from the nose to the ears. Needs a one-time stereo calibration of your phone (a ChArUco board on a PC monitor; tools in `stereo/`).

---

- Ядро 6.16.4-r124: камеры — со вторым блоком захвата (параметр модуля `mtk_camsv_mt6785 camsv1=1`) libcamera видит все пять камер; связь камеры глубины со вторым блоком создавалась включённой, и камер было видно четыре. Режим «Портрет» включает её только на время своей работы.
- COSMIC Camera r15: кнопка «Портрет» для режима ниже (видна, только если поставлены его инструменты и калибровка); касание на камере без автофокуса больше не засыпает журнал ошибкой «Control 0x00000025 not found».
- Режим «Портрет» (`sources/begonia-camera`, не в образе): размытие фона по камере глубины. Камера глубины снимает на втором блоке захвата рядом с основной; к каждому снимку берётся её кадр того же момента (в пределах 25 мс), OpenCV считает по паре глубину, и рядом со снимком появляется `_portrait.jpg` (EXIF сохраняется) через 4–9 с. Сюжет — касание, иначе самое крупное лицо, иначе центр; зона резкости охватывает лицо от носа до ушей. Нужна однократная стереокалибровка вашего телефона (доска ChArUco на мониторе ПК; инструменты в `stereo/`).

## 0.123.142 — sources / исходники (2026-12-29)

- Kernel 6.16.4-r123: main camera (S5KGW1) — the full 64 MP mode (9280×6944, 15 fps) behind the module option `s5kgw1 modes_64m=1`; the capture block takes 4 pixels per clock for it (the other cameras as before); apps cannot use it yet.
- NPU tools (`sources/begonia-vpu/npu`, not in the image): neural networks on the VPU with MediaTek's own NeuroPilot libraries, which the tools take from a backup of your phone — a TensorFlow Lite model runner (8-bit models through the stock Neuron delegate), checks against the CPU, a demo that names what is in each new photo, and the `begonia-npu` launcher. MobileNet v1: ≈ 16 ms on the VPU with the same result as on the CPU.

---

- Ядро 6.16.4-r123: основная камера (S5KGW1) — полный режим 64 Мп (9280×6944, 15 к/с) за параметром модуля `s5kgw1 modes_64m=1`; блок захвата берёт для него 4 пикселя за такт (остальные камеры — как раньше); программы его пока не используют.
- Инструменты NPU (`sources/begonia-vpu/npu`, не в образе): нейросети на VPU с родными библиотеками NeuroPilot MediaTek, которые инструменты берут из бэкапа вашего телефона, — запуск моделей TensorFlow Lite (8-битные модели через стоковый делегат Neuron), проверки против процессора, показ, который называет, что на каждом новом фото, и программа запуска `begonia-npu`. MobileNet v1: ≈ 16 мс на VPU с тем же результатом, что на процессоре.

## 0.122.140 — sources / исходники (2026-12-29)

- Kernel 6.16.4-r122: AI processor (VPU) — the driver now serves MediaTek's stock NeuroPilot runtime: persistent buffer mappings and the runtime's own requests, on both VPU cores at once (the tools that use it came in 0.123.142).

---

- Ядро 6.16.4-r122: нейропроцессор (VPU) — драйвер теперь обслуживает стоковую среду NeuroPilot MediaTek: постоянные отображения буферов и собственные запросы среды, на обоих ядрах VPU сразу (инструменты для неё — в 0.123.142).

## 0.121.140 — sources / исходники (2026-12-29)

- Kernel 6.16.4-r121:
  - display: the touch firmware and the panel setup follow the panel the bootloader reports, so the CSOT and Tianma variants use the same image (the Tianma setup comes from the mt6785-mainline tree by Dinolek; not tested on a Tianma phone);
  - battery: on discharge the shown level falls at the rate of the measured charge (it could fall up to twice as fast).
- firmware-xiaomi-begonia (Dinolek's package from mt6785-mainline): the touchscreen firmware of both panel variants.
- COSMIC Camera r13: the live-photo buffer stops while the screen is locked (it kept the microphone open, so the phone did not sleep).

---

- Ядро 6.16.4-r121:
  - экран: прошивка тача и настройка панели выбираются по панели, о которой сообщает загрузчик, — варианты с CSOT и Tianma работают с одним образом (настройка Tianma — из дерева mt6785-mainline, автор Dinolek; на телефоне с Tianma не проверено);
  - батарея: при разряде показ падает со скоростью измеренного заряда (мог падать до двух раз быстрее).
- firmware-xiaomi-begonia (пакет Dinolek из mt6785-mainline): прошивки тачскрина обоих вариантов панели.
- COSMIC Camera r13: буфер «живого фото» останавливается, пока экран заблокирован (он держал микрофон, и телефон не засыпал).

## 0.120.136 — sources / исходники (2026-12-28)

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

---

- Ядро 6.16.4-r120:
  - голос Bluetooth-гарнитур (HFP): звуковое устройство «BTCVSD» для голоса через память чипа связи; вместе с новым `bt_bridge` CVSD и mSBC работают в обе стороны (проверено на слух с Bluetooth-гарнитурой);
  - термозащита после сна: датчики температуры заново настраиваются при выходе из сна — раньше после первого глубокого сна они переставали читаться, и троттлинг с аварийным выключением работали только до него (так и в 0.109.128);
  - батарея: после просадки напряжения под большой нагрузкой показ возвращается к измеренному заряду (раньше мог упасть до 0 % и остаться так до зарядки);
  - низкий заряд: ниже 3,25 В замедляется процессор, ниже 3,1 В — видеоядро, выше 3,4 В ограничение снимается — как в стоке;
  - Wi-Fi: поиск Wi-Fi Direct больше не обрывает подключение Wi-Fi;
  - видеодекодер: по умолчанию обычный NV12 — верно декодирует и ffmpeg (`h264_v4l2m2m` и др.), а не только GStreamer; Xvid в MP4/AVI декодируется как MPEG-4; поток, который кончается сразу после заголовка (короткий `.m4v`), теперь завершается, а не зависает;
  - сверхширокая камера (OV8856): полные 3264×2448 при 30 к/с — снимки 8 Мп (было 1632×1224);
  - модем: ещё три канала мультиплексора модема доступны как `wwan0at3`–`wwan0at5` (для диагностики);
  - тише журнал ядра: рутинные сообщения драйверов Wi-Fi, Bluetooth, GPS, модема и видео — на уровне отладки; защёлки сторожевого таймера контроллера сна пишутся в журнал при загрузке (чтобы найти редкое зависание во сне).
- Камеры (libcamera r66): стоковая настройка цвета и затенения для сверхширокой, фронтальной, макро и камеры глубины; автофокус по выбранной области; шумоподавление и резкость на видеоядре, сильнее при большом усилении; снимки больше не бывают зелёными (баланс белого применяется и к кадрам без статистики); затенение без цветного оттенка.
- COSMIC Camera r12: уровень горизонта, фокус касанием (у камер с мотором фокуса), экспозиция свайпом вверх-вниз (±2 EV), чёрно-жёлтое оформление, без отдельной кнопки «Макро» (автомакро осталось); основная снимает 16 Мп из своего упакованного RAW MediaTek с обработкой на видеоядре (Vulkan) (в 0.109.128 она шла одним потоком 2048×1536 со снимками 3 Мп).
- Программа FM: новый путь звука — свой источник PipeWire, пока играет, программа сама соединяет его с выходом; поиск идёт без звука (звук в наушниках мешает приёму: их провод — антенна); названия станций из прокручиваемого текста RDS. Не доделано — см. известные проблемы 0.125.144.

## 0.109.128 — third beta / третья бета (2026-12-26)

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

---

- Ядро 6.16.4-r109:
  - основная камера (Samsung S5KGW1): 10 бит на пиксель в упакованном формате MediaTek, как в стоке (распаковка на видеоядре); режим 16 Мп (4640×3472, 30 к/с) рядом с 4 Мп — видоискатель идёт в 4 Мп, снимок или RAW — в 16 Мп; параметр модуля `s5kgw1 modes_16m=0` оставляет только 4 Мп;
  - камеры: кэшируемые буферы захвата и шаг строки, кратный 64 байтам, — статистика 3А основной камеры в 10 раз дешевле для процессора, видеоядро берёт кадры без копирования; шторм ошибок захвата больше не заваливает систему (прерывания блока глушатся);
  - нейропроцессор (VPU): драйвер `mt6785_vpu` в пакете ядра — питание по запросу, стоковая прошивка (её загружает загрузчик) запускается на обоих ядрах, `/dev/vpu` для группы video; пробный алгоритм считает верно; программ, которые им пользуются, пока нет;
  - USB Wi-Fi-донглы на чипах Ralink (RT2500/RT73/RT2800 USB, например RT5370) и Atheros (ath9k_htc, carl9170); прошивки — в пакетах Alpine `linux-firmware-other`, `-ath9k_htc`, `-rtlwifi`, `-rtw88` (в образ не входят).
- Камеры (libcamera): стоковые цветовые матрицы, баланс белого и таблицы затенения объектива основной камеры; автофокус вдвое быстрее (статистика каждый второй кадр, сначала перенаводка вокруг текущего положения); статистика по видимой части кадра; видоискатель и видео начинают с наименьшего режима не меньше 1080p.
- COSMIC Camera: поток RAW запрашивается в размере снимка — снимки основной камеры 16 Мп (проверено через libcamera; снимок из программы ещё не проверен).
- Программа «ИК-пульт»: пульт для телевизора и других устройств через ИК-передатчик; пульты — файлы TOML в формате ir-keytable (свои — в `~/.local/share/begonia-ir-remote/remotes`). Встроены: телевизор LG (проверено на LG NANO896PC) и Toshiba CT-90405.
- Плитка быстрых настроек «Автояркость»: включает и выключает автоматическую яркость KWin (страница настроек экрана не помещается на экран телефона, включить было нечем). Ползунок яркости запоминает удобный уровень для текущего освещения.
- Экран блокировки: после одной разблокировки кнопкой PIN проверяется сразу после последней цифры — без «Далее» (запоминается только длина PIN, сам PIN — никогда).
- Discover: предупреждение «нет интернета» закрывается само, когда сеть появилась.
- Проверено: Bluetooth-донгл USB (CSR8510) работает через OTG как второй адаптер.
- Известные проблемы: при очень большой нагрузке (около 2,5 А, например две программы камеры сразу) уровень заряда может за несколько минут упасть до 0 % при наполовину заряженной батарее: стоковое правило низкого напряжения уводит показ вниз, а растёт он потом только при зарядке; после перезагрузки уровень верный (исправлено в 0.120.136). Компас может сильно ошибаться (до 150°) — автокалибровка отвергает измерения (исправлено в 0.125.144). Термозащита работает только до первого глубокого сна (исправлено в 0.120.136).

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
