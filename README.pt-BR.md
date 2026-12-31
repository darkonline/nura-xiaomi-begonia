# Linux (postmarketOS / Nura) no Xiaomi Redmi Note 8 Pro — beta

[English](README.md) · [Русский](README.ru.md) · [Español](README.es.md) · Português (Brasil)

Para quem monta o CheipOS: por favor, me cite como autor.

Uma build não oficial do [postmarketOS](https://postmarketos.org) (Nura) para o **Redmi Note 8 Pro (begonia, MediaTek Helio G90T / MT6785)**: um kernel mainline 6.16.4 com cerca de cem patches e a interface Plasma Mobile.

<p align="center">
  <img src="docs/images/home.jpg" width="30%" alt="Tela inicial">
  <img src="docs/images/apps.jpg" width="30%" alt="Aplicativos">
  <img src="docs/images/about.jpg" width="30%" alt="Sobre o sistema">
</p>

## O que funciona

| | |
|---|---|
| **Básico** | Tela e touch ✅ · GPU ✅ · CPU e proteção térmica 🟡 → ✅ 0.120.136 · Bateria ✅ · Carga ✅ · Carga rápida 🟡 → ✅ 0.126.145 · Suspensão profunda ✅ |
| **Sem fio** | Wi-Fi ✅ · Bluetooth ✅ · LTE e SMS ✅ · Dados móveis 🟡 · Chamadas ⏳ · GPS ✅ · NFC ✅ · Rádio FM 🟡 → ✅ 0.125.144.1 · Infravermelho ✅ |
| **Áudio** | Alto-falante ✅ · Fone de chamada ✅ · Fones de ouvido ✅ · Microfones ✅ |
| **Sensores** | Movimento ✅ · Luz ✅ · Proximidade ✅ · Bússola 🟡 → ✅ 0.125.144 · Impressão digital 🟡 → ✅ 0.126.145 |
| **Câmeras** | Principal 🟡 · Ultra-wide ✅ · Macro ✅ · Profundidade 🟡 · Frontal ✅ · Flash ✅ |
| **Outros** | Decodificação de vídeo 🟡 · USB e OTG ✅ · Cartão SD ✅ · NPU 🟡 |

✅ funciona · 🟡 em parte · ❌ não funciona · ⏳ não testado · **🟡 → ✅ 0.120.136** — em parte na beta 0.109.128, funciona desde a versão indicada (código-fonte, ainda sem imagens). O que «em parte» quer dizer, item por item: **[Estado do hardware](docs/HARDWARE.pt-BR.md)**.

Depois da beta 0.109.128 (ainda sem imagens): o microfone de fones Bluetooth (HFP), a proteção térmica após a suspensão profunda, fotos de 16 MP e foco por toque — 0.120.136; a variante de painel Tianma — 0.121.140; redes neurais no processador de IA — 0.123.142; o modo retrato — 0.124.143; a bússola — 0.125.144; o rádio FM com um novo app — 0.125.144.1; desbloqueio por digital e USB PD na inicialização — 0.126.145; H.264, HEVC e VP9 por hardware no Firefox, apps baseados no mpv, fotos de 64 MP, desligamento com o carregador conectado, configurações de tela que cabem na tela — 0.127.146; USSD, o app Neural Camera, uma trava de rotação que se mantém quando a tela volta, apps para celular primeiro no Discover, o processador de IA duas vezes mais rápido — 0.129.148. Cada versão em detalhe: **[Registro de mudanças](CHANGELOG.pt-BR.md)**.

**[O que nossos patches mudam](docs/PATCHES.pt-BR.md)** · **[Novidades desde a 0.105.124](docs/WHATS-NEW.pt-BR.md)**

## Instalação

**[Guia de instalação](docs/INSTALL.pt-BR.md)**: fastboot, três comandos. Antes de instalar, você precisa do bootloader desbloqueado e da MIUI 12.5 no aparelho.

## Wi-Fi, Bluetooth, FM

Como funcionam e onde está o código: **[Wi-Fi, Bluetooth e rádio FM](docs/WIFI-BT-FM.pt-BR.md)**.

## Estrutura do repositório

| Caminho | Conteúdo |
|---|---|
| `docs/` | Documentação (EN/RU/ES/PT-BR) |
| `sources/kernel/` | Pacote do kernel: APKBUILD, configuração, patches sobre o 6.16.4 |
| `sources/extmod/` | Módulos fora da árvore (Wi-Fi/BT/FM/GPS da MediaTek, modem CCCI, amplificador TFA98xx) |
| `sources/begonia-support/` | O pacote com os serviços do sistema |
| `sources/begonia-config/` | Serviços, scripts e configurações (código do pacote `begonia-support`) |
| `sources/begonia-wifi/` | Ferramentas e serviços de Wi-Fi/BT/FM (`wmt_tool`, `bt_bridge`, `fm_tool`, o código do app de FM) |
| `sources/begonia-modem/` | Substitutos abertos dos daemons do modem da MediaTek (`md_fsd`, `md_rpcd`, `ccci_mdinit`) |
| `sources/begonia-gps/` | GNSS: o `mnld` original em um chroot, ponte NMEA para o GeoClue |
| `sources/begonia-audio/` | ALSA UCM para a placa de som |
| `sources/begonia-fp/` | Serviço de impressão digital (roda o app confiável FPC original) e o driver do libfprint |
| `sources/begonia-vcodec/` | Serviço de decodificação de vídeo por hardware (o `vpud` original em um chroot) |
| `sources/begonia-vpu/` | Processador de IA: ferramentas da VPU e da NPU (redes neurais, fora da imagem) e o app Neural Camera |
| `sources/begonia-camera/` | Modo retrato do COSMIC Camera e a opção do módulo para 64 MP (fora da imagem) |
| `sources/packages/` | Nossas versões de pacotes do Nura/Alpine: ModemManager, libcamera, COSMIC Camera, Mesa, ffmpeg, libfprint, iio-sensor-proxy (bússola), Discover, Plasma Mobile, kscreen, KWin, o app de rádio FM, o app Neural Camera e outros |

O que cada caminho contém e como compilar: [sources/README.md](sources/README.md) (em inglês).

As imagens e os pacotes `.apk` ficam em [Releases](../../releases).

## Componentes proprietários

A versão inclui firmware original tirado da partição `vendor` da MIUI: para o chip Wi-Fi/BT/FM, o amplificador do alto-falante, o daemon GNSS `mnld` e o daemon de vídeo `vpud` (bibliotecas Android de 32 bits, rodando em um chroot). Ele pertence à MediaTek, à Xiaomi e à NXP. É redistribuído como está; não concedemos nenhuma licença sobre ele. O código deste repositório está sob as licenças dos projetos de onde vem: GPL-2.0 para o kernel e os módulos, MIT para o resto, salvo indicação em contrário.

As bibliotecas NeuroPilot do processador de IA (MediaTek) não estão na versão: as ferramentas da NPU no código-fonte as pegam de um backup do seu próprio aparelho.

**A imagem não contém dados próprios de nenhum aparelho: calibração de rádio, endereços MAC, IMEI.** Na primeira inicialização o sistema os copia das partições do seu próprio aparelho, somente leitura.

## Sem garantia

A instalação apaga seus dados. Um erro ao gravar pode deixar o aparelho inutilizável. Você faz isso por sua conta e risco.
