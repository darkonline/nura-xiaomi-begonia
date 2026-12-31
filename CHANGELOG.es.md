# Registro de cambios

[English](CHANGELOG.md) · [Русский](CHANGELOG.ru.md) · Español · [Português (Brasil)](CHANGELOG.pt-BR.md)

Lo más nuevo primero. Las betas tienen imágenes; las demás versiones son etiquetas sin imágenes. Los cambios desde la última beta, agrupados por nivel: [Novedades](docs/WHATS-NEW.es.md).

## 0.129.148 (2027-01-01)

- Kernel 6.16.4-r129:
  - batería: la comprobación de tensión baja del medidor leía la tensión diez veces menor. Una caída por debajo de 3,4 V con carga (hacia el 20 %) la activaba, el nivel mostrado bajaba un 1 % cada 10 s y el teléfono se apagaba con una quinta parte de la carga; solo conectar un cargador lo detenía. Ahora la comprobación lee milivoltios (parche 0148);
  - procesador de IA: la VPU funciona a 624 MHz en vez de 312 (en el de fábrica, hasta 750). MobileNet v1 en 8,8 ms en vez de 16,4, con la salida idéntica bit a bit a la de 312 MHz y a la de la CPU; una prueba de estrés de 2 minutos (14 041 ejecuciones, 5 ciclos de encendido) sin diferencias, la VPU a 41 °C. La opción del módulo `mt6785_vpu dsp_khz=312000` devuelve la frecuencia anterior;
  - pantalla: la imagen que el cargador de arranque dejó en salida se detiene antes de que arranque el IOMMU, y se apagan las interrupciones de pantalla del cargador de arranque (parche 0147). Menos fallos de IOMMU al arrancar; el resto viene de otro bloque de la pantalla y sigue siendo inofensivo. El kernel r128 tenía solo la primera mitad del parche: el kernel desactivaba la interrupción de la pantalla y la interfaz iba a tirones; r128 no tiene etiqueta;
  - `CONFIG_INPUT_JOYDEV=m` para mandos de juego (`/dev/input/js*`).
- USSD funciona (ModemManager r51, `sources/packages/modemmanager`): el módem de MediaTek rechaza la petición en UCS-2, así que el complemento `mtk-ccci` envía los códigos ASCII tal cual; la respuesta de la red que cierra la sesión se lee como respuesta, no como error. Comprobado: una consulta de saldo respondida desde la aplicación Teléfono (Plasma Dialer) y con `mmcli --3gpp-ussd-initiate`.
- Neural Camera (`begonia-neural-camera` 1.0.0, paquete propio; código en `sources/begonia-vpu/npu/app`): una aplicación Kirigami que nombra lo que ve cualquier cámara (MobileNet v1), con el tiempo por fotograma en la VPU o la CPU, un menú de cámaras (se recuerda; la frontal en espejo), selector de tema y «Acerca de». La red corre en `begonia-npud`, un servicio activado por socket alrededor del runtime NeuroPilot de fábrica que se cierra tras un minuto sin uso; necesita el chroot de la NPU (`npu/install.sh`, a partir de una copia de seguridad de tu teléfono). Comprobado en el teléfono con el usuario: respuestas correctas, ≈ 9 ms por fotograma en la VPU.
- Discover r55 (`sources/packages/discover`): se abre en el catálogo completo (sin la página de «más populares» ni el aviso de sin conexión); en un teléfono muestra solo las aplicaciones cuyos datos AppStream dicen que caben en una pantalla de teléfono (longitud de pantalla hasta 360 px o control táctil, sin exigir una pantalla mayor) — el interruptor «Solo aplicaciones para teléfono» del menú de acciones las muestra todas; funciona también dentro de las categorías (menú izquierdo).
- ffmpeg 9.1-r52 (`sources/packages/ffmpeg`): HEVC en MKV ya no pierde fotogramas en Firefox. El demultiplexor Matroska de Firefox da a cada paquete el tiempo hasta el siguiente en orden de decodificación, así que con fotogramas B quedaban 133/0/67/0 ms y la ruta por hardware descartaba los de duración cero; ahora, si la duración del paquete está vacía o difiere más del doble, se toma el intervalo hasta el fotograma anterior. Comprobado durante ≈ 25 s: HEVC MKV pierde 18 fotogramas de 735 (antes 143), H.264 10, VP9 22; la salida de `hevc_v4l2m2m` sigue siendo idéntica bit a bit a la decodificación por software. Cuando una página cambia la fuente de un vídeo en reproducción, el segundo códec sigue pasando a la CPU: es un problema de Firefox.
- KWin 6.8.4-r50 (`sources/packages/kwin`): el bloqueo de rotación ya no se pierde al volver a encender la pantalla. Tras despertar la pantalla, KWin vuelve a suscribirse al sensor de orientación, la primera lectura es «indefinida» y una lectura real igual a la anterior no se aplicaba, así que la pantalla se quedaba en la orientación manual. Comprobado en el teléfono.
- Huella: la pantalla de bloqueo escuchaba el dedo solo durante sus primeros 30 s (el tiempo de espera por defecto de `pam_fprintd`); un toque después no hacía nada. Ahora escucha mientras se muestra, 5 intentos (`sources/begonia-fp/dist/pam.d/fingerprint-auth`). Aún sin confirmar en pantalla.

