# Qué hacen nuestros cambios y adónde van

[English](PATCHES.md) · [Русский](PATCHES.ru.md) · Español · [Português (Brasil)](PATCHES.pt-BR.md)

Esta beta es postmarketOS (Nura) v26.12 con Plasma Mobile, más nuestros cambios. Están en distintos niveles del sistema. El nivel decide quién tendría que aceptar un cambio para que llegue a todos (el kernel Linux, Mesa, KDE, la distribución, el autor de una aplicación) y qué hay que recompilar cuando ese proyecto publica una versión nueva.

| Nivel | Qué es | Proyecto de origen |
|---|---|---|
| **Kernel** | Parches para Linux 6.16.4: drivers y el árbol de dispositivos (la descripción del hardware) | Linux (mainline), kernel MT6785 de postmarketOS |
| **Módulo del kernel** | Drivers compilados fuera del árbol del kernel, en su mayoría portados del código Android de MediaTek | MediaTek (aún sin equivalente en mainline) |
| **Biblioteca / sistema** | Cambios en paquetes de otros proyectos: Mesa, libcamera, ModemManager, iio-sensor-proxy | Cada proyecto |
| **SO** | Nuestros servicios, scripts y ajustes en el paquete `begonia-support` | Paquete de dispositivo de postmarketOS |
| **Entorno** | Plasma Mobile: ajustes, botones de ajustes rápidos, Discover, el teclado en pantalla | KDE |
| **Aplicación** | Nuestras propias aplicaciones pequeñas y un cambio en COSMIC Camera | Propio / el autor de la aplicación |

Todavía no se ha enviado ningún cambio a los proyectos de origen.

## De un vistazo

