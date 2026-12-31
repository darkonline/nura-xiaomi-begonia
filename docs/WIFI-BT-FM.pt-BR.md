# Wi-Fi, Bluetooth e rádio FM no MT6785 (begonia)

[English](WIFI-BT-FM.md) · [Русский](WIFI-BT-FM.ru.md) · [Español](WIFI-BT-FM.es.md) · Português (Brasil)

Este documento explica como o Wi-Fi, o Bluetooth e o rádio FM funcionam na beta e onde está o código. É para quem quiser levar este trabalho para outro kernel, outra distribuição ou outro aparelho com MT6785.

## Resumo

| | Estado |
|---|---|
| Wi-Fi 2,4/5 GHz (802.11ac), cliente | ✅ |
| Ponto de acesso | ✅ (sem cliente ao mesmo tempo) |
| Wake-on-WLAN durante a suspensão | ✅ |
| Recuperação depois de uma falha do chip | ✅ (~9 s, sem reiniciar) |
| Bluetooth (BR/EDR, LE), A2DP, AVRCP | ✅ |
| Voz de fones Bluetooth (HFP: CVSD, mSBC) | ✅ desde a 0.120.136 (não está nas imagens da 0.109.128) |
| Rádio FM: sintonia, busca de estações | ✅ |
| Som do rádio FM com PipeWire | ✅ desde a 0.125.144.1 (na 0.109.128 fica lento e vira ruído depois de um tempo) |
| RDS: nome da estação, RadioText, tipo de programa | ✅ desde a 0.125.144.1, em estações que transmitem RDS (na 0.109.128 o nome nem sempre chega) |

Tudo roda sobre o kernel **6.16.4** (mainline mais patches), sem Android e sem os daemons fechados da MediaTek. Só o firmware do chip continua fechado: ele é carregado no próprio chip e não roda na CPU do aparelho.

## Como tudo se encaixa

No MT6785, Wi-Fi, Bluetooth, FM e GNSS são um único bloco, o **CONNSYS** (o chip combo MT6631 mais um subsistema no SoC). No Android ele é controlado por drivers da MediaTek e daemons fechados. Não existe driver mainline para ele.

```
               espaço do usuário
 NetworkManager      BlueZ            Rádio FM (Kirigami)
      │                │                    │
   nl80211        hci_vhci ◄── bt_bridge    fm_tool
      │                          │          │
 wlan_drv_gen4m      bt_drv (/dev/stpbt)  fmradio_drv (/dev/fm)
      │                          │          │
 wmt_chrdev_wifi ────────── wmt_drv (WMT: energia, patches, STP) ── wmt_tool launcher
      │                          │
   connadp                    btif_drv (canal tipo UART para o CONNSYS)
                              kernel Linux
```

### Módulos do kernel (fora da árvore, compilados junto com o pacote do kernel)

| Módulo | Origem | Função |
|---|---|---|
| `btif_drv` | BSP da MTK (`MTK_kernel_modules`) | Canal BTIF para o CONNSYS |
| `connadp` | BSP da MTK | Adaptador de plataforma: clocks, EMI |
| `wmt_drv` | BSP da MTK | WMT: ligar o CONNSYS, carregar os patches ROM/RAM, o protocolo STP, reset do chip |
| `wmt_chrdev_wifi` | BSP da MTK | Liga o Wi-Fi quando o driver pede |
| `wlan_drv_gen4m_6785` | BSP da MTK (gen4m) | Driver de Wi-Fi, cfg80211/nl80211 |
| `bt_drv_6785` | BSP da MTK | `/dev/stpbt`: HCI sobre STP |
| `fmradio_drv` | BSP da MTK | `/dev/fm`: o sintonizador MT6631, RDS |
| `gps_drv` | BSP da MTK | `/dev/stpgps` (para o GNSS) |

As principais mudanças no port para o 6.16:

- A energia do CONNSYS passa pelo **domínio de energia do mainline** (`pm_runtime`) em vez de escritas diretas nos registradores do SPM. Os bits de proteção do barramento foram conferidos com os originais.
- **PMIC**: os modos LP e o clkbuf são funções vazias. Não há escritas diretas no PMIC; o sistema original também não alterna o XO_WCN.
- O BTIF não trava mais quando o dispositivo não existe.
- gen4m:
  - nosso próprio `plat_priv.c` e uma função vazia para o WEXT;
  - corrigido o deslocamento do evento de inicialização (RXD 16);
  - o firmware entra no modo WoW a partir de um notificador de PM;
  - a lista completa de AKM no modo AP (WPA2/WPA3, PSK-SHA256);
  - o papel de AP é criado em `wlan0`;
  - sem deadlock do rtnl ao mudar o domínio regulatório.
- FM: o back end `CONNSYS_I2S` alimenta o `Capture_2` no driver de som do MT6785 (patch do kernel 0054); o log de depuração é ajustado pelo parâmetro `dbg_level`.

### Árvore de dispositivos

Patches `0026`, `0027` e `0070` do pacote do kernel:

