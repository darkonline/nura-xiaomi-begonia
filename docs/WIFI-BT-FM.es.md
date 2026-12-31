# Wi-Fi, Bluetooth y radio FM en el MT6785 (begonia)

[English](WIFI-BT-FM.md) · [Русский](WIFI-BT-FM.ru.md) · Español · [Português (Brasil)](WIFI-BT-FM.pt-BR.md)

Este documento explica cómo funcionan el Wi-Fi, el Bluetooth y la radio FM en la beta y dónde está el código. Es para quien quiera llevar este trabajo a otro kernel, otra distribución u otro teléfono con MT6785.

## Resumen

| | Estado |
|---|---|
| Wi-Fi 2,4/5 GHz (802.11ac), cliente | ✅ |
| Punto de acceso | ✅ (sin cliente al mismo tiempo) |
| Wake-on-WLAN durante la suspensión | ✅ |
| Recuperación tras un fallo del chip | ✅ (~9 s, sin reiniciar) |
| Bluetooth (BR/EDR, LE), A2DP, AVRCP | ✅ |
| Voz de auriculares Bluetooth (HFP: CVSD, mSBC) | ✅ desde la 0.120.136 (no está en las imágenes de la 0.109.128) |
| Radio FM: sintonía, búsqueda de emisoras | ✅ |
| Sonido de la radio FM con PipeWire | ✅ desde la 0.125.144.1 (en la 0.109.128 se ralentiza y se convierte en ruido al cabo de un rato) |
| RDS: nombre de la emisora, RadioText, tipo de programa | ✅ desde la 0.125.144.1, en emisoras que emiten RDS (en la 0.109.128 el nombre no siempre llega) |

Todo funciona sobre el kernel **6.16.4** (mainline más parches), sin Android y sin los demonios cerrados de MediaTek. Solo el firmware del chip sigue cerrado: se carga en el propio chip y no se ejecuta en la CPU del teléfono.

## Cómo encaja todo

En el MT6785, Wi-Fi, Bluetooth, FM y GNSS forman un único bloque, **CONNSYS** (el chip combinado MT6631 más un subsistema en el SoC). En Android lo controlan drivers de MediaTek y demonios cerrados. No existe un driver mainline para él.

```
               espacio de usuario
 NetworkManager      BlueZ            Radio FM (Kirigami)
      │                │                    │
   nl80211        hci_vhci ◄── bt_bridge    fm_tool
      │                          │          │
 wlan_drv_gen4m      bt_drv (/dev/stpbt)  fmradio_drv (/dev/fm)
      │                          │          │
 wmt_chrdev_wifi ────────── wmt_drv (WMT: alimentación, parches, STP) ── wmt_tool launcher
      │                          │
   connadp                    btif_drv (canal tipo UART hacia CONNSYS)
                              kernel Linux
```

### Módulos del kernel (fuera del árbol, compilados junto con el paquete del kernel)

| Módulo | Origen | Función |
|---|---|---|
| `btif_drv` | BSP de MTK (`MTK_kernel_modules`) | Canal BTIF hacia CONNSYS |
| `connadp` | BSP de MTK | Adaptador de plataforma: relojes, EMI |
| `wmt_drv` | BSP de MTK | WMT: encendido de CONNSYS, descarga de parches ROM/RAM, el protocolo STP, reinicio del chip |
| `wmt_chrdev_wifi` | BSP de MTK | Enciende el Wi-Fi cuando lo pide el driver |
| `wlan_drv_gen4m_6785` | BSP de MTK (gen4m) | Driver de Wi-Fi, cfg80211/nl80211 |
| `bt_drv_6785` | BSP de MTK | `/dev/stpbt`: HCI sobre STP |
| `fmradio_drv` | BSP de MTK | `/dev/fm`: el sintonizador MT6631, RDS |
| `gps_drv` | BSP de MTK | `/dev/stpgps` (para GNSS) |

Los principales cambios al portar a 6.16:

- La alimentación de CONNSYS pasa por el **dominio de energía de mainline** (`pm_runtime`) en lugar de escribir directamente en los registros del SPM. Los bits de protección del bus se han comprobado con los de fábrica.
- **PMIC**: los modos LP y clkbuf son funciones vacías. No hay escrituras directas en el PMIC; el sistema de fábrica tampoco conmuta XO_WCN.
- BTIF ya no se cuelga cuando falta el dispositivo.
- gen4m:
  - nuestro propio `plat_priv.c` y una función vacía para WEXT;
  - corregido el desplazamiento del evento de inicio (RXD 16);
  - el firmware entra en modo WoW desde un notificador de PM;
  - la lista completa de AKM en modo AP (WPA2/WPA3, PSK-SHA256);
  - el rol AP se crea en `wlan0`;
  - sin bloqueo mutuo de rtnl al cambiar el dominio regulatorio.
- FM: el back end `CONNSYS_I2S` alimenta `Capture_2` en el driver de sonido del MT6785 (parche del kernel 0054); el registro de depuración se ajusta con el parámetro `dbg_level`.

### Árbol de dispositivos

Parches `0026`, `0027` y `0070` del paquete del kernel:

