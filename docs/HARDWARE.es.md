# Estado del hardware — 0.129.148

[English](HARDWARE.md) · [Русский](HARDWARE.ru.md) · Español · [Português (Brasil)](HARDWARE.pt-BR.md)

Leyenda: ✅ funciona · 🟡 funciona en parte · ❌ no funciona o no está hecho · ⏳ sin probar. Estado de la última versión, 0.129.148. «Desde la 0.120.136» y similares marcan lo que cambió después de la beta 0.109.128; los cambios de cada versión están en el [registro de cambios](../CHANGELOG.es.md).

Todo lo que sigue se probó en un solo teléfono: un Redmi Note 8 Pro (begonia), variante global/rusa, con MIUI 12.5 (Android 11) antes de la instalación. Otras unidades pueden diferir. Informe en Issues, por favor.

## Básico

| Dispositivo | Estado | Detalles |
|---|---|---|
| Pantalla, retroiluminación, táctil — panel CSOT (DSI), retroiluminación TI LM36274, táctil Novatek NT36672A | ✅ | Panel CSOT. Desde la 0.121.140 el firmware del táctil y la configuración del panel siguen al panel que indica el cargador de arranque, así que la variante Tianma usa la misma imagen (táctil y pantalla comprobados en un teléfono con Tianma por un tester del port de Cheip OS). Otros paneles no se han probado |
| GPU — ARM Mali-G76 MC4 | ✅ | Panfrost. Frecuencia limitada a 806 MHz, como en el sistema de fábrica para el G90T |
| Botones (teclas del PMIC MT6359, teclado MT6779), motor de vibración | ✅ | |
| CPU MediaTek Helio G90T (MT6785T): 2× Cortex-A76 + 6× Cortex-A55 — escalado de frecuencia, reposo | ✅ | 8 núcleos, la frecuencia sigue a la carga; reposo de núcleos (cpu-off) |
| Protección térmica — LVTS (MT6785) | ✅ | 8 sensores, limitación desde 75 °C, como en el de fábrica. 20 min de carga completa en 8 núcleos mientras carga: núcleos a 76–78 °C, batería como mucho a 41 °C. Problema conocido en la 0.109.128: tras la primera suspensión profunda los sensores dejan de leerse, así que la limitación y el apagado de emergencia solo funcionan hasta entonces — corregido en la 0.120.136 |
| Nivel de batería — indicador de carga MT6359P | ✅ | Porcentaje, tensión, temperatura. Perfil de batería de fábrica. Problema conocido en la 0.109.128: con una carga muy alta (unos 2,5 A) el nivel mostrado podía caer al 0 % en minutos con la batería a medias — corregido en la 0.120.136 (el nivel vuelve a la carga medida). Desde la 0.120.136: por debajo de 3,25 V se ralentiza la CPU y por debajo de 3,1 V la GPU, como en el de fábrica. Desde la 0.121.140: al descargarse, el nivel baja al ritmo real (podía bajar hasta el doble de rápido) Desde la 0.129.148: con carga, hacia el 20 %, el nivel ya no baja al 1 % hasta apagar el teléfono (una comprobación de tensión baja leía la tensión diez veces menor; solo un cargador lo detenía). |
| Carga — MediaTek MT6360 (cargador, Type-C/PD) | ✅ | Corrientes del árbol de dispositivos de fábrica: puerto del PC 0,5 A; cargador de pared/PD hasta 2 A de entrada, 1,8 A de carga |
| └ Carga rápida de 18 W | ✅ | USB PD 9 V / 3 A: el contrato y el segundo cargador (Qualcomm SMB1351) funcionan, con las reglas de corriente de fábrica; el segundo cargador se detiene como en el de fábrica (cuando la corriente del cargador principal cae a 0,75 A; por encima del 80 % solo el principal). Medido en la 0.126.145 con un cargador PD de 45 W: desde el 29 % la batería toma 3,3 A a 4,33 V ≈ 14,5 W (alrededor de un 1 % por minuto), ≈ 16 W del cargador (estimación). PE+ (cargadores MediaTek Pump Express) no está hecho. PD al arrancar: desde la 0.126.145 acuerda 9 V (antes el teléfono a veces se quedaba en 5 V) |
| └ Tensión de fin de carga | ✅ | 4,33 V — el escalón más bajo de la regla de fábrica (el sistema de fábrica la baja de 4,39 a 4,33 V a medida que la batería se desgasta; no se conocen los ciclos de una batería usada, así que se usa el escalón más suave). Más alta solo con una compilación propia |
| Pantalla de carga con el teléfono apagado | ✅ | Como en el de fábrica: porcentaje y animación. Mantenga el botón de encendido 2 s para arrancar; al desconectar el cargador se apaga |
| Suspensión | ✅ | Suspensión profunda ≈ 13–16 mA con Wi-Fi, Bluetooth y módem activos. Suspensión automática 20 s después de apagarse la pantalla |
| └ Despertar por red | ✅ | Wake-on-WLAN por Wi-Fi: las conexiones entrantes despiertan el teléfono |
| └ Alarma desde la suspensión | ✅ | KClock despierta el teléfono |
| Apagado, reinicio | ✅ | Incluidos `reboot bootloader` y `reboot recovery`. Desde la 0.127.146 el apagado sigue al kernel del fabricante: con el cargador conectado el teléfono vuelve a la pantalla de carga |
| Reloj de tiempo real — RTC del MT6359P | ✅ | |
| Registros de fallos (pstore) | ✅ | Tras un fallo: `/var/lib/pstore-archive/` |