## 0.127.146 (2026-12-31)

- Kernel 6.16.4-r127, módulos externos: el decodificador de vídeo también ofrece NV12 en un solo búfer (`V4L2_PIX_FMT_NV12`), el formato que pide Firefox; NV12M y MM21 siguen como antes, GStreamer sigue con NV12M.
- El apagado (parche 0146) sigue al kernel MT6785 del fabricante: los registros del PMIC y del RTC se escriben en contexto de proceso, y luego el kernel reinicia el teléfono si el PMIC sigue encendido. Comprobado: sin cable el teléfono se apaga y arranca con el botón de encendido, el reloj conserva la hora; con un cargador conectado vuelve a la pantalla de carga, como en el sistema de fábrica. El apagado puede tardar hasta 90 s si una aplicación no se cierra (systemd la espera). Informado por vicentolabs (port de Cheip OS).
- ffmpeg 9.1-r51 (nuestro paquete, `sources/packages/ffmpeg`): los decodificadores V4L2 entregan sus fotogramas como DRM PRIME (DMA-buf) — el conjunto de parches de LibreELEC más dos correcciones nuestras: los desplazamientos de los planos (`data_offset`) y las marcas de tiempo para quien llama sin fijar una base de tiempo. Firefox no la fija, así que cada fotograma recibía la marca de tiempo 0 y ninguna duración, y la imagen se quedaba quieta en el primer fotograma. Firefox ESR reproduce ahora H.264, HEVC y VP9 por hardware con su configuración por defecto — comprobado en pantalla con archivos locales (H.264 1080p, HEVC y VP9 720p): unos 30 fps, 18–20 fotogramas perdidos de ~730 en 25 s para H.264 y VP9; HEVC pierde más (163), aún sin resolver. Un perfil en el que alguna vez se puso `media.hardware-video-decoding.enabled` a false lo conserva en `prefs.js`; borre esa línea. La salida de `h264/hevc/vp9_v4l2m2m` de ffmpeg coincide bit a bit con la decodificación por software.
- Aplicaciones basadas en mpv (PlasmaTube): mpv nunca elige por sí mismo el decodificador V4L2, y PlasmaTube pide `hwdec=auto-safe`; un perfil en `/etc/skel/.config/mpvqt/mpvqt.conf` cambia a `v4l2m2m-copy` en cuanto se carga un archivo (para un usuario existente, cópielo a `~/.config/mpvqt/`). Comprobado con libmpv como lo usa PlasmaTube: H.264 1080p a 30 fps sin pérdidas, tiempo de CPU en 8 s 7,8 → 1,4 s. PlasmaTube con YouTube no se ha comprobado en pantalla.
- Cámara principal: fotos de 64 MP en COSMIC Camera r18. En el modo Foto, un botón «64 MP» en la barra superior las activa (la aplicación oculta ahí su selector de formato). El visor se queda en 16 MP; el disparador cambia el sensor a 9280×6944 durante un fotograma: el visor se detiene unos 1,5 s, la lente se queda donde la enfocó el visor, la foto se toma cuando la exposición se ha estabilizado; sin foto en vivo ni ráfaga HDR+ para estas fotos. Un visor en directo a 64 MP no es posible: el DMA de la cámara se desborda en menos de un segundo en cuanto la interfaz también dibuja. Necesita la opción del módulo `s5kgw1 modes_64m=1` (`sources/begonia-camera/modprobe/begonia-s5kgw1.conf`, instalada por `begonia-config`; no está en la imagen).
- Carga rápida medida con un cargador USB PD (nominal de 45 W; el teléfono pide 9 V / 3 A a cualquier cargador): desde el 29 % funcionan los dos cargadores, la batería toma 3,3 A a 4,33 V ≈ 14,5 W, alrededor de un 1 % por minuto, 29 → 32 °C; ≈ 16 W del cargador (estimación: la entrada del segundo cargador no se mide). Las corrientes son las de fábrica.

