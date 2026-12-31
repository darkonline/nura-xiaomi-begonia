# Instalación de la beta 0.109.128

[English](INSTALL.md) · [Русский](INSTALL.ru.md) · Español · [Português (Brasil)](INSTALL.pt-BR.md)

> **Esto es una beta.** La instalación borra todo lo que hay en el teléfono. Siga adelante solo si está preparado para volver a Android flasheando MIUI por fastboot. Una instalación limpia desde estas imágenes no se ha probado de principio a fin (vea [problemas conocidos](#problemas-conocidos)). Si algo sale mal, abra un Issue.

## Qué necesita

- Un **Redmi Note 8 Pro (begonia)** con el **cargador de arranque desbloqueado**: de forma oficial con Mi Unlock, o con [mtkclient](https://github.com/bkerler/mtkclient).
- **MIUI 12.5 (Android 11) en el teléfono antes de instalar.** El sistema depende de lo que MIUI deja en el teléfono: el cargador de arranque, el firmware del módem y las particiones de calibración. Probado con V12.5.3.0.RGGRUXM.
- Un PC con Linux, macOS o Windows, y `fastboot` (Android platform-tools).
- `vbmeta.img` de la **ROM fastboot oficial de MIUI** para su región. Está en la carpeta `images` del archivo.
- De la versión publicada: `boot.img`, `begonia-0.109.128-rootfs.img.zst` y `SHA256SUMS`.
- `zstd` para descomprimir (Linux: el paquete `zstd`; Windows: [zstd](https://github.com/facebook/zstd/releases) o 7-Zip-zstd).

## Antes de empezar: copia de seguridad (muy recomendable)

Las particiones `nvram`, `nvdata`, `nvcfg`, `persist`, `proinfo`, `protect1` y `protect2` guardan **datos únicos de su teléfono**: IMEI, direcciones MAC y calibración de radio. La instalación no las toca. Pero si alguna vez se dañan, no hay de dónde recuperarlas. Haga una copia con mtkclient:

```bash
python3 mtk.py r nvram,nvdata,nvcfg,persist,proinfo,protect1,protect2 nvram.bin,nvdata.bin,nvcfg.bin,persist.bin,proinfo.bin,protect1.bin,protect2.bin
```

Guarde la copia en dos sitios.

## Nunca haga esto

- **Nunca vuelva a bloquear el cargador de arranque** (`fastboot flashing lock`, o «clean all and lock» en MiFlash). Con un sistema que no es el de fábrica eso deja el teléfono inservible, y solo BROM puede recuperarlo.
- No flashee ni borre ninguna partición aparte de `boot`, `userdata` y `vbmeta`.

## Instalación

1. Compruebe los archivos:
   ```bash
   sha256sum -c SHA256SUMS
   ```
2. Descomprima la imagen del sistema:
   ```bash
   zstd -d begonia-0.109.128-rootfs.img.zst
   ```
3. Ponga el teléfono en modo fastboot: apáguelo y mantenga **Volumen abajo + Encendido** hasta que aparezca el conejo de FASTBOOT. Conecte el cable y compruebe:
   ```bash
   fastboot getvar product
   ```
   Debe decir `product: begonia`.
4. Flashee el sistema en `userdata`. Esto borra todos los datos de Android:
   ```bash
   fastboot flash userdata begonia-0.109.128-rootfs.img
   ```
5. Flashee el kernel:
   ```bash
   fastboot flash boot boot.img
   ```
6. Desactive la verificación de firmas. Sin esto el teléfono entra en un bucle de arranque:
   ```bash
   fastboot --disable-verity --disable-verification flash vbmeta vbmeta.img
   ```
7. Reinicie el teléfono:
   ```bash
   fastboot reboot
   ```

El primer arranque tarda más de lo normal, hasta 2–3 minutos. Durante él el sistema crece hasta ocupar toda la partición y copia la calibración de radio (vea más abajo).

## Primer inicio de sesión

- Usuario **`user`**, contraseña (PIN) **`147147`**. **Cámbiela enseguida:** ejecute `passwd` en el terminal (QMLKonsole).
- Idioma: Ajustes → Idioma y región.
- Por USB el teléfono aparece como una tarjeta de red: `ssh user@172.16.42.1`.
- Para copiar archivos desde el PC, cambie el USB al modo de archivos (MTP): la aplicación «Modo USB» o el botón de ajustes rápidos → «Transferencia de archivos». Entonces el teléfono deja de ser una tarjeta de red; la tarjeta SD aparece como un segundo almacenamiento. Para volver: «Red con un ordenador». Lo mismo desde un terminal:

   ```bash
   gdbus call --system --dest com.meego.usb_moded --object-path /com/meego/usb_moded --method com.meego.usb_moded.set_mode mtp_ffs_mode
   ```

   Para volver a la red: el mismo comando con `developer_mode`.

## Qué hace el primer arranque

El servicio `begonia-import` **solo lee** las particiones que dejó MIUI y copia de ellas a `/var/lib`:

- la calibración y las direcciones MAC de Wi-Fi y Bluetooth (`nvdata`);
- la NVRAM del módem (`nvdata`, `protect1`, `protect2`) y la configuración del módem (`vendor`);
- el archivo del GPS (`nvdata`);
- el programa del lector de huellas (`vendor`; forma parte del firmware del teléfono y no se distribuye en la imagen).

No se escribe nada en esas particiones. Sus datos (IMEI, MAC) no están en la imagen: cada teléfono tiene los suyos. Si el servicio no encuentra una partición (por ejemplo, porque se borró), lo dice en el registro: `journalctl -u begonia-import`. Para ejecutarlo de nuevo: `sudo /usr/lib/begonia-import/begonia-import.sh --force`.

## Red móvil

Para LTE el módem necesita el nombre del punto de acceso (APN) de su operador. A mano se configura así:

```bash
sudo mmcli -m any --3gpp-set-initial-eps-bearer-settings="apn=internet,ip-type=ipv4v6"
```

Normalmente no hace falta: una vez por SIM, el servicio `begonia-apn` busca el APN del operador de la SIM en la base de datos mobile-broadband-provider-info y lo configura. Configúrelo a mano si el operador no está en la base de datos o el APN es incorrecto; sustituya `internet` por el APN de su operador. Los datos móviles se configuran en Ajustes → Red móvil → Puntos de acceso.

## Actualizaciones

- **Nunca ejecute `sudo apk upgrade -a`.** Sustituye nuestro kernel y nuestros paquetes por las versiones del repositorio de postmarketOS, y pierde el Wi-Fi, el módem, la suspensión y las cámaras.
- Un `sudo apk upgrade` normal es seguro mientras el repositorio de postmarketOS no tenga un paquete `linux-postmarketos-mediatek-mt6785` más nuevo que `6.16.4-r109`. Compruébelo antes de actualizar: `apk version linux-postmarketos-mediatek-mt6785`.
- Las nuevas versiones beta se publican aquí, como imágenes y paquetes `.apk`. Instale los paquetes con `sudo apk add --allow-untrusted <archivo>.apk`. Los paquetes de la 0.109.128 están compilados para Nura v26.12. Desde la 0.105.124, descargue todos los `.apk` de la versión en una carpeta e instálelos juntos: `sudo apk add --allow-untrusted *.apk`, y luego reinicie. No los instale sobre la 0.78 (v26.06): para pasar desde la 0.78 hace falta una instalación limpia desde las imágenes.

## Problemas conocidos

- Una instalación limpia desde estas imágenes no se ha probado de principio a fin. Los paquetes en sí (el kernel y los servicios) funcionan en el teléfono del desarrollador, y la imagen se construye con los mismos paquetes.
- En el registro de arranque aparecen unas 10 líneas `mtk-iommu ... fault`: la pantalla todavía está leyendo la imagen del cargador de arranque. Son inofensivas.
- A veces el cargador USB PD no acuerda 9 V al arrancar y el teléfono carga a 5 V. Vuelva a conectar el cable. Corregido en la 0.126.145.
- Si el teléfono se encendió al conectar un cargador, muestra la pantalla de carga. Para arrancar el sistema, mantenga pulsado el botón de encendido 2 s. Aún no hay pantalla de arranque: durante unos 20 s después del logotipo del cargador de arranque la pantalla queda negra con la retroiluminación encendida. Es normal.
- El panel de modo USB del sistema desaparece justo después de conectar el cable; cambie el modo con la aplicación o el botón «Modo USB».
- Discover: la página «Todo el catálogo» muestra al principio solo unas pocas aplicaciones; la lista completa está en «Todo el catálogo → Más».
- La página de ajustes de pantalla no cabe en la pantalla; el brillo automático tiene su propio botón de ajustes rápidos. Corregido en la 0.127.146.
- Con una carga muy alta (unos 2,5 A, por ejemplo dos aplicaciones de cámara a la vez) el nivel de batería puede caer al 0 % en minutos con la batería a medias. El teléfono sigue funcionando; el nivel vuelve tras reiniciar. Corregido en la 0.120.136.
- SSH está activado y abierto en todas las redes, Wi-Fi incluida, con la contraseña `147147`. **Cambie la contraseña antes de conectarse a una Wi-Fi**, o desactive SSH: `sudo systemctl disable --now sshd`.

## Volver a Android

Flashee la ROM fastboot oficial de MIUI con MiFlash en modo **«clean all»** (no «clean all and lock»), o con `flash_all.sh` / `flash_all.bat` (no `flash_all_lock`).