| Área | Nivel | Qué hace el cambio | Dónde |
|---|---|---|---|
| Batería y carga | Kernel | Indicador de carga de MediaTek del kernel Android; perfil e ID de batería de fábrica; corrientes de carga de fábrica, reglas de temperatura JEITA, USB PD 9 V y el segundo cargador (SMB1351) | parches 0001–0004, 0007–0015, 0017, 0021, 0025, 0028–0030, 0035, 0039, 0064, 0069, 0106–0111, 0113, 0120–0123, 0131, 0140, 0145, 0148 |
| Alimentación, reloj, reinicio | Kernel | Apagado, reinicio a fastboot/recovery, almacenamiento en el reloj de tiempo real, el bus del PMIC | 0016, 0019, 0022, 0024, 0049, 0146 |
| CPU, GPU, temperatura | Kernel | Sensores de temperatura y limitación (también tras la suspensión), reposo de la CPU, GPU limitada a los 806 MHz de fábrica, limitación con batería baja | 0018, 0020, 0023, 0066, 0132, 0136 |
| Pantalla y táctil | Kernel | El firmware del táctil y la configuración del panel se eligen según el panel que indica el cargador de arranque (CSOT o Tianma) | 0137–0139, 0147 |
| Suspensión profunda | Kernel | Suspensión del sistema a través del controlador de energía de MediaTek (SPM), dominios de energía y relojes que deben seguir encendidos | 0034, 0055–0058, 0068, 0133 |
| USB | Kernel | Modo dispositivo sin cable, USB tras la suspensión, host OTG tras la suspensión y al desconectar | 0059–0062, 0065, 0069, 0103–0105 |
| Wi-Fi, Bluetooth, FM, GPS | Kernel + módulo del kernel | Memoria y pines para el chip de conectividad (árbol de dispositivos); los drivers de Wi-Fi, Bluetooth, FM y GPS de MediaTek portados a 6.16 | 0026, 0027, 0054, 0070, 0072, 0129, 0130; `sources/extmod` |
| Módem | Kernel + módulo del kernel + biblioteca | Memoria y alimentación del módem; driver CCCI de MediaTek portado a 6.16; sustitutos abiertos de los demonios del módem; un complemento de ModemManager para este módem | 0048, 0050, 0051; `sources/extmod`, `sources/begonia-modem`, ModemManager |
| Audio | Kernel + módulo del kernel | Front end de audio y driver de máquina para el MT6785, conector de auriculares, micrófonos, el amplificador del altavoz (TFA9874) | 0031, 0032, 0037, 0038, 0040–0046, 0063, 0078, 0094; `sources/extmod` |
| Sensores, IR, LED, NFC | Kernel | Calibración de luz y proximidad, orientación de montaje de los sensores, emisor IR, nombre del LED del flash, una corrección de NFC; desde la 0.125.144: la escala del magnetómetro | 0033, 0036, 0047, 0052, 0053, 0067, 0079, 0112, 0144 |
| Cámaras | Kernel + biblioteca + aplicación | Driver de captura CAMSV de MediaTek; drivers para los cinco sensores y el motor de enfoque; soporte en libcamera, autoenfoque y procesamiento en GPU; botones de lente en COSMIC Camera | 0071, 0073–0077, 0080–0093, 0095–0099, 0114, 0116–0118, 0124–0128, 0134, 0135, 0141–0143; libcamera; COSMIC Camera |
| Decodificación de vídeo | Kernel + módulo del kernel + biblioteca | Hardware del decodificador de vídeo en el árbol de dispositivos; driver del decodificador de MediaTek portado a 6.16 (con el demonio de fábrica `vpud`); Mesa convierte en la GPU los fotogramas en mosaico de MediaTek | 0100–0102; `sources/extmod`; Mesa |
| Procesador de IA (VPU) | Kernel + módulo del kernel | Nodo y alimentación de la VPU en el árbol de dispositivos; un driver que enciende la VPU bajo demanda, arranca el firmware de fábrica y ejecuta sus algoritmos mediante `/dev/vpu`; desde la 0.122.140: mapeos de búferes y peticiones en bruto para el runtime NeuroPilot de fábrica de MediaTek (redes neuronales; nuestras herramientas de NPU desde la 0.123.142) | 0119; `sources/extmod`, `sources/begonia-vpu` |
| Lector de huellas | Kernel + servicio + biblioteca | Bus SPI del lector; el servicio `begonia-fpcd` ejecuta el programa de fábrica del lector (tomado de la propia partición vendor del teléfono, no se incluye en la versión publicada); un driver de libfprint para fprintd y la pantalla de bloqueo | 0115; `begonia-fpcd`, libfprint |
| Brújula | Biblioteca + aplicación | iio-sensor-proxy lee el magnetómetro en bruto y se calibra solo (desde la 0.125.144: una autocalibración que funciona); la aplicación «Brújula» | 0144; iio-sensor-proxy; `begonia-support` |
| Servicios del sistema | SO | Arranque de Wi-Fi/BT/FM/GPS/módem, suspensión automática, la pantalla de carga con el teléfono apagado, copia en el primer arranque de los datos de calibración del propio teléfono, APN móvil según el operador, recogida de registros de fallos, correcciones del anclaje USB | `begonia-support` |
| Plasma Mobile | Entorno | El botón de la linterna abre el brillo con una pulsación larga, botones de modo USB y brillo automático, desbloqueo por PIN sin «Siguiente», gestión de energía sin perder la red en suspensión, tecla de idioma del teclado y sugerencias de palabras, catálogo de Discover para paquetes de Alpine; desde la 0.125.144.1: un icono de auriculares en la barra de estado | `begonia-support`, plasma-mobile, plasma-keyboard, Discover |
| Aplicaciones | Aplicación | Radio FM (desde la 0.125.144.1: una aplicación de Kirigami en su propio paquete), NFC, Linterna, Nivel, Brújula, Modo USB, Mando IR | `begonia-support`, `begonia-fm-radio` |

## Parches del kernel por área