- Ajustes de pantalla de KDE (`kscreen` 6.8.4-r52, nuestro paquete `sources/packages/kscreen`): la página ahora cabe en la pantalla de un teléfono — las etiquetas van encima de los campos y nada se sale por el borde derecho (tres correcciones de QML: la vista desplazable del panel, el separador que fijaba el ancho mínimo del panel y el formulario de ajustes globales que se quedaba con su primer ancho). Comprobado en pantalla.
- Preajuste de dispositivo de Plasma Mobile (`begonia-config`: `/usr/share/plasma-mobile-device-presets/xiaomi,begonia.conf`): una barra de estado más alta con márgenes laterales y un hueco en el centro para la cámara frontal. Sin terminar: con la fecha y el día de la semana visibles, los iconos siguen llegando al orificio de la cámara.
- Cheip OS: las notas de [`cheip/`](cheip/) son una entrega única a los mantenedores del port de Cheip OS; no se mantienen al día aquí después de esta versión.

## 0.126.145 (2026-12-29)

- Kernel 6.16.4-r126: USB PD acuerda 9 V al arrancar. Durante el arranque el kernel tardaba hasta 66 ms en publicar en sysfs las ofertas del cargador antes de responderlas; el cargador espera unos 30 ms, luego reinicia el PD, y el teléfono se quedaba en 5 V. Ahora el teléfono responde primero y publica las ofertas después del contrato. Comprobado: 3 de 3 reinicios con un cargador PD, 9 V / 3 A.
- El desbloqueo por huella en la pantalla de bloqueo funciona: registre un dedo una vez en un terminal (`fprintd-enroll`; unos 13 toques), y luego un toque en el lector desbloquea la pantalla en 0,1–1,5 s. Corregido en `begonia-fpcd`: fprintd inicia el registro justo después de su comprobación de duplicados, mientras el servicio aún esperaba a que se levantara el dedo, y el servicio descartaba esa orden — el registro se detenía tras el primer toque.

## 0.125.144.1 (2026-12-29)

- La radio FM funciona. La aplicación Radio FM se ha reescrito como una aplicación de Kirigami (Qt Quick) al estilo de KDE y se ha pasado a su propio paquete, `begonia-fm-radio` (`begonia-support` depende de él). Las emisoras encontradas en una búsqueda y las emisoras guardadas son listas separadas: una estrella guarda una emisora, una emisora guardada se queda aunque una búsqueda posterior no la encuentre, el borrado se puede deshacer. El nombre de la emisora por RDS (también en emisoras que lo desplazan o lo alternan con anuncios, números de teléfono y la hora), el RadioText con la pista actual y el tipo de programa; un espectro del sonido mientras la ventana está activa. La ventana cabe en pantallas estrechas.
- Sonido de la FM con PipeWire: la aplicación reproduce a través de su propia fuente de PipeWire (la captura de FM de la tarjeta de sonido); comprobado de oído en emisoras con buena recepción. Corregido: el micrófono se colaba en el sonido de la FM — `pw-loopback` de PipeWire pierde todas sus propiedades cuando el nombre de su nodo no es ASCII, y WirePlumber le conectaba el micrófono; el nodo ahora se llama `begonia-fm`.
- `fm_tool`: el RadioText (grupos 2A/2B) y el tipo de programa se componen a partir de los grupos RDS en bruto (la composición del propio driver nunca completaba el texto); la búsqueda indica el nivel en dBm.
- Plasma Mobile r51: un icono de auriculares en la barra de estado mientras el sonido va a unos auriculares (el conector, unos auriculares Bluetooth o USB); con el sonido silenciado, la barra de estado muestra el icono de silencio como antes.

