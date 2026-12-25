# Аппаратное декодирование видео MT6785 (begonia)

Сток (Android 11, ядро 4.14): V4L2 M2M `mtk-vcodec` + `mtk-vcu` (`/dev/vcu`) + закрытый 32-бит
демон `vpud` (vendor `/bin/vpud`), который сам программирует VDEC через GCE (CMDQ) и
выделяет рабочую память через ION с расширениями MTK.

## Исходники (stock/)
- ветка begonia-r-oss: mtk-vcu, mtk-vcodec (+ mt6785/ PM, прерывания, DVFS), ION MTK
  (`drivers/staging/android/ion/mtk/ion_drv.h` — ABI `ION_CMD_MULTIMEDIA`/`ION_MM_GET_IOVA` и т. д.);
- **в begonia-r-oss нет** `mtk_vcodec_mem.[ch]`, `uapi/linux/mtk_vcu_controls.h`, `mtk-videobuf` —
  взяты из biloba-r-oss (mtk_vcu.c там отличается двумя мелочами — совместимы).

## Стоковый DT (~/src/stock-dt/stock-base-0.dts)
- `vcu@16000000` (`mediatek-vcu`): reg 0x16000000/0x40000, 0x17020000/0x10000, 0x19002000/0x1000;
  GCE-потоки 0x10, 0x11; события GCE vdec 0x1a0–0x1ab, venc 0x121/0x122/0x124/0x125.
- `vdec_gcon@16000000`: прерывание SPI 0x149, larb2; такты VDE/VEN/SMI/GALS.
- У нас уже есть: GCE `mailbox@10228000` (mt6779-совместимый), larb2, домен VDEC, IOMMU.

## vpud
- Зависимости (vpud-closure.txt, `closure.py`): 28 библиотек из vendor/system бэкапа, всё есть.
  Кодеки (`libh264dec_sa.ca7.so` и др.) грузятся через dlopen — их зависимости
  (libpowerhalwrap_vendor → HIDL, libthha, libh264dec_customize) добрать отдельно.
- ION: `ion_alloc`, `ion_import`, `ion_share`, `ion_mmap`, `ion_custom_ioctl`
  (libvcodec_utility, libvpud_vcodec) → нужен свой `/dev/ion` со старым ABI ION 4.14 + custom MTK.

## План
1. Ядро: перенос mtk_vcu (стоковый использует downstream cmdq: cmdq-sec.h, cmdq_pkt_flush_threaded,
   cmdq_pkt_poll_timeout, smi_public.h — переписать на mainline API cmdq) и mtk-vcodec (декодер).
2. Модуль `/dev/ion` (эмуляция): выделение через dma_alloc на устройстве с IOMMU vdec (larb2),
   IOVA для ION_MM_GET_IOVA, mmap, dma-buf fd для share/import, cache sync.
3. DT: vcu/vdec, события GCE, larb2.
4. chroot с bionic для vpud (как ~/src/begonia-gps/make-root.sh).
5. Проверка: `v4l2-ctl --list-formats`, GStreamer `v4l2h264dec`, ffmpeg `h264_v4l2m2m`.
   Выходной формат — от vpud (вероятно MTK MM21/MT21 блочный) → преобразование в GStreamer.

## Перенос mtk_vcu на 6.16 (23.12.2026, первая проба сборки)
Ошибки (заглушки: aee.h, cmdq-sec.h, mm/dma.h, smi_public.h в port/vcu/compat):
- GCE: downstream API (`cmdq_pkt_write(pkt, base, PA, data, mask)`, `cmdq_pkt_read_addr`,
  `cmdq_pkt_poll_timeout`, `cmdq_pkt_flush_threaded`, `err_cb`, `cmdq_register_device`,
  `cmdq_dev_get_event`) → mainline: `cmdq_pkt_write_s_mask_value` с SPR старших бит адреса,
  `cmdq_pkt_read_s`, `cmdq_pkt_poll_addr` (без тайм-аута), `cmdq_pkt_mem_move`,
  `cmdq_pkt_wfe(pkt, ev, true)`, отправка `mbox_send_message` + `rx_callback`, события — из DT.
- `compat_alloc_user_space` (убран) — переписать compat-ioctl (vpud 32-битный — нужен!).
- `class_create(name)`, `probe_kernel_address` → `get_kernel_nofault`, трассировка сигналов,
  `remove()` → void.