Los archivos de parche están en [`sources/kernel/`](../sources/kernel). Cada uno es un único cambio sobre Linux 6.16.4.

### Batería y carga

- **0001–0002** — corrigen las lecturas del ADC auxiliar del MT6359.
- **0003–0004, 0007–0013, 0015, 0017** — importan el indicador de carga y el gestor de batería de MediaTek del kernel Android y hacen que compilen y funcionen en mainline.
- **0014** — el cargador MT6360 informa de los cambios de estado.
- **0021, 0113** — el nivel inicial de batería sale de la lectura de tensión del cargador de arranque, no de la tensión bajo carga; un nivel guardado obsoleto se corrige al arrancar.
- **0025** — capacidad de diseño a partir del perfil de batería de fábrica (4466 mAh).
- **0028** — 100 % y «Llena» al terminar la carga.
- **0029, 0030** — corriente de carga de fábrica según el tipo de cargador, reglas JEITA (temperatura) por software, cargadores USB PD que la detección USB indica como no estándar.
- **0035** — estado de batería «Cargando» al conectar un cable.
- **0039** — tensiones de ID de batería de fábrica, para que se elija el perfil de batería correcto.
- **0064** — tras el arranque, el nivel mostrado no se queda muy por detrás del real.
- **0131** — el nivel mostrado vuelve al real tras una caída de tensión con carga alta (0.120.136).
- **0140** — al descargarse, el nivel mostrado baja al ritmo del real; bajaba hasta el doble de rápido (un error de unidades en el algoritmo de MediaTek) (0.121.140).
- **0148** — la comprobación de tensión baja del medidor de batería lee la tensión en mV (la dividía entre diez, así que una caída por debajo de 3,4 V con carga llevaba el nivel al 1 % y apagaba el teléfono).
- **0145** — USB PD al arrancar: el teléfono responde primero a las ofertas del cargador y las publica en sysfs después del contrato; durante el arranque la publicación tardaba hasta 66 ms, el cargador reiniciaba el PD y el teléfono se quedaba en 5 V (0.126.145).
- **0069** — el MT6360 apaga su detector de cargador tras la detección (si no, el PC perdía el teléfono tras cambiar el modo USB).
- **0106–0111** — el segundo chip cargador Qualcomm SMB1351 en I2C8, USB PD 9 V / 3 A, reglas de fábrica para la carga en paralelo.
- **0120–0123** — carga como en el de fábrica: compensación IR de la batería y la corriente propia del cargador principal (MT6360), el límite de tensión del segundo cargador por encima del principal, la carga en paralelo termina a 0,75 A del cargador principal; el SMB1351 se detecta al empezar la carga; tensión de fin de carga de 4,33 V.
- **0119** — nodo del árbol de dispositivos de la VPU (acelerador de IA) y su alimentación; el driver es un módulo del kernel (`sources/extmod/vpu`).

### Alimentación, reloj, reinicio

- **0016** — el reloj de tiempo real expone sus registros libres (los usa el indicador de carga).
- **0019** — el PMIC en el árbol de dispositivos.
- **0022** — apagado a través del PMIC, como en el de fábrica.
- **0146** — apagado en el orden del kernel MT6785 del fabricante: los registros del PMIC y del RTC se escriben en contexto de proceso (se escribían con las interrupciones desactivadas, donde el bus del PMIC no puede dormir), luego el kernel espera y reinicia el teléfono si el PMIC sigue encendido — con un cargador conectado el teléfono vuelve a la pantalla de carga, como en el de fábrica (0.127.146; comprobado con y sin cargador).
- **0024** — `reboot bootloader` y `reboot recovery` fijan los indicadores que lee el cargador de arranque.
- **0049** — el bus del PMIC desactiva su comprobación CRC tras un error de CRC, como en el de fábrica (si no, una tormenta de interrupciones).

### CPU, GPU, temperatura, núcleo del kernel

