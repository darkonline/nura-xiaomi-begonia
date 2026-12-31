# Novedades de la 0.109.128 desde la 0.105.124

[English](WHATS-NEW.md) · [Русский](WHATS-NEW.ru.md) · Español · [Português (Brasil)](WHATS-NEW.pt-BR.md) · [Todas las versiones](../CHANGELOG.es.md) · [Qué tocan nuestros cambios](PATCHES.es.md)

La versión anterior es la 0.105.124 (25 de diciembre de 2026). El nivel entre corchetes indica qué parte del sistema cambió. Qué cambió después de esta versión, versión por versión (aún sin imágenes): [registro de cambios](../CHANGELOG.es.md).

## Ahora funciona

| Qué | Nivel |
|---|---|
| **Cámara principal a 16 MP**: fotos y RAW a 4640×3472, visor y vídeo a 4 MP, 30 fps (aún no se ha comprobado una foto de 16 MP desde COSMIC Camera) | Kernel, libcamera, aplicación |
| **Cámara principal a 10 bits** por píxel, en el formato empaquetado de MediaTek, como en el sistema de fábrica (desempaquetado en la GPU) | Kernel, libcamera |
| **Colores y sombreado de lente de la cámara principal** a partir del ajuste de fábrica (matrices de color, balance de blancos, sombreado de esquinas) | libcamera |
| **Autoenfoque unas dos veces más rápido** (un barrido completo en 1,2 s en lugar de 2,4 s) | libcamera |
| **Procesador de IA (VPU)**: el driver está en el paquete del kernel; `/dev/vpu`, el firmware de fábrica funciona en los dos núcleos. Ninguna aplicación lo usa todavía | Módulo del kernel |
| **Aplicación «Mando IR»**: mandos de televisor mediante el emisor de infrarrojos (probado LG, Toshiba incluido, los suyos como archivos TOML) | Aplicación |
| **Botón de ajustes rápidos «Brillo automático»** | Entorno |
| **Desbloqueo por PIN sin «Siguiente»**: la pantalla de bloqueo comprueba el PIN tras su último dígito | Entorno |
| **Adaptadores Wi-Fi USB** con chips Ralink y Atheros (drivers; el firmware se instala aparte), un **adaptador Bluetooth USB** probado | Kernel |

## Corregido

| Qué | Nivel |
|---|---|
| Las cámaras usan 10 veces menos CPU para las estadísticas; la GPU toma los fotogramas sin copia | Kernel |
| Una tormenta de errores de captura de la cámara ya no inunda el sistema | Kernel |
| Las estadísticas de la cámara se toman sobre la parte visible del fotograma (la exposición y el balance de blancos usaban la esquina superior izquierda) | libcamera |
| Discover: el aviso «sin internet» se cierra solo en cuanto hay red | Entorno |

## Versiones cambiadas

- Kernel `linux-postmarketos-mediatek-mt6785` 6.16.4-r105 → **6.16.4-r109** (parches 0001–0124 → 0001–0128).
- `begonia-support` 0.105.124 → **0.109.128**.
- libcamera r53 → **r59**, COSMIC Camera r6 → **r7**, Discover r53 → **r54**, plasma-mobile — **r50** (nuestra versión). Vea [Qué tocan nuestros cambios](PATCHES.es.md).

## Problemas conocidos

- Con una carga muy alta (unos 2,5 A, por ejemplo dos aplicaciones de cámara a la vez) el nivel de batería puede caer al 0 % en minutos con la batería a medias; el teléfono sigue funcionando y el nivel vuelve tras reiniciar. Corregido en la 0.120.136.
- La brújula puede desviarse mucho (hasta 150°). Corregido en la 0.125.144: a unos 5° de un iPhone.
- La protección térmica solo funciona hasta la primera suspensión profunda: después los sensores de temperatura dejan de leerse, así que no hay limitación de frecuencia ni apagado de emergencia hasta reiniciar. Corregido en la 0.120.136.
- Radio FM con PipeWire: al cabo de un rato el sonido se ralentiza y se convierte en ruido. Corregido en la 0.125.144.1: una nueva aplicación de FM reproduce a través de su propia fuente de PipeWire (comprobado de oído).
- Huella dactilar: el registro de un dedo se detenía tras el primer toque, así que no se podía usar el desbloqueo. Corregido en la 0.126.145.
- A veces el cargador USB PD no acuerda 9 V al arrancar y el teléfono carga a 5 V. Corregido en la 0.126.145.
- Firefox (0.127.146): HEVC pierde más fotogramas que H.264 y VP9; cuando una página cambia la fuente de un vídeo en reproducción, HEVC y VP9 se decodifican por CPU. HEVC corregido en la 0.129.148 (18 de 735 fotogramas); el cambio de fuente es un problema de Firefox, sin corregir.
- Con carga, hacia el 20 %, el nivel de batería podía bajar al 1 % en minutos y el teléfono apagarse (una comprobación de tensión baja leía la tensión diez veces menor); un cargador lo detenía. Corregido en la 0.129.148.
- Huella: la pantalla de bloqueo escuchaba el dedo solo durante sus primeros 30 s. Corregido en la 0.129.148 (aún sin confirmar en pantalla).

## Todavía no funciona

Los 64 MP completos de la cámara principal (el modo del kernel existe desde la 0.123.142; fotos en COSMIC Camera desde la 0.127.146), el micrófono de unos auriculares Bluetooth (HFP; funciona desde la 0.120.136). No se ha probado una conversación telefónica. Detalles: [Estado del hardware](HARDWARE.es.md).
