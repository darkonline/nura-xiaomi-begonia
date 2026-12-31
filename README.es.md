# Linux (postmarketOS / Nura) en el Xiaomi Redmi Note 8 Pro — beta

[English](README.md) · [Русский](README.ru.md) · Español · [Português (Brasil)](README.pt-BR.md)

A quienes construyen CheipOS: por favor, menciónenme como autor.

Una compilación no oficial de [postmarketOS](https://postmarketos.org) (Nura) para el **Redmi Note 8 Pro (begonia, MediaTek Helio G90T / MT6785)**: un kernel mainline 6.16.4 con un centenar de parches y el entorno Plasma Mobile.

<p align="center">
  <img src="docs/images/home.jpg" width="30%" alt="Pantalla de inicio">
  <img src="docs/images/apps.jpg" width="30%" alt="Aplicaciones">
  <img src="docs/images/about.jpg" width="30%" alt="Acerca del sistema">
</p>

## Qué funciona

| | |
|---|---|
| **Básico** | Pantalla y táctil ✅ · GPU ✅ · CPU y protección térmica 🟡 → ✅ 0.120.136 · Batería ✅ · Carga ✅ · Carga rápida 🟡 → ✅ 0.126.145 · Suspensión profunda ✅ |
| **Inalámbrico** | Wi-Fi ✅ · Bluetooth ✅ · LTE y SMS ✅ · Datos móviles 🟡 · Llamadas ⏳ · GPS ✅ · NFC ✅ · Radio FM 🟡 → ✅ 0.125.144.1 · Infrarrojos ✅ |
| **Audio** | Altavoz ✅ · Auricular de llamada ✅ · Auriculares ✅ · Micrófonos ✅ |
| **Sensores** | Movimiento ✅ · Luz ✅ · Proximidad ✅ · Brújula 🟡 → ✅ 0.125.144 · Huella dactilar 🟡 → ✅ 0.126.145 |
| **Cámaras** | Principal 🟡 · Gran angular ✅ · Macro ✅ · Profundidad 🟡 · Frontal ✅ · Flash ✅ |
| **Otros** | Decodificación de vídeo 🟡 · USB y OTG ✅ · Tarjeta SD ✅ · NPU 🟡 |

✅ funciona · 🟡 en parte · ❌ no funciona · ⏳ sin probar · **🟡 → ✅ 0.120.136** — en parte en la beta 0.109.128, funciona desde la versión indicada (código fuente, aún sin imágenes). Qué significa «en parte», punto por punto: **[Estado del hardware](docs/HARDWARE.es.md)**.

Después de la beta 0.109.128 (aún sin imágenes): el micrófono de los auriculares Bluetooth (HFP), la protección térmica tras la suspensión profunda, las fotos de 16 MP y el enfoque táctil — 0.120.136; la variante de panel Tianma — 0.121.140; redes neuronales en el procesador de IA — 0.123.142; el modo retrato — 0.124.143; la brújula — 0.125.144; la radio FM con una nueva aplicación — 0.125.144.1; el desbloqueo por huella y USB PD al arrancar — 0.126.145; H.264, HEVC y VP9 por hardware en Firefox, aplicaciones basadas en mpv, fotos de 64 MP, apagado con el cargador conectado, ajustes de pantalla que caben en la pantalla — 0.127.146; USSD, la aplicación Neural Camera, un bloqueo de rotación que se mantiene al volver a encender la pantalla, aplicaciones para teléfono primero en Discover, el procesador de IA el doble de rápido — 0.129.148. Cada versión al detalle: **[Registro de cambios](CHANGELOG.es.md)**.

**[Qué cambian nuestros parches](docs/PATCHES.es.md)** · **[Novedades desde la 0.105.124](docs/WHATS-NEW.es.md)**

## Instalación

**[Guía de instalación](docs/INSTALL.es.md)**: fastboot, tres comandos. Antes de instalar necesita el cargador de arranque desbloqueado y MIUI 12.5 en el teléfono.

## Wi-Fi, Bluetooth, FM

Cómo funcionan y dónde está el código: **[Wi-Fi, Bluetooth y radio FM](docs/WIFI-BT-FM.es.md)**.

## Estructura del repositorio

| Ruta | Contenido |
|---|---|
| `docs/` | Documentación (EN/RU/ES/PT-BR) |
| `sources/kernel/` | Paquete del kernel: APKBUILD, configuración, parches sobre 6.16.4 |
| `sources/extmod/` | Módulos fuera del árbol (Wi-Fi/BT/FM/GPS de MediaTek, módem CCCI, amplificador TFA98xx) |
| `sources/begonia-support/` | El paquete con los servicios del sistema |
| `sources/begonia-config/` | Servicios, scripts y configuraciones (código del paquete `begonia-support`) |
| `sources/begonia-wifi/` | Herramientas y servicios de Wi-Fi/BT/FM (`wmt_tool`, `bt_bridge`, `fm_tool`, el código de la aplicación de FM) |
| `sources/begonia-modem/` | Sustitutos abiertos de los demonios del módem de MediaTek (`md_fsd`, `md_rpcd`, `ccci_mdinit`) |
| `sources/begonia-gps/` | GNSS: el `mnld` de fábrica en un chroot, puente NMEA hacia GeoClue |
| `sources/begonia-audio/` | ALSA UCM para la tarjeta de sonido |
| `sources/begonia-fp/` | Servicio de huella dactilar (ejecuta la aplicación de confianza FPC de fábrica) y el driver de libfprint |
| `sources/begonia-vcodec/` | Servicio de decodificación de vídeo por hardware (el `vpud` de fábrica en un chroot) |
| `sources/begonia-vpu/` | Procesador de IA: herramientas de la VPU y de la NPU (redes neuronales, no incluidas en la imagen) y la aplicación Neural Camera |
| `sources/begonia-camera/` | Modo retrato de COSMIC Camera y la opción del módulo para 64 MP (no incluidos en la imagen) |
| `sources/packages/` | Nuestras versiones de paquetes de Nura/Alpine: ModemManager, libcamera, COSMIC Camera, Mesa, ffmpeg, libfprint, iio-sensor-proxy (brújula), Discover, Plasma Mobile, kscreen, KWin, la aplicación de radio FM, la aplicación Neural Camera y otros |

Qué contiene cada ruta y cómo compilarla: [sources/README.md](sources/README.md) (en inglés).

Las imágenes y los paquetes `.apk` están en [Releases](../../releases).

## Componentes propietarios

La versión incluye firmware de fábrica tomado de la partición `vendor` de MIUI: para el chip Wi-Fi/BT/FM, el amplificador del altavoz, el demonio GNSS `mnld` y el demonio de vídeo `vpud` (bibliotecas de Android de 32 bits, ejecutadas en un chroot). Pertenece a MediaTek, Xiaomi y NXP. Se redistribuye tal cual; no otorgamos ninguna licencia sobre él. El código de este repositorio está bajo las licencias de los proyectos de los que procede: GPL-2.0 para el kernel y los módulos, MIT para el resto salvo que se indique otra cosa.

Las bibliotecas NeuroPilot del procesador de IA (MediaTek) no están en la versión: las herramientas de la NPU del código fuente las toman de una copia de seguridad de su propio teléfono.

**La imagen no contiene datos propios de ningún teléfono: calibración de radio, direcciones MAC ni IMEI.** En el primer arranque el sistema los copia de las particiones de su propio teléfono, en modo de solo lectura.

## Sin garantía

La instalación borra sus datos. Un error al flashear puede dejar el teléfono inservible. Lo hace bajo su propia responsabilidad.