- **0005–0006** — vuelven a exportar `irq_to_desc` para los drivers importados de MediaTek.
- **0018** — el ADC auxiliar en el árbol de dispositivos.
- **0020** — sensores de temperatura LVTS con la calibración de eFuse.
- **0023** — estado de reposo de la CPU (núcleo apagado).
- **0066** — la GPU se limita a 806 MHz, como en el de fábrica para el G90T.
- **0132** — limitación por tensión baja de la batería con el comparador LBAT del MT6359: por debajo de 3,25 V se ralentiza la CPU y por debajo de 3,1 V la GPU, como en el de fábrica (0.120.136).
- **0136** — los controladores de temperatura LVTS se vuelven a configurar tras la suspensión: el controlador de energía los deja sin alimentación, y tras la primera suspensión profunda los sensores dejaban de leerse, así que la limitación solo funcionaba hasta entonces (0.120.136).

### Pantalla y táctil

- **0137, 0138** — el firmware de la pantalla táctil se elige según el panel que indica el cargador de arranque, CSOT o Tianma (0.121.140).
- **0139** — la variante con panel Tianma: su secuencia de configuración del árbol mt6785-mainline de Dinolek, elegida de la misma forma, así que una sola imagen sirve para las dos variantes (0.121.140; táctil y pantalla comprobados después en un teléfono con Tianma por un tester del port de Cheip OS).
- **0147** — la pantalla detiene la imagen que el cargador de arranque dejó en salida antes de que arranque el IOMMU (menos fallos de IOMMU al arrancar; el resto viene de otro bloque de la pantalla) y apaga las interrupciones de pantalla que dejó el cargador de arranque.

### Suspensión profunda

- **0034** — el watchdog recibe su señal a tiempo y se detiene durante la suspensión.
- **0055** — relojes de los dominios de energía multimedia, para que puedan apagarse.
- **0056** — un reloj que nunca debe apagarse (sin él el teléfono se reiniciaba durante la suspensión).
- **0057** — suspensión del sistema a través del SPM de MediaTek, con los argumentos de fábrica y la orden al SSPM para apagar el reloj de 26 MHz.
- **0058** — los dominios de conectividad y del módem siguen encendidos en suspensión para poder despertar el teléfono.
- **0068** — los cambios de brillo de los LED esperan a que el bus I2C esté despierto.
- **0133** — los registros de estado del watchdog del SPM se escriben en el registro del kernel al arrancar, para encontrar la causa de un cuelgue en suspensión (0.120.136).

### USB

- **0059, 0060** — el controlador USB arranca en modo dispositivo y sigue detenido sin cable.
- **0061, 0103** — vuelven a configurar el bloque USB después de que la suspensión le cortara la alimentación.
- **0062** — informan al gadget USB de que se ha desconectado el cable.
- **0065** — detienen el controlador de dispositivo para la suspensión cuando no hay ningún host conectado (suspensión con un cargador de pared).
- **0104, 0105** — el host OTG tras una pérdida de alimentación, y al desconectar.

### Wi-Fi, Bluetooth, FM, GPS

- **0026, 0027** — memoria reservada para el chip de conectividad y el firmware de Wi-Fi; alimentación de Wi-Fi/BT a 3,3 V.
- **0054** — la ruta de audio de la radio FM hacia la tarjeta de sonido.
- **0129, 0130** — voz de Bluetooth (SCO) mediante BTCVSD: el nodo del árbol de dispositivos y el front end de la tarjeta de sonido «BTCVSD» (0.120.136).
- **0070, 0072** — el pin del amplificador de la antena del GPS.

### Módem

- **0048** — el módem en el árbol de dispositivos, tensiones de alimentación de fábrica.
- **0050** — las alimentaciones del módem siguen encendidas, como en el de fábrica.
- **0051** — la ruta de datos del módem (DPMAIF).

### Audio