## 0.125.144 (2026-12-29)

- Kernel 6.16.4-r125: brújula — el magnetómetro AK09918 lee el campo con su valor fijo de 0,15 µT por unidad; no tiene fuse ROM, y los valores que se leían ahí hacían que el campo fuera 1,5 veces más fuerte.
- Brújula (iio-sensor-proxy r54): la autocalibración funciona — un ajuste se comprueba con el campo terrestre en µT, se descartan los giros más rápidos y los puntos tomados cerca de un imán, y el resultado se guarda bajo el nodo del árbol de dispositivos (se perdía cuando cambiaban los números de los buses I2C). Comparada con un iPhone: a unos 5° en las cuatro direcciones tras 1–2 minutos girando el teléfono en todas las direcciones (también con la pantalla hacia abajo) con la Brújula abierta. El rumbo es el norte magnético; un iPhone configurado con el norte geográfico difiere en la declinación local.
- Problemas conocidos: radio FM — la nueva ruta de audio de la aplicación de FM (desde la 0.120.136) no está terminada: en la última prueba no había sonido; en la 0.109.128 el sonido se ralentizaba y se convertía en ruido al cabo de un rato.

## 0.124.143 (2026-12-29)

- Kernel 6.16.4-r124: cámaras — con el segundo bloque de captura activado (opción del módulo `mtk_camsv_mt6785 camsv1=1`) libcamera ve las cinco cámaras; el enlace de la cámara de profundidad con el segundo bloque empezaba activado, así que mostraba cuatro. El modo retrato activa ese enlace solo mientras funciona.
- COSMIC Camera r15: un botón Retrato para el modo retrato de abajo (solo se muestra cuando sus herramientas y la calibración están instaladas); un toque en una cámara sin autoenfoque ya no llena el registro de «Control 0x00000025 not found».
- Modo retrato (`sources/begonia-camera`, no está en la imagen): fondo desenfocado mediante la cámara de profundidad. La cámara de profundidad transmite en el segundo bloque de captura junto a la principal; para cada foto, el fotograma tomado en el mismo momento (con menos de 25 ms de diferencia) se empareja con OpenCV y se escribe un `_portrait.jpg` junto a la foto (con los EXIF), 4–9 s después. El sujeto es un toque; si no, la cara más grande; si no, el centro; la zona enfocada cubre la cara desde la nariz hasta las orejas. Necesita una calibración estéreo única de su teléfono (un tablero ChArUco en el monitor de un PC; herramientas en `stereo/`).

## 0.123.142 (2026-12-29)

- Kernel 6.16.4-r123: cámara principal (S5KGW1) — el modo completo de 64 MP (9280×6944, 15 fps) tras la opción del módulo `s5kgw1 modes_64m=1`; el bloque de captura toma 4 píxeles por ciclo para él (las demás cámaras como antes); las aplicaciones aún no pueden usarlo.
- Herramientas de NPU (`sources/begonia-vpu/npu`, no están en la imagen): redes neuronales en la VPU con las propias bibliotecas NeuroPilot de MediaTek, que las herramientas toman de una copia de seguridad de su teléfono — un ejecutor de modelos de TensorFlow Lite (modelos de 8 bits mediante el delegado Neuron de fábrica), comprobaciones con la CPU, una demo que nombra lo que hay en cada foto nueva y el lanzador `begonia-npu`. MobileNet v1: ≈ 16 ms en la VPU con el mismo resultado que en la CPU.

## 0.122.140 (2026-12-29)

- Kernel 6.16.4-r122: procesador de IA (VPU) — el driver ahora sirve al runtime NeuroPilot de fábrica de MediaTek: mapeos de búferes persistentes y las peticiones propias del runtime, en los dos núcleos de la VPU a la vez (las herramientas que lo usan llegaron en la 0.123.142).

## 0.121.140 (2026-12-29)

- Kernel 6.16.4-r121:
  - pantalla: el firmware del táctil y la configuración del panel siguen al panel que indica el cargador de arranque, así que las variantes CSOT y Tianma usan la misma imagen (la configuración de Tianma viene del árbol mt6785-mainline de Dinolek; sin probar en un teléfono con Tianma);
  - batería: al descargarse, el nivel mostrado baja al ritmo de la carga medida (podía bajar hasta el doble de rápido).