- memória reservada para o consys (4 MB) e o wifi (6 MB);
- os nós `btif`, `consys` e `wifi` da árvore de dispositivos original;
- o regulador VCN33_1 fixo em 3,3 V, como no original;
- os pinos do LNA do GPS.

### Espaço do usuário (substitutos abertos dos daemons da MediaTek)

- **`wmt_tool`** substitui os fechados `wmt_loader` e `wmt_launcher`. O protocolo foi reconstruído a partir do código do kernel e desmontando os binários originais. Ele envia ioctls para `/dev/wmtdetect` (id do chip → inicialização do hardware → inicialização dos módulos) e depois para `/dev/stpwmt`: o modo STP, o `WMT_SOC.cfg` e as listas de patches ROM e MCU. O daemon responde aos pedidos `srh_patch` / `srh_rom_patch` do kernel.
- **`bt_bridge`** liga `/dev/stpbt` a `/dev/vhci`, assim o BlueZ vê um controlador HCI comum. Ao iniciar, a ponte define o endereço a partir da NVRAM e envia o comando original `0xFC7A` (tempo para dormir). Sem esse comando o Bluetooth impede o CONNSYS de dormir. Desde a 0.120.136 a ponte também leva a voz dos fones: o MT6631 não envia SCO por HCI, ele troca a voz pela memória do CONNSYS, que o kernel expõe como o dispositivo de som «BTCVSD» (`hw:0,8`); enquanto há um link síncrono, a ponte passa a voz entre esse dispositivo e os pacotes SCO que o BlueZ espera (CVSD e mSBC).
- **`fm_tool`** é a ferramenta de sintonia, busca e RDS sobre `/dev/fm`. Desde a 0.125.144.1 ela mesma monta o RadioText e o tipo de programa a partir dos grupos RDS brutos. O app Rádio FM (`begonia-fm-radio`: Kirigami, pacote próprio desde a 0.125.144.1, código em `fmapp/`) roda sobre o `fm_tool daemon`. O som passa pelo PipeWire: uma fonte ALSA da captura de FM e um nó `pw-loopback` chamado `begonia-fm`. Mantenha esse nome em ASCII: com outros caracteres o pw-loopback 1.6 perde todas as propriedades, e o WirePlumber liga o microfone nele.
- **serviços do systemd**:
  - `begonia-wmt` — os módulos e o `wmt_tool launcher`;
  - `begonia-wifi` — a NVRAM e a ativação do Wi-Fi;
  - `begonia-bt`;
  - `begonia-regdom` — o domínio regulatório do Wi-Fi pelo país da rede celular.

### Dados necessários que não estão no código

| Arquivo | Origem | Na versão publicada |
|---|---|---|
| `soc1_0_ram_{mcu,wifi,bt}_2a_1_hdr.bin`, `soc1_0_patch_mcu_2a_1_hdr.bin`, `WIFI_RAM_CODE_soc1_0_2a_1.bin`, `WMT_SOC.cfg`, `wifi.cfg` | partição `vendor` da MIUI (`/vendor/firmware`) | no pacote `begonia-support-firmware` |
| `mt6631_fm_v1_patch.bin`, `mt6631_fm_v1_coeff.bin`, `fm_cust.cfg` | `vendor` da MIUI | no pacote `begonia-support-firmware` |
| NVRAM `WIFI` (calibração, MAC), `BT_Addr` | a partição `nvdata` do **seu** aparelho | **não**: copiados na primeira inicialização (`begonia-import`) |

O `wifi.cfg` tem duas linhas a mais: `Wow 1` (Wake-on-WLAN) e `RegP2pMode 0` (ponto de acesso em `wlan0`).

## Código-fonte

- Módulos e ferramentas:
  - [`sources/extmod`](../sources/extmod) — o arquivo do qual o pacote do kernel compila os módulos;
  - [`sources/begonia-wifi`](../sources/begonia-wifi) — `wmt_tool`, `bt_bridge`, `fm_tool`, os serviços e o app de FM (`fmapp/`, compilado por [`sources/packages/begonia-fm-radio`](../sources/packages/begonia-fm-radio)).
- Patches do kernel: [`sources/kernel`](../sources/kernel).
- O código do BSP de onde o port partiu:
  - [MiCode/MTK_kernel_modules](https://github.com/MiCode/MTK_kernel_modules) (branch `bsp-warhol-w-oss`);
  - [MiCode/MTK_kernel_device_modules](https://github.com/MiCode/MTK_kernel_device_modules);
  - o [kernel publicado da Xiaomi para o begonia](https://github.com/MiCode/Xiaomi_Kernel_OpenSource) (Android 11).

## Portar para outro aparelho com MT6785

Muito provavelmente você vai precisar de:

1. os nós `consys`/`btif`/`wifi` da árvore de dispositivos e as reservas de memória da árvore de dispositivos original do seu aparelho;
2. o firmware da partição `vendor` dele;
3. os arquivos de NVRAM `WIFI` e `BT_Addr` do `nvdata` dele.

Os módulos e as ferramentas são comuns ao MT6785.