- **0031, 0032** — front end de audio del MT6785 y el driver de máquina MT6785 + MT6359.
- **0037** — los controles de volumen del MT6359 estaban invertidos.
- **0038** — grabación a 44,1 kHz.
- **0040–0042** — detección del conector de auriculares, umbral de fábrica.
- **0043–0045** — el amplificador del altavoz en I2S3.
- **0046** — micrófonos con acoplamiento DC (antes la entrada se saturaba).
- **0063** — el límite de volumen de auriculares de fábrica.
- **0078** — mezcla mono para el único altavoz.
- **0094** — sin el modo de memoria de 32 bits (daba sonido distorsionado).

### Sensores, IR, LED, NFC

- **0033** — el emisor IR.
- **0036, 0047, 0052, 0053** — el sensor de luz (TSL2591) con calibración con un luxómetro; el umbral de proximidad.
- **0067** — NFC: no se podían leer tarjetas con varios protocolos (por ejemplo, las bancarias).
- **0079** — el nombre del LED del flash para la linterna estándar.
- **0112** — matrices de montaje del acelerómetro y la brújula.
- **0144** — la brújula: el AK09918 no tiene fuse ROM, su sensibilidad es fija, 0,15 µT por unidad; el campo se leía 1,5 veces más fuerte (0.125.144).

### Cámaras

- **0073, 0074, 0080, 0087** — los controladores I2C multicanal en los que están las cámaras, también tras la suspensión.
- **0076, 0082, 0085, 0089, 0096, 0114** — un nuevo driver de captura en bruto CAMSV de MediaTek: puertos CSI, dos sensores tras un conmutador, C-PHY, 2 píxeles por ciclo de reloj, salida de 16 bits.
- **0116, 0117** — el segundo bloque de captura CAMSV1 para la cámara de profundidad (para transmitir junto con la cámara principal). Desactivado por defecto, se activa con el parámetro del módulo `camsv1=1`; aún sin probar.
- **0118** — la cámara de profundidad se puede volver a configurar después de usar la cámara principal.
- **0124** — el motor de enfoque de la cámara principal avanza un paso por cada periodo de estabilización de su control antivibración: ya no hay clics suaves.
- **0071, 0075, 0077** — gran angular OmniVision OV8856.
- **0081, 0083** — frontal Samsung S5K3T1 (driver nuevo).
- **0084, 0086** — macro GalaxyCore GC2375 (driver nuevo).
- **0088, 0090** — principal Samsung S5KGW1 (driver nuevo).
- **0091–0093, 0095, 0099** — el motor de enfoque de la cámara principal (DW9800): alimentación, límite de velocidad, posición de reposo silenciosa.
- **0097, 0098** — profundidad GalaxyCore GC5035 (driver nuevo).
- **0125–0127** — CAMSV: salida empaquetada de 10 bits de MediaTek para la cámara principal (como en el de fábrica), búferes cacheables con un paso de línea de 64 bytes, fotogramas de hasta 4640×3472, una protección contra tormentas de errores de captura.
- **0128** — el modo de 16 MP (4640×3472) del S5KGW1, de la tabla de vista previa de fábrica.
- **0134, 0135** — el gran angular a sus 3264×2448 completos, 30 fps, de la tabla de captura de fábrica; el driver mantiene el orden Bayer elegido (0.120.136).
- **0141, 0142** — el modo completo de 64 MP (9280×6944, 15 fps) del S5KGW1 a partir de las tablas de fábrica, tras el parámetro del módulo `s5kgw1 modes_64m=1`; CAMSV elige los píxeles por ciclo según la velocidad de enlace del sensor (4 para 64 MP, las demás cámaras como antes) y acepta fotogramas de hasta 9280×6944 (0.123.142).
- **0143** — con el segundo bloque de captura (`camsv1=1`) los enlaces de los sensores hacia él empiezan desactivados, así libcamera puede enlazar cada cámara con el primer bloque y muestra las cinco (el enlace de la cámara de profundidad estaba activado al arrancar y libcamera veía cuatro); el modo retrato lo activa para la cámara de profundidad solo mientras funciona (0.124.143).