- memoria reservada para consys (4 MB) y wifi (6 MB);
- los nodos `btif`, `consys` y `wifi` del árbol de dispositivos de fábrica;
- el regulador VCN33_1 fijado a 3,3 V, como en el de fábrica;
- los pines del LNA del GPS.

### Espacio de usuario (sustitutos abiertos de los demonios de MediaTek)

- **`wmt_tool`** sustituye a los cerrados `wmt_loader` y `wmt_launcher`. El protocolo se reconstruyó a partir del código del kernel y desensamblando los binarios de fábrica. Envía ioctl a `/dev/wmtdetect` (id del chip → inicialización del hardware → inicialización de los módulos) y luego a `/dev/stpwmt`: el modo STP, `WMT_SOC.cfg` y las listas de parches ROM y MCU. El demonio responde a las peticiones `srh_patch` / `srh_rom_patch` del kernel.
- **`bt_bridge`** conecta `/dev/stpbt` con `/dev/vhci`, de modo que BlueZ ve un controlador HCI normal. Al arrancar, el puente fija la dirección desde la NVRAM y envía el comando de fábrica `0xFC7A` (tiempo de espera para dormir). Sin ese comando el Bluetooth impide que CONNSYS duerma. Desde la 0.120.136 el puente también transporta la voz de los auriculares: el MT6631 no envía SCO por HCI, intercambia la voz a través de la memoria de CONNSYS, que el kernel expone como el dispositivo de sonido «BTCVSD» (`hw:0,8`); mientras hay un enlace síncrono, el puente pasa la voz entre ese dispositivo y los paquetes SCO que espera BlueZ (CVSD y mSBC).
- **`fm_tool`** es la herramienta de sintonía, búsqueda y RDS sobre `/dev/fm`. Desde la 0.125.144.1 compone por sí misma el RadioText y el tipo de programa a partir de los grupos RDS en bruto. La aplicación Radio FM (`begonia-fm-radio`: Kirigami, paquete propio desde la 0.125.144.1, código en `fmapp/`) funciona sobre `fm_tool daemon`. El sonido pasa por PipeWire: una fuente ALSA de la captura de FM y un nodo `pw-loopback` llamado `begonia-fm`. Mantenga ese nombre en ASCII: con otros caracteres pw-loopback 1.6 pierde todas sus propiedades, y WirePlumber le conecta el micrófono.
- **servicios de systemd**:
  - `begonia-wmt` — los módulos y `wmt_tool launcher`;
  - `begonia-wifi` — la NVRAM y el encendido del Wi-Fi;
  - `begonia-bt`;
  - `begonia-regdom` — el dominio regulatorio del Wi-Fi según el país de la red móvil.

### Datos necesarios que no están en el código

| Archivo | Origen | En la versión publicada |
|---|---|---|
| `soc1_0_ram_{mcu,wifi,bt}_2a_1_hdr.bin`, `soc1_0_patch_mcu_2a_1_hdr.bin`, `WIFI_RAM_CODE_soc1_0_2a_1.bin`, `WMT_SOC.cfg`, `wifi.cfg` | partición `vendor` de MIUI (`/vendor/firmware`) | en el paquete `begonia-support-firmware` |
| `mt6631_fm_v1_patch.bin`, `mt6631_fm_v1_coeff.bin`, `fm_cust.cfg` | `vendor` de MIUI | en el paquete `begonia-support-firmware` |
| NVRAM `WIFI` (calibración, MAC), `BT_Addr` | la partición `nvdata` de **su** teléfono | **no**: se copian en el primer arranque (`begonia-import`) |

`wifi.cfg` tiene dos líneas adicionales: `Wow 1` (Wake-on-WLAN) y `RegP2pMode 0` (punto de acceso en `wlan0`).

## Código fuente

- Módulos y herramientas:
  - [`sources/extmod`](../sources/extmod) — el archivo del que el paquete del kernel compila sus módulos;
  - [`sources/begonia-wifi`](../sources/begonia-wifi) — `wmt_tool`, `bt_bridge`, `fm_tool`, los servicios y la aplicación de FM (`fmapp/`, compilada por [`sources/packages/begonia-fm-radio`](../sources/packages/begonia-fm-radio)).
- Parches del kernel: [`sources/kernel`](../sources/kernel).
- El código del BSP del que partió el port:
  - [MiCode/MTK_kernel_modules](https://github.com/MiCode/MTK_kernel_modules) (rama `bsp-warhol-w-oss`);
  - [MiCode/MTK_kernel_device_modules](https://github.com/MiCode/MTK_kernel_device_modules);
  - el [kernel publicado de Xiaomi para begonia](https://github.com/MiCode/Xiaomi_Kernel_OpenSource) (Android 11).

## Portar a otro teléfono con MT6785

Lo más probable es que necesite:

1. los nodos `consys`/`btif`/`wifi` del árbol de dispositivos y las reservas de memoria del árbol de dispositivos de fábrica de su teléfono;
2. el firmware de su partición `vendor`;
3. los archivos de NVRAM `WIFI` y `BT_Addr` de su `nvdata`.

Los módulos y las herramientas son comunes al MT6785.
