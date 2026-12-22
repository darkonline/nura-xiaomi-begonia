# M2: протокол wmt_loader / wmt_launcher (разобрано 12.12.2026, по исходникам)

## /dev/wmtdetect (wmt_loader), magic WMT_DETECT_IOC_MAGIC, аргумент int
3 GET_SOC_CHIP_ID -> wmt_plat_get_soc_chipid(); 1 SET_CHIP_ID(id); 10 CONNSYS_SOC_HW_INIT;
4 DO_MODULE_INIT -> mtk_wcn_common_drv_init() = WMT_init() (создаёт /dev/stpwmt, регистрирует
platform driver consys: mtk_wmt_probe — EMI из memory-region, очистка EMI, CONSYS_EMI_MAPPING).
Ожидаемый порядок: 3 -> 1 -> 10 -> 4. (MTK_WCN_REMOVE_KO в wmt_detect.h — проверить значение.)

## /dev/stpwmt (wmt_launcher), WMT_IOC_MAGIC (wmt_dev.c:101-130)
- 5 SET_STP_MODE: arg = STP_BTIF_FULL(0x3) | (WMT_FM_COMM(2) << 4) = 0x23 (биты 0-3 режим, 4-7 FM).
- 21 WMT_CFG_NAME: "WMT_SOC.cfg" (request_firmware).
- 23 TELL_CHIPID: 0x6785.
- 14 SET_PATCH_NUM(n), 15 SET_PATCH_INFO {dowloadSeq 1..n, addRess[4], patchName} — WMT_PATCH_INFO
  в core/include/wmt_lib.h:~165.
- 31 SET_ROM_PATCH_INFO struct wmt_rom_patch_info {u32 type; u8 addRess[4]; u8 patchName[256]};
  type: BT=0 FM=1 GPS=2 WIFI=3 WMT=4. Файлы: soc1_0_ram_{bt,wifi,mcu}_2a_1_hdr.bin
  (адрес — u4PatchAddr из заголовка +0x18, little endian), patch_mcu -> SET_PATCH_INFO.
- Цикл демона: poll/read() даёт строку-команду ядра: "srh_patch", "srh_rom_patch",
  "update_patch_version", ("open_stp"/"close_stp" только для UART). Ответ — write("ok")
  (иначе -1). Таймаут ядра 6 с. На srh_* демон должен успеть вызвать ioctl 14/15/31.
- Затем включение: FUNC_ONOFF_CTRL (6) работает только при WMT_DBG_SUPPORT; штатно — через
  wmt_chrdev_wifi (echo 1 > /dev/wmtWifi) из адаптера gen4m (M3).
- MT6785 options: platform/mt6785.c:1633 (OPT_NORMAL_PATCH_DWN_3 — адрес патча 4 байта из INFO).