- firmware-xiaomi-begonia (el paquete de Dinolek de mt6785-mainline): el firmware de la pantalla táctil de las dos variantes de panel.
- COSMIC Camera r13: el búfer de foto en vivo se detiene mientras la pantalla está bloqueada (mantenía abierto el micrófono, así que el teléfono no entraba en suspensión).

## 0.120.136 (2026-12-28)

- Kernel 6.16.4-r120:
  - voz de auriculares Bluetooth (HFP): el dispositivo de sonido «BTCVSD» para la ruta de voz a través de la memoria del chip de conectividad; junto con el nuevo `bt_bridge`, CVSD y mSBC funcionan en los dos sentidos (comprobado de oído con unos auriculares Bluetooth);
  - protección térmica tras la suspensión: los sensores de temperatura se vuelven a configurar al reanudar — antes dejaban de leerse tras la primera suspensión profunda, así que la limitación y el apagado de emergencia solo funcionaban hasta entonces (también en la 0.109.128);
  - batería: tras una caída de tensión con carga alta, el nivel mostrado vuelve a la carga medida (podía caer al 0 % y quedarse ahí hasta cargar);
  - batería baja: por debajo de 3,25 V se ralentiza la CPU y por debajo de 3,1 V la GPU, y vuelven por encima de 3,4 V — como en el de fábrica;
  - Wi-Fi: una búsqueda de Wi-Fi Direct ya no corta la conexión Wi-Fi;
  - decodificador de vídeo: salida NV12 normal por defecto, así que ffmpeg (`h264_v4l2m2m` y otros) también decodifica correctamente, no solo GStreamer; Xvid en MP4/AVI se decodifica como MPEG-4; un flujo que termina justo después de su cabecera (un `.m4v` corto) ahora termina en lugar de colgarse;
  - cámara gran angular (OV8856): los 3264×2448 completos a 30 fps, así que fotos de 8 MP (antes 1632×1224);
  - módem: tres canales más del multiplexor del módem están disponibles como `wwan0at3`–`wwan0at5` (para diagnóstico);
  - registro del kernel más silencioso: los mensajes rutinarios de los drivers de Wi-Fi, Bluetooth, GPS, módem y vídeo pasan al nivel de depuración; los registros de estado del watchdog del controlador de suspensión se escriben al arrancar (para encontrar un cuelgue raro en suspensión).
- Cámaras (libcamera r66): ajuste de color y sombreado de lente de fábrica para las cámaras gran angular, frontal, macro y de profundidad; autoenfoque en una zona elegida; reducción de ruido y nitidez en la GPU, más fuertes con ganancia alta; las fotos ya no salen verdes de vez en cuando (el balance de blancos también se aplica a los fotogramas sin estadísticas); sombreado de lente sin dominante de color.
- COSMIC Camera r12: un nivel de horizonte, enfoque táctil (cámaras con motor de enfoque), exposición deslizando arriba y abajo (±2 EV), un aspecto negro y amarillo, sin botón «Macro» aparte (el macro automático se queda); la cámara principal hace fotos de 16 MP a partir de su RAW empaquetado de MediaTek, procesadas en la GPU (Vulkan) (en la 0.109.128 funcionaba como un único flujo de 2048×1536 con fotos de 3 MP).
- Aplicación de FM: una nueva ruta de audio — su propia fuente de PipeWire mientras reproduce, enlazada a la salida por la aplicación; la búsqueda se hace en silencio (el sonido en los auriculares perturba la recepción: su cable es la antena); nombres de emisoras a partir del texto RDS desplazable. Sin terminar — vea los problemas conocidos de la 0.125.144.

## 0.109.128 — tercera beta (2026-12-26)