### Decodificación de vídeo

- **0100–0102** — el procesador del códec de vídeo y el decodificador en el árbol de dispositivos, y el reloj que mantiene funcionando el dominio de energía del decodificador.

### Lector de huellas

- **0115** — el bus SPI del lector. Del lector en sí se encarga el servicio `begonia-fpcd` (vea «Nuestros componentes»).

## Módulos del kernel compilados fuera del árbol

Se compilan junto con el paquete del kernel a partir de [`sources/extmod/`](../sources/extmod): Wi-Fi (gen4m), Bluetooth, radio FM y GPS de MediaTek y su capa común (WMT, BTIF); el driver del módem CCCI; el driver del amplificador NXP TFA98xx; el decodificador de vídeo de MediaTek con sus auxiliares; el driver de la VPU (procesador de IA). Son ports de los drivers GPL de Android de MediaTek a Linux 6.16, con nuestras correcciones (gestión de energía, suspensión, punto de acceso, dominios regulatorios, salida de vídeo lineal; desde la 0.127.146 también NV12 en un solo búfer para Firefox).

## Paquetes de otros proyectos que modificamos

| Paquete | Nivel | Nuestro cambio |
|---|---|---|
| Mesa 26.3 | Biblioteca | Panfrost: los fotogramas de vídeo en mosaico de MediaTek se convierten correctamente (sin cierre, imagen correcta) |
| ffmpeg 9.1 | Biblioteca | Desde la 0.127.146: los decodificadores V4L2 entregan los fotogramas como DRM PRIME (parches de LibreELEC) con los desplazamientos de los planos de `data_offset`, y las marcas de tiempo se conservan cuando quien llama no fija una base de tiempo — H.264, HEVC y VP9 por hardware en Firefox |
| libfprint | Biblioteca | Driver `begonia_fpc`: registro y comparación de huellas mediante el servicio `begonia-fpcd` |
| libcamera | Biblioteca | CAMSV de MediaTek y los cinco sensores; autoenfoque por contraste; procesamiento en GPU de sensores de 10 bits y del formato empaquetado de MediaTek; ajuste de color y sombreado de lente de fábrica para la cámara principal; desde la 0.120.136: ajuste de fábrica para las cinco cámaras, autoenfoque en una zona elegida, reducción de ruido y nitidez en GPU, balance de blancos en cada fotograma |
| ModemManager | Biblioteca | Complemento integrado para el módem CCCI de MediaTek (basado en el complemento de plinius-mainline): datos, modo de red, APN inicial de LTE Desde la 0.129.148: USSD. |
| iio-sensor-proxy | Biblioteca | Brújula a partir del magnetómetro en bruto (AK09918); desde la 0.125.144: la calibración se guarda bajo el nodo del árbol de dispositivos y se comprueba con el campo terrestre, sin los giros más rápidos ni los puntos cerca de un imán |
| Discover | Entorno | Back end de paquetes de Alpine más rápido; categorías de aplicaciones; los enlaces `appstream://` abren el paquete correcto Desde la 0.129.148: se abre en el catálogo completo; por defecto solo aplicaciones para teléfono (longitud de pantalla y control táctil de AppStream), un interruptor las muestra todas. |
| plasma-mobile | Entorno | La pantalla de bloqueo comprueba el PIN tras su último dígito, una vez conocida su longitud (el PIN en sí no se guarda); desde la 0.125.144.1: un icono de auriculares en la barra de estado mientras el sonido va a unos auriculares (el conector, Bluetooth, USB) |
| KWin 6.8 | Entorno | Desde la 0.129.148: el bloqueo de rotación se mantiene al volver a encender la pantalla (se aplica la primera lectura de orientación tras volver a suscribirse al sensor) |
| kscreen 6.8 | Entorno | Desde la 0.127.146: la página de ajustes de pantalla cabe en la pantalla de un teléfono (los formularios ponen sus etiquetas encima de los campos) |
| plasma-keyboard | Entorno | La tecla de idioma pasa al siguiente idioma; sugerencias de palabras en ruso e inglés |
| hunspell-ru | SO | Diccionario ruso para las sugerencias de palabras |
| COSMIC Camera | Aplicación | Botones de lente «0.5 · 1× · 2», macro automático, las cámaras de profundidad y macro en la lista de cámaras; RAW al tamaño de la foto; desde la 0.120.136: nivel de horizonte, enfoque táctil, exposición deslizando, fotos a partir del RAW empaquetado de MediaTek procesadas en la GPU; desde la 0.121.140: el búfer de foto en vivo se detiene mientras la pantalla está bloqueada; desde la 0.124.143: el botón Retrato (fondo desenfocado mediante la cámara de profundidad, `sources/begonia-camera`); desde la 0.127.146: fotos de 64 MP (el botón «64 MP»; el sensor pasa al modo completo solo para la foto) |