## Состояние на 23.12.2026 ~01:50 (остановлено: ПК выключается)
- Ядро (`~/src/linux-6.16.4-r0`, ветка `vcodec` от r78): узлы DT `vcu@16000000` и `video-codec@16020000`.
- Модули (`port/build.sh`): `v4l2-mem2mem.ko` (в r78 нет `CONFIG_V4L2_MEM2MEM_DEV` — включить в конфиге пакета),
  `mtk_vcu.ko`, `mtk-vcodec-dec.ko`, `begonia_ion.ko` (эмуляция `/dev/ion`, старый ABI ION + MTK custom).
- vpud в chroot (`make-vpud-root.sh`, `vpud-test.sh`; DT model подменяется на "MT6785"): стартует, версия 0.2.14,
  `/dev/video1` (mtk-vcodec-dec) отдаёт форматы, init декодера через ION проходит.
- Не работает: на DEC_START vpud пишет «get_ringbuf input handle NULL»: входной буфер (bs_fd) до vpud не доходит,
  ION_IOC_IMPORT не вызывается. Отладочный pr_info в `vcu_process_fd_reqs` добавлен, но ещё не проверен.
- Найдено: стоковый `mtk_vcu_remove` освобождал vcu и потом его использовал — исправлено.
  После той выгрузки ядро было «грязным» → ffmpeg завис в D-состоянии в `fops_vcodec_open`, телефон ушёл в перезагрузку.
- Recovery = пробный образ (ядро r78 + DTB с vcu/vdec, panic=5; sha 62204f87…). Boot = r78.
  **Вернуть recovery на r78**: `head -c 24748032 ~/src/r78-artifacts/boot-partition-r78.bin` → `/var/tmp/flash-recovery.sh`.

## Состояние на 23.12.2026 ~12:10 — декодирование работает
Проверено на recovery = ядро r78 + DTB с vcu/vdec и subsys-тактом VDEC (образ `vdec-test2`, sha256 dfe9ed9f…):
- `vdec_test` (`tools/vdec_test.c`): H.264 640×360 и 1080p, HEVC 1080p — побитово = программный декодер ffmpeg.
- GStreamer 1.28 `v4l2h264dec`/`v4l2h265dec` (+ `videoconvert`): 360p (90 кадров) и 1080p (300 кадров, оба кодека)
  побитово = ffmpeg; 1080p 300 кадров за 2,3 с (H.264) / 2,7 с (HEVC), ЦП ≈ 2,2 с.
- 10/10 перезапусков vpud подряд и 3/3 «свежих» загрузок модулей.

Найденные причины (по порядку):
1. ABI с vpud: `DEC_MAX_FB_NUM/DEC_MAX_BS_NUM = 64` (VIDEO_MAX_FRAME uapi MTK 4.14; в mainline 32) — «get_ringbuf input handle NULL».
2. MMAP-буферы без dmabuf → экспорт `mtk_vdec_plane_dbuf()`; `reserved2 == 0` = нет general buffer.
3. Захват: только MM21 (`all_formats=0`), `SET_PARAM_FB_NUM_PLANES` при init; vpud пишет цветность сразу за Y
   в плоскость 0 → плоскость 0 увеличена, цветность копируется в плоскость 1 (`mtk_vdec_mm21_split`).
4. Имена H265↔HEVC, шаг framesizes = 1, флаг COMPRESSED в enum_fmt был перевёрнут.
5. GStreamer: флаги буфера (TIMESTAMP_COPY 0x4000) уходили в vpud как его флаги → «unsupported»: маска в `vdec_common_if.c`.
   `field = NONE` у захвата, crop: `GET_PARAM_CROP_INFO` заполняет `struct v4l2_crop`, а не rect (портил стек) —
   G_SELECTION теперь 640×360.
6. **Сбой «через раз»** (vpud: «Fail to Fetch Barrel shifter»): после сеанса декодирования выключение домена VDEC
   не дожидалось подтверждения защиты шины (infra `PROTECTEN_MM` бит 1) — такт larb2 уже снят; mainline оставлял
   запрос защиты и домен включённым, следующий vpud работал с отрезанной шиной. Исправлено в DT: subsys-такт
   `vdec_larb1` в домене VDEC (коммит ядра `2650e7585`, как 0055 для MM/ISP/VENC).
   Попутно: `dma_set_max_seg_size(UINT_MAX)` (буферы ION отображались в IOMMU кусками по 64 КБ с дырами),
   `unregister_pm_notifier` в remove() VCU и декодера (иначе после rmmod порча цепочки PM → oops/зависание перезагрузки).
- Диагностика: `begonia_ion dbg=1` — IOVA и число сегментов при импорте.

Дальше: пакет ядра с DT (vcu, vdec, такт) + модули в extmod, служба vpud, плеер; копирование цветности MM21 ускорить.