- Kernel 6.16.4-r109:
  - cámara principal (Samsung S5KGW1): 10 bits por píxel en el formato empaquetado de MediaTek, como en el de fábrica (desempaquetado en la GPU); un modo de 16 MP (4640×3472, 30 fps) junto al de 4 MP — el visor funciona a 4 MP, la foto o el RAW se toman a 16 MP; la opción del módulo `s5kgw1 modes_16m=0` deja solo 4 MP;
  - cámaras: búferes de captura cacheables con un paso de línea de 64 bytes — las estadísticas 3A de la cámara principal cuestan 10 veces menos CPU, la GPU toma los fotogramas sin copia; una tormenta de errores de captura ya no inunda el sistema (se silencian las interrupciones del bloque);
  - procesador de IA (VPU): el driver `mt6785_vpu` está en el paquete del kernel — alimentación bajo demanda, el firmware de fábrica (cargado por el cargador de arranque) arranca en los dos núcleos, `/dev/vpu` para el grupo video; el algoritmo de ejemplo funciona correctamente; ninguna aplicación lo usa todavía;
  - adaptadores Wi-Fi USB con chips Ralink (RT2500/RT73/RT2800 USB, por ejemplo RT5370) y Atheros (ath9k_htc, carl9170); su firmware está en los paquetes de Alpine `linux-firmware-other`, `-ath9k_htc`, `-rtlwifi`, `-rtw88` (no en la imagen).
- Cámaras (libcamera): matrices de color, balance de blancos y tablas de sombreado de lente de fábrica para la cámara principal; autoenfoque el doble de rápido (estadísticas cada dos fotogramas, primero un reenfoque local); estadísticas sobre la parte visible del fotograma; el visor y el vídeo empiezan en el modo más pequeño de al menos 1080p.
- COSMIC Camera: el flujo RAW se pide al tamaño de la foto, así que las fotos de la cámara principal son de 16 MP (comprobado con libcamera; una foto desde la aplicación aún no se ha comprobado).
- Aplicación «Mando IR»: un mando a distancia para televisores y otros aparatos mediante el emisor de infrarrojos; los mandos son archivos TOML de ir-keytable (los suyos van en `~/.local/share/begonia-ir-remote/remotes`). Incluidos: televisor LG (probado en un LG NANO896PC) y Toshiba CT-90405.
- Botón de ajustes rápidos «Brillo automático»: activa y desactiva el brillo automático de KWin (la página de ajustes de pantalla no cabe en la pantalla del teléfono, así que no había forma de activarlo). El control de brillo le enseña el nivel que le gusta para la luz actual.
- Pantalla de bloqueo: tras un desbloqueo con el botón, el PIN se comprueba en cuanto se teclea su último dígito — sin tocar «Siguiente» (solo se recuerda la longitud del PIN, nunca el PIN).
- Discover: el aviso «sin internet» se cierra solo en cuanto hay red.
- Probado: un adaptador Bluetooth USB (CSR8510) funciona por OTG como segundo adaptador.
- Problemas conocidos: el nivel de batería puede caer al 0 % en minutos con una carga muy alta (unos 2,5 A, por ejemplo dos aplicaciones de cámara a la vez) con la batería a medias: la regla de tensión baja de fábrica hace bajar el nivel y luego solo sube mientras carga; un reinicio muestra el nivel correcto (corregido en la 0.120.136). La brújula puede desviarse mucho (hasta 150°): su autocalibración rechaza las mediciones (corregido en la 0.125.144). La protección térmica solo funciona hasta la primera suspensión profunda (corregido en la 0.120.136).

## 0.105.124 — segunda beta (2026-12-25)