## Nuestros componentes

- **`begonia-support`** (SO): servicios del sistema para Wi-Fi/BT/FM, GNSS, el módem, el demonio de vídeo, la suspensión automática, la pantalla de carga, importación en el primer arranque de los datos de calibración desde las propias particiones del teléfono (solo lectura), APN móvil según el operador, registros de fallos; configuración para NetworkManager, PipeWire, el cortafuegos, udev y polkit. Código: [`sources/begonia-config`](../sources/begonia-config).
- **Ajustes de Plasma Mobile** (Entorno): el botón de la linterna abre el brillo con una pulsación larga; botones de modo USB y brillo automático; la gestión de energía usa nuestra suspensión, así que el Wi-Fi sigue conectado en suspensión; Discover es la tienda de aplicaciones.
- **Aplicaciones** (Aplicación): Radio FM (desde la 0.125.144.1 una aplicación de Kirigami, el paquete `begonia-fm-radio`: emisoras encontradas y guardadas, el nombre RDS, el RadioText y el tipo de programa, un espectro del sonido; código en [`sources/begonia-wifi/fmapp`](../sources/begonia-wifi/fmapp)), NFC, Linterna (brillo), Nivel, Brújula, Modo USB, Mando IR.
- **Sustitutos abiertos de los demonios de MediaTek**: el lanzador de Wi-Fi/BT, el puente de Bluetooth, la herramienta de FM ([`sources/begonia-wifi`](../sources/begonia-wifi)); los demonios de archivos y RPC del módem y su inicio ([`sources/begonia-modem`](../sources/begonia-modem)).
- **`begonia-fpcd`** (SO): el servicio de huellas — ejecuta el programa de fábrica del lector FPC fuera del TEE y da a libfprint un protocolo de socket sencillo; las plantillas de huellas se quedan en el teléfono, legibles solo por root ([`sources/begonia-fp`](../sources/begonia-fp)).
- **Herramientas de NPU** (desde la 0.123.142, no están en la imagen): redes neuronales en la VPU con las bibliotecas NeuroPilot de fábrica de MediaTek — una biblioteca que les da la interfaz de VPU de fábrica sobre nuestro driver, un ejecutor de TensorFlow Lite, comprobaciones con la CPU, una demo con fotos; las bibliotecas salen de una copia de seguridad de su teléfono ([`sources/begonia-vpu`](../sources/begonia-vpu)).

Binarios de fábrica que todavía se ejecutan: el demonio de vídeo `vpud` y el demonio de GNSS `mnld` (Android de 32 bits, en un chroot), más el firmware; con las herramientas de NPU, también las bibliotecas NeuroPilot de MediaTek (Android de 64 bits, en un chroot, no se distribuyen). Vea [Componentes propietarios](../README.es.md#componentes-propietarios).