## Conectividad

| Dispositivo | Estado | Detalles |
|---|---|---|
| Wi-Fi 2,4/5 GHz — MediaTek MT6631 (CONNSYS) | ✅ | Conexión, ahorro de energía, recuperación tras un fallo del chip. Detalles: [Wi-Fi, Bluetooth, FM](WIFI-BT-FM.es.md) |
| └ Punto de acceso | ✅ | El punto de acceso estándar de Plasma/NetworkManager. Mientras está activo no hay Wi-Fi como cliente |
| Bluetooth — MediaTek MT6631 | ✅ | Búsqueda, emparejamiento, auriculares A2DP, AVRCP, ratón |
| └ Micrófono de auriculares y llamadas (HFP) | ✅ desde la 0.120.136 | En este chip la voz de Bluetooth pasa por la memoria del chip de conectividad, no por HCI (BT-CVSD de MediaTek): el kernel obtiene un dispositivo de sonido «BTCVSD» y `bt_bridge` pasa la voz entre él y BlueZ. CVSD y mSBC, en los dos sentidos, comprobado de oído |
| └ Teclado | ⏳ | No hay dispositivo para probar |
| Radio FM — MediaTek MT6631 | ✅ desde la 0.125.144.1 | Aplicación «Radio FM» (con Kirigami desde la 0.125.144.1): sintonía, búsqueda de emisoras, emisoras encontradas y guardadas; el cable de los auriculares es la antena. En la 0.109.128 el sonido con PipeWire se ralentiza y se convierte en ruido al cabo de un rato; desde la 0.125.144.1 la aplicación reproduce a través de su propia fuente de PipeWire (comprobado de oído) |
| └ RDS | ✅ | El nombre de la emisora llega cuando la emisora emite RDS (conecte unos auriculares: son la antena); desde la 0.125.144.1 también el RadioText (la pista actual) y el tipo de programa. Muchas emisoras no envían RDS |
| NFC — NXP (NCI, driver nxp-nci-i2c) | ✅ | Aplicación «NFC»: tipo de tarjeta y UID, lectura y escritura de etiquetas NDEF |
| └ Pagos sin contacto | ❌ | Imposible: necesitan claves cerradas en el TEE |
| GPS / GLONASS / Galileo / BeiDou — MediaTek MT6631 (GNSS) | ✅ | A través de GeoClue (mapas, tiempo). Necesita cielo abierto |
| Emisor de infrarrojos — LED IR controlado por PWM | ✅ | La aplicación «Mando IR» (televisor LG probado en un LG NANO896PC, Toshiba CT-90405 incluido; sus propios mandos como archivos TOML de ir-keytable) e `ir-ctl` en `/dev/lirc0` |
| USB: red, MTP, carga — controlador MediaTek MTU3, Type-C del MT6360 | ✅ | Red USB con el PC (172.16.42.1) por defecto. Los archivos (MTP) son un modo USB aparte, vea [INSTALL](INSTALL.es.md#primer-inicio-de-sesión); la tarjeta SD aparece allí como un segundo almacenamiento |
| └ OTG: memoria USB | ✅ | A través de un adaptador USB-C → USB-A. El teléfono no entra en suspensión mientras hay un dispositivo conectado |
| └ OTG: auriculares USB-C | ✅ | Audio, micrófono, botones de volumen y de reproducción/pausa. El sonido pasa a ellos al conectarlos |
| └ OTG: teclado, ratón | ✅ | |
| └ OTG: adaptador Bluetooth | ✅ | Probado con un CSR8510: un segundo adaptador junto al integrado |
| └ OTG: adaptadores Wi-Fi | ✅ | Probado con un TP-Link con Ralink RT5370: un segundo Wi-Fi en NetworkManager junto al integrado, 2,4 GHz, unos 30 Mbit/s de bajada y 19 de subida. Los drivers para chips USB de Realtek, MediaTek, Ralink y Atheros (ath9k_htc, carl9170) están en el kernel. El firmware no está en la imagen: `sudo apk add linux-firmware-other linux-firmware-rtlwifi linux-firmware-rtw88 linux-firmware-ath9k_htc` |
| └ OTG: Ethernet USB, adaptadores serie USB, discos NTFS, SSD USB rápidos (UAS) | ⏳ | Los drivers están en el kernel, sin probar con dispositivos |
| Tarjeta SD — MediaTek MSDC | ✅ | |

## Módem

| Función | Estado | Detalles |
|---|---|---|
| Módem del MT6785 (LTE Cat.12 integrado, CCCI): SIM, registro en 2G/3G/4G | ✅ | ModemManager; selección del modo de red en Ajustes |
| SMS entrantes | ✅ | |
| Datos móviles | 🟡 | La ruta de datos funciona en los dos sentidos. El acceso completo a internet no se ha probado: nuestra SIM está en roaming. El APN de LTE se configura solo a partir de la SIM, vea [INSTALL](INSTALL.es.md#red-móvil) |
| Llamadas | ⏳ | Una llamada llega a la red (multiplexor de canales del módem, como en el de fábrica); no se ha probado una conversación |
| SMS salientes | ⏳ | Sin probar |
| USSD | ✅ desde la 0.129.148 | Consulta de saldo y otros códigos desde la aplicación Teléfono (Plasma Dialer) y ModemManager |
| SIM Toolkit (menú del operador) | ❌ | El módem no envía ningún menú |
| Reinicio del módem tras un fallo | ✅ | Automático, en segundos |

## Audio

| Dispositivo | Estado | Detalles |
|---|---|---|
| Altavoz — amplificador NXP TFA9874 | ✅ | Amplificador TFA9874. Falta el algoritmo de protección del altavoz de fábrica, así que el volumen está limitado (≈ −6 dB respecto al de fábrica) |
| Auricular de llamada — códec MediaTek MT6359 | ✅ | |
| Auriculares de 3,5 mm, conmutación automática — MT6359 (ACCDET) | ✅ | Desde la 0.125.144.1 la barra de estado muestra un icono de auriculares mientras el sonido va a ellos |
| └ Botones y micrófono de los auriculares | ⏳ | Sin probar |
| Micrófonos (2) — MT6359 | ✅ | |

## Sensores

| Sensor | Estado | Detalles |
|---|---|---|
| Acelerómetro, giroscopio — Bosch BMI120 | ✅ | Rotación automática |
| Luz ambiental — AMS TSL2591 | ✅ | Brillo automático, que se activa con el botón de ajustes rápidos «Brillo automático» (y, desde la 0.127.146, en la página de ajustes de pantalla, que ahora cabe en la pantalla). Calibrado con un luxómetro |
| Proximidad — Sensortek STK3332 (driver stk3310) | ✅ | |
| Magnetómetro (brújula) — AKM AK09918 | ✅ desde la 0.125.144 | Brújula del sistema (iio-sensor-proxy con soporte para este sensor) y la aplicación «Brújula». Desde la 0.125.144: comparada con un iPhone, a unos 5° en las cuatro direcciones. La autocalibración necesita 1–2 minutos girando el teléfono en todas las direcciones (también con la pantalla hacia abajo) con la Brújula abierta y descarta los puntos tomados cerca de un imán; la intensidad del campo es correcta (antes marcaba 1,5 veces más). El rumbo es el norte magnético. En la 0.109.128 el rumbo puede desviarse mucho (hasta 150°): la autocalibración rechaza las mediciones |
| Lector de huellas — FPC (trasero, capacitivo) | ✅ desde la 0.126.145 | El registro de un dedo y el desbloqueo de la pantalla de bloqueo funcionan (fprintd; un toque desbloquea en 0,1–1,5 s), también tras la suspensión. El lector no despierta una pantalla apagada. El programa de fábrica del lector se toma de la propia partición vendor del teléfono en el primer arranque Desde la 0.129.148 la pantalla de bloqueo espera el dedo mientras se muestra (antes, solo sus primeros 30 s); aún sin confirmar en pantalla. |

## Cámaras

Todas las cámaras funcionan a través de libcamera con procesamiento por software. La aplicación es **COSMIC Camera**, con los botones «0.5 · 1× · 2» y macro automático; desde la 0.120.136 también nivel de horizonte, enfoque táctil, exposición deslizando arriba y abajo, reducción de ruido y nitidez en la GPU, y el ajuste de color de fábrica para las cinco cámaras. No hay procesamiento al estilo del de fábrica (HDR, modo nocturno): necesita el ISP y la APU cerrados de MediaTek. Desde la 0.124.143: un modo retrato propio, vea la cámara de profundidad más abajo.

| Cámara | Estado | Detalles |
|---|---|---|
| Principal de 64 MP — Samsung S5KGW1, motor de enfoque DW9800 | 🟡 | Fotos y RAW a 4640×3472 (16 MP), visor y vídeo a 2320×1736 (4 MP), 30 fps; autoenfoque (motor de enfoque silencioso); 10 bits por píxel; ajuste de color y sombreado de lente de fábrica. Problema conocido en la 0.109.128: COSMIC Camera todavía no conoce el formato RAW empaquetado de 10 bits, así que usa la cámara principal como un único flujo de 2048×1536: el visor da saltos y las fotos son solo de 3 MP (16 MP funciona con `cam` de libcamera); corregido en la 0.120.136 (fotos de 16 MP a partir del RAW, procesadas en la GPU). 64 MP completos: desde la 0.123.142 el kernel tiene el modo 9280×6944 (15 fps) tras la opción del módulo `s5kgw1 modes_64m=1`; desde la 0.127.146 COSMIC Camera hace fotos de 64 MP (el botón «64 MP»: el visor se queda en 16 MP, el sensor cambia para la foto, el visor se detiene unos 1,5 s) |
| Gran angular de 8 MP — OmniVision OV8856 | ✅ | 1632×1224, 30 fps, 10 bits. Corrección de color sin calibrar. Desde la 0.120.136: los 3264×2448 completos a 30 fps (fotos de 8 MP) y el ajuste de color de fábrica |
| Macro de 2 MP — GalaxyCore GC2375 | ✅ | 10 bits |
| Profundidad de 2 MP — GalaxyCore GC5035 | 🟡 | Transmite. Desde la 0.124.143: el modo retrato de COSMIC Camera — fondo desenfocado según la profundidad, la cara queda nítida; necesita una calibración estéreo única de su teléfono, las herramientas están en el código (`begonia-camera`), no en la imagen |
| Frontal de 20 MP — Samsung S5K3T1 | ✅ | 2592×1940, 30 fps, 10 bits |
| Flash / linterna — LED del MT6360 | ✅ | Linterna en los ajustes rápidos |
| Grabación de vídeo | ✅ | En COSMIC Camera |

## Otros

| Elemento | Estado | Detalles |
|---|---|---|
| Decodificación de vídeo por hardware — MediaTek VCODEC | 🟡 | H.264, HEVC, VP8, VP9, MPEG-2, MPEG-4 y H.263 en GStreamer (`v4l2h264dec` y otros); H.264/HEVC 1080p ≈ 100–130 fps, la salida coincide bit a bit con la decodificación por software. La lógica del códec es el demonio cerrado de fábrica `vpud`, ejecutado en un chroot. Las aplicaciones que dibujan con OpenGL reciben los fotogramas en mosaico de MediaTek convertidos en la GPU (nuestra corrección de Mesa); el «Reproductor de vídeo» de GNOME (Showtime) ya no se cierra, su imagen en pantalla aún no se ha comprobado. Desde la 0.120.136: el decodificador entrega NV12 normal por defecto, así que ffmpeg (`h264_v4l2m2m` y otros) también funciona, bit a bit; Xvid en MP4/AVI se reproduce como MPEG-4. Desde la 0.127.146: Firefox decodifica H.264, HEVC y VP9 por hardware (nuestro paquete de ffmpeg y el NV12 en un solo búfer del decodificador), las aplicaciones basadas en mpv, como PlasmaTube, usan el decodificador (`v4l2m2m-copy`). En Firefox HEVC pierde más fotogramas que H.264 y VP9 (163 de ~720 en 25 s), y tras cambiar la fuente de un vídeo en reproducción, HEVC y VP9 pasan a la CPU |
| Procesador de IA — MediaTek APU 2.0 (2× Cadence Vision P6) | 🟡 | El driver está en el paquete del kernel: alimentación bajo demanda, el firmware de fábrica (cargado por el cargador de arranque) arranca en los dos núcleos, `/dev/vpu` para el grupo video; el algoritmo de ejemplo da resultados correctos en ≈ 0,85 ms (`vpuctl` en el código). Ninguna aplicación lo usa; las redes neuronales necesitan las bibliotecas cerradas de MediaTek. Desde la 0.123.142: las redes neuronales funcionan en él con las propias bibliotecas NeuroPilot de MediaTek — modelos de TensorFlow Lite (8 bits), MobileNet v1 en ≈ 16 ms con el mismo resultado que en la CPU — mediante las herramientas de la NPU del código; las bibliotecas no están en la imagen, las herramientas las toman de una copia de seguridad de su teléfono. Desde la 0.129.148 la VPU funciona a 624 MHz (en el de fábrica, hasta 750 MHz): MobileNet v1 en ≈ 9 ms en vez de ≈ 16 ms, con los mismos resultados; la aplicación Neural Camera (paquete propio) reconoce objetos en la imagen de la cámara en directo |
| Aplicaciones de Android (Waydroid) | ✅ | Se instala aparte (`sudo apk add waydroid`); con aceleración por GPU |
| Widevine L1, aplicaciones bancarias, juegos con antitrampas | ❌ | Imposible sin un TEE certificado |