- Kernel 6.16.4-r105:
  - decodificación de vídeo por hardware (MediaTek VCODEC con el `vpud` de fábrica): H.264, HEVC, VP8, VP9, MPEG-2, MPEG-4, H.263 en GStreamer; copia de fotogramas más rápida para 1080p;
  - carga rápida: USB PD 9 V / 3 A y el segundo cargador Qualcomm SMB1351, con las reglas de corriente de fábrica; el segundo cargador funciona como en el de fábrica (su límite de tensión está por encima del principal y se detiene cuando la corriente propia del cargador principal cae a 0,75 A), compensación IR de la batería como en el de fábrica; el segundo cargador se detecta aunque el teléfono haya arrancado sin cargador;
  - tensión de fin de carga de 4,33 V — el escalón más bajo de la regla de fábrica (el sistema de fábrica la baja de 4,39 a 4,33 V con los ciclos de carga; no se conocen los ciclos de una batería usada);
  - se acabaron los clics suaves del motor de enfoque de la cámara principal: un paso por cada periodo de estabilización de su control antivibración;
  - nodo del árbol de dispositivos de la VPU (acelerador de IA); aún sin driver, no se alimenta nada;
  - USB OTG tras la suspensión (las memorias USB no se detectaban tras la primera suspensión); desconectar un dispositivo USB ya no mata el host USB; audio USB (auriculares USB-C);
  - el nivel de batería ya no se queda demasiado bajo tras un arranque (se compara con la lectura de tensión del cargador de arranque);
  - el gestor de fallos del módem mantiene el teléfono despierto hasta que el módem vuelve;
  - los ejes del acelerómetro y de la brújula vienen del árbol de dispositivos;
  - drivers para más dispositivos USB por OTG: UAS, NTFS3, serie USB, Ethernet USB, adaptadores Bluetooth y Wi-Fi;
  - el bus SPI del lector de huellas;
  - el driver del módem multiplexa el canal AT (3GPP 27.010, como el `gsm0710muxd` de fábrica): el módem solo atiende llamadas de voz en sus canales del multiplexor, y una llamada saliente ya llega a la red;
  - un segundo bloque de captura CAMSV opcional para la cámara de profundidad (parámetro del módulo `camsv1=1`, desactivado por defecto, aún sin probar); la cámara de profundidad se puede volver a configurar después de usar la cámara principal.
- Lector de huellas: el servicio `begonia-fpcd` ejecuta el programa de fábrica del lector FPC (copiado de la propia partición vendor del teléfono en el primer arranque, no se distribuye) y un driver de libfprint para fprintd y la pantalla de bloqueo. Probados el toque, la captura, el «no coincide» y el funcionamiento tras la suspensión; el registro de un dedo y el desbloqueo aún sin probar.
- Radio FM: RDS comprobado con auriculares como antena — el nombre de la emisora llega en las emisoras que emiten RDS; `fm_tool` muestra contadores de bloques RDS (`blocks`).
- Cámaras: las cámaras gran angular, frontal, macro y de profundidad entregan 10 bits por píxel en lugar de 8 (libcamera, debayerizado en la GPU). La cámara principal se queda en 8 bits.
- Sistema:
  - el APN móvil se configura solo según el operador de la SIM (una vez por SIM);
  - modo de archivos USB (MTP) mediante el selector estándar de modo USB, la tarjeta SD se muestra como un segundo almacenamiento; la dirección de la red USB vuelve tras cambiar de modo;
  - el sonido pasa a un dispositivo recién conectado (auriculares USB-C, Bluetooth); sin suspensión automática mientras hay un dispositivo conectado por OTG;
  - brújula del sistema (iio-sensor-proxy con soporte para el AK09918) y la aplicación «Brújula»;
  - Discover es la tienda de aplicaciones, con un back end de paquetes de Alpine más rápido y el catálogo de Alpine 3.25; KDE Connect para enlazar con otros dispositivos;
  - el modo de anclaje USB da al PC un DNS que funciona (tenía red pero no internet);
  - COSMIC Camera: el botón «0.5» funciona directamente desde la cámara macro;
  - teclado en pantalla: la tecla del globo pasa al siguiente idioma; sugerencias de palabras en ruso e inglés;
  - aplicaciones Linterna (brillo del flash) y Nivel; la aplicación Brújula vuelve a funcionar;
  - el reproductor de vídeo ya no se cierra al abrir un vídeo; las aplicaciones OpenGL reciben la imagen correcta del decodificador por hardware (Mesa);
  - aplicación y botón de ajustes rápidos «Modo USB»; el botón de la linterna abre el brillo con una pulsación larga; categorías de aplicaciones en Discover;
  - traducciones al ruso de más partes de Plasma Mobile y de Firefox.

## 0.78 — primera beta (2026-12-23)

- Kernel `linux-postmarketos-mediatek-mt6785` 6.16.4-r78 (parches 0001–0099).
- `begonia-support` 0.78: servicios para Wi-Fi/BT/FM, módem, GNSS, suspensión, la pantalla de carga, MTP; importación en el primer arranque de la propia NVRAM del teléfono (solo lectura); ampliación del sistema de archivos raíz en el primer arranque.
- Plasma Mobile, PipeWire, COSMIC Camera (libcamera 0.8 con los sensores de begonia y autoenfoque por contraste), KClock.
