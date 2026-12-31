# Estado do hardware — 0.129.148

[English](HARDWARE.md) · [Русский](HARDWARE.ru.md) · [Español](HARDWARE.es.md) · Português (Brasil)

Legenda: ✅ funciona · 🟡 funciona em parte · ❌ não funciona ou não foi feito · ⏳ não testado. Estado da última versão, 0.129.148. «Desde a 0.120.136» e afins marcam o que mudou depois da beta 0.109.128; as mudanças de cada versão estão no [registro de mudanças](../CHANGELOG.pt-BR.md).

Tudo o que vem abaixo foi testado em um só aparelho: um Redmi Note 8 Pro (begonia), variante global/russa, com MIUI 12.5 (Android 11) antes da instalação. Outras unidades podem ser diferentes. Por favor, relate em Issues.

## Básico

| Dispositivo | Estado | Detalhes |
|---|---|---|
| Tela, luz de fundo, touch — painel CSOT (DSI), luz de fundo TI LM36274, touch Novatek NT36672A | ✅ | Painel CSOT. Desde a 0.121.140 o firmware do touch e a configuração do painel seguem o painel informado pelo bootloader, então a variante Tianma usa a mesma imagem (touch e tela conferidos em um aparelho com Tianma por um testador do port do Cheip OS). Outros painéis não foram testados |
| GPU — ARM Mali-G76 MC4 | ✅ | Panfrost. Frequência limitada a 806 MHz, como no sistema original para o G90T |
| Botões (teclas do PMIC MT6359, teclado MT6779), motor de vibração | ✅ | |
| CPU MediaTek Helio G90T (MT6785T): 2× Cortex-A76 + 6× Cortex-A55 — ajuste de frequência, repouso | ✅ | 8 núcleos, a frequência acompanha a carga; repouso dos núcleos (cpu-off) |
| Proteção térmica — LVTS (MT6785) | ✅ | 8 sensores, limitação a partir de 75 °C, como no original. 20 min de carga total nos 8 núcleos durante a carga: núcleos em 76–78 °C, bateria no máximo a 41 °C. Problema conhecido na 0.109.128: depois da primeira suspensão profunda os sensores param de ser lidos, então a limitação e o desligamento de emergência só funcionam até ali — corrigido na 0.120.136 |
| Nível da bateria — medidor de carga MT6359P | ✅ | Porcentagem, tensão, temperatura. Perfil de bateria original. Problema conhecido na 0.109.128: com uma carga muito alta (cerca de 2,5 A) o nível mostrado podia cair a 0 % em minutos com a bateria pela metade — corrigido na 0.120.136 (o nível volta à carga medida). Desde a 0.120.136: abaixo de 3,25 V a CPU e abaixo de 3,1 V a GPU ficam mais lentas, como no original. Desde a 0.121.140: na descarga o nível cai no ritmo real (podia cair até duas vezes mais rápido) Desde a 0.129.148: sob carga, por volta de 20 %, o nível não cai mais para 1 % até desligar o celular (uma verificação de tensão baixa lia a tensão dez vezes menor; só um carregador parava isso). |
| Carga — MediaTek MT6360 (carregador, Type-C/PD) | ✅ | Correntes da árvore de dispositivos original: porta do PC 0,5 A; carregador de tomada/PD até 2 A de entrada, 1,8 A de carga |
| └ Carga rápida de 18 W | ✅ | USB PD 9 V / 3 A: o contrato e o segundo carregador (Qualcomm SMB1351) funcionam, com as regras de corrente originais; o segundo carregador para como no original (quando a corrente do carregador principal cai para 0,75 A; acima de 80 % só o principal). Medido na 0.126.145 com um carregador PD de 45 W: a partir de 29 % a bateria recebe 3,3 A a 4,33 V ≈ 14,5 W (cerca de 1 % por minuto), ≈ 16 W do carregador (uma estimativa). PE+ (carregadores MediaTek Pump Express) não foi feito. PD na inicialização: desde a 0.126.145 negocia 9 V (antes o aparelho às vezes ficava em 5 V) |
| └ Tensão de fim de carga | ✅ | 4,33 V — o degrau mais baixo da regra original (o sistema original baixa de 4,39 para 4,33 V conforme a bateria se desgasta; o número de ciclos de uma bateria usada não é conhecido, então se usa o degrau mais suave). Mais alta só com uma build própria |
| Tela de carga com o aparelho desligado | ✅ | Como no original: porcentagem e animação. Segure o liga/desliga por 2 s para iniciar; ao desconectar o carregador o aparelho desliga |
| Suspensão | ✅ | Suspensão profunda ≈ 13–16 mA com Wi-Fi, Bluetooth e modem ligados. Suspensão automática 20 s depois que a tela apaga |
| └ Despertar pela rede | ✅ | Wake-on-WLAN do Wi-Fi: conexões de entrada acordam o aparelho |
| └ Alarme durante a suspensão | ✅ | O KClock acorda o aparelho |
| Desligar, reiniciar | ✅ | Inclusive `reboot bootloader` e `reboot recovery`. Desde a 0.127.146 o desligamento segue o kernel do fabricante: com o carregador conectado o aparelho volta para a tela de carga |
| Relógio de tempo real — RTC do MT6359P | ✅ | |
| Logs de falhas (pstore) | ✅ | Depois de uma falha: `/var/lib/pstore-archive/` |

## Conectividade

| Dispositivo | Estado | Detalhes |
|---|---|---|
| Wi-Fi 2,4/5 GHz — MediaTek MT6631 (CONNSYS) | ✅ | Conexão, economia de energia, recuperação depois de uma falha do chip. Detalhes: [Wi-Fi, Bluetooth, FM](WIFI-BT-FM.pt-BR.md) |
| └ Ponto de acesso | ✅ | O ponto de acesso padrão do Plasma/NetworkManager. Enquanto está ligado, não há Wi-Fi como cliente |
| Bluetooth — MediaTek MT6631 | ✅ | Busca, pareamento, fones A2DP, AVRCP, mouse |
| └ Microfone de fones e chamadas (HFP) | ✅ desde a 0.120.136 | Neste chip a voz do Bluetooth passa pela memória do chip de conectividade, não pelo HCI (BT-CVSD da MediaTek): o kernel ganha um dispositivo de som «BTCVSD» e o `bt_bridge` passa a voz entre ele e o BlueZ. CVSD e mSBC, nos dois sentidos, conferido de ouvido |
| └ Teclado | ⏳ | Sem dispositivo para testar |
| Rádio FM — MediaTek MT6631 | ✅ desde a 0.125.144.1 | App «Rádio FM» (em Kirigami desde a 0.125.144.1): sintonia, busca de estações, estações encontradas e salvas; o cabo do fone é a antena. Na 0.109.128 o som com PipeWire fica lento e vira ruído depois de um tempo; desde a 0.125.144.1 o app toca por uma fonte própria do PipeWire (conferido de ouvido) |
| └ RDS | ✅ | O nome da estação chega quando a estação transmite RDS (conecte fones — eles são a antena); desde a 0.125.144.1 também o RadioText (a faixa atual) e o tipo de programa. Muitas estações não enviam RDS |
| NFC — NXP (NCI, driver nxp-nci-i2c) | ✅ | App «NFC»: tipo de cartão e UID, leitura e gravação de etiquetas NDEF |
| └ Pagamento por aproximação | ❌ | Impossível: precisa de chaves fechadas no TEE |
| GPS / GLONASS / Galileo / BeiDou — MediaTek MT6631 (GNSS) | ✅ | Pelo GeoClue (mapas, clima). Precisa de céu aberto |
| Emissor de infravermelho — LED IR controlado por PWM | ✅ | O app «Controle IR» (TV LG testada em uma LG NANO896PC, Toshiba CT-90405 incluído; seus próprios controles como arquivos TOML do ir-keytable) e o `ir-ctl` em `/dev/lirc0` |
| USB: rede, MTP, carga — controlador MediaTek MTU3, Type-C do MT6360 | ✅ | Rede USB com o PC (172.16.42.1) por padrão. Arquivos (MTP) são um modo USB à parte, veja o [INSTALL](INSTALL.pt-BR.md#primeiro-login); o cartão SD aparece ali como um segundo armazenamento |
| └ OTG: pendrive | ✅ | Por um adaptador USB-C → USB-A. O aparelho não entra em suspensão enquanto há um dispositivo conectado |
| └ OTG: fone USB-C | ✅ | Áudio, microfone, botões de volume e de reproduzir/pausar. O som passa para ele quando é conectado |
| └ OTG: teclado, mouse | ✅ | |
| └ OTG: adaptador Bluetooth | ✅ | Testado com um CSR8510: um segundo adaptador ao lado do integrado |
| └ OTG: adaptadores Wi-Fi | ✅ | Testado com um TP-Link com Ralink RT5370: um segundo Wi-Fi no NetworkManager ao lado do integrado, 2,4 GHz, cerca de 30 Mbit/s de download e 19 de upload. Os drivers para chips USB da Realtek, MediaTek, Ralink e Atheros (ath9k_htc, carl9170) estão no kernel. O firmware não está na imagem: `sudo apk add linux-firmware-other linux-firmware-rtlwifi linux-firmware-rtw88 linux-firmware-ath9k_htc` |
| └ OTG: Ethernet USB, adaptadores seriais USB, discos NTFS, SSDs USB rápidos (UAS) | ⏳ | Os drivers estão no kernel, não testados com dispositivos |
| Cartão SD — MediaTek MSDC | ✅ | |

## Modem

| Função | Estado | Detalhes |
|---|---|---|
| Modem do MT6785 (LTE Cat.12 integrado, CCCI): SIM, registro em 2G/3G/4G | ✅ | ModemManager; escolha do modo de rede nas Configurações |
| SMS recebidos | ✅ | |
| Dados móveis | 🟡 | O caminho de dados funciona nos dois sentidos. O acesso completo à internet não foi testado: nosso SIM está em roaming. O APN do LTE é definido automaticamente a partir do SIM, veja o [INSTALL](INSTALL.pt-BR.md#rede-móvel) |
| Chamadas | ⏳ | Uma chamada chega à rede (multiplexador de canais do modem, como no original); uma conversa não foi testada |
| SMS enviados | ⏳ | Não testado |
| USSD | ✅ desde a 0.129.148 | Consulta de saldo e outros códigos pelo app Telefone (Plasma Dialer) e pelo ModemManager |
| SIM Toolkit (menu da operadora) | ❌ | O modem não envia nenhum menu |
| Reinício do modem depois de uma falha | ✅ | Automático, em segundos |

## Áudio

| Dispositivo | Estado | Detalhes |
|---|---|---|
| Alto-falante — amplificador NXP TFA9874 | ✅ | Amplificador TFA9874. Falta o algoritmo original de proteção do alto-falante, então o volume é limitado (≈ −6 dB em relação ao original) |
| Fone de chamada — codec MediaTek MT6359 | ✅ | |
| Fones de 3,5 mm, troca automática — MT6359 (ACCDET) | ✅ | Desde a 0.125.144.1 a barra de status mostra um ícone de fone enquanto o som vai para eles |
| └ Botões e microfone do fone | ⏳ | Não testado |
| Microfones (2) — MT6359 | ✅ | |

## Sensores

| Sensor | Estado | Detalhes |
|---|---|---|
| Acelerômetro, giroscópio — Bosch BMI120 | ✅ | Rotação automática |
| Luz ambiente — AMS TSL2591 | ✅ | Brilho automático, ligado pelo botão das configurações rápidas «Brilho automático» (e, desde a 0.127.146, na página de configurações de tela, que agora cabe na tela). Calibrado com um luxímetro |
| Proximidade — Sensortek STK3332 (driver stk3310) | ✅ | |
| Magnetômetro (bússola) — AKM AK09918 | ✅ desde a 0.125.144 | Bússola do sistema (iio-sensor-proxy com suporte a este sensor) e o app «Bússola». Desde a 0.125.144: comparada com um iPhone, a cerca de 5° nas quatro direções. A autocalibração precisa de 1–2 minutos girando o aparelho em todas as direções (também com a tela para baixo) com a Bússola aberta e descarta os pontos tirados perto de um ímã; a intensidade do campo está certa (antes marcava 1,5 vez mais). O rumo é o norte magnético. Na 0.109.128 o rumo pode errar muito (até 150°): a autocalibração rejeita as medições |
| Leitor de digitais — FPC (traseiro, capacitivo) | ✅ desde a 0.126.145 | O cadastro de um dedo e o desbloqueio da tela de bloqueio funcionam (fprintd; um toque desbloqueia em 0,1–1,5 s), também depois da suspensão. O leitor não acorda uma tela apagada. O programa original do leitor é tirado da própria partição vendor do aparelho na primeira inicialização Desde a 0.129.148 a tela de bloqueio espera o dedo enquanto está visível (antes, só nos primeiros 30 s); ainda não confirmado na tela. |

## Câmeras

Todas as câmeras funcionam pelo libcamera com processamento por software. O app é o **COSMIC Camera**, com os botões «0.5 · 1× · 2» e macro automático; desde a 0.120.136 também nível do horizonte, foco por toque, exposição deslizando para cima e para baixo, redução de ruído e nitidez na GPU, e o ajuste de cor original para as cinco câmeras. Não há processamento no estilo do original (HDR, modo noturno): isso precisa do ISP e da APU fechados da MediaTek. Desde a 0.124.143: um modo retrato próprio, veja a câmera de profundidade abaixo.

| Câmera | Estado | Detalhes |
|---|---|---|
| Principal de 64 MP — Samsung S5KGW1, motor de foco DW9800 | 🟡 | Fotos e RAW em 4640×3472 (16 MP), visor e vídeo em 2320×1736 (4 MP), 30 fps; foco automático (motor de foco silencioso); 10 bits por pixel; ajuste original de cor e de sombreamento de lente. Problema conhecido na 0.109.128: o COSMIC Camera ainda não conhece o formato RAW empacotado de 10 bits, então usa a câmera principal como um único fluxo de 2048×1536 — o visor engasga e as fotos têm só 3 MP (16 MP funciona com o `cam` do libcamera); corrigido na 0.120.136 (fotos de 16 MP a partir do RAW, processadas na GPU). 64 MP completos: desde a 0.123.142 o kernel tem o modo 9280×6944 (15 fps) atrás da opção do módulo `s5kgw1 modes_64m=1`; desde a 0.127.146 o COSMIC Camera tira fotos de 64 MP (o botão «64 MP»: o visor fica em 16 MP, o sensor muda para a foto, o visor pausa por cerca de 1,5 s) |
| Ultra-wide de 8 MP — OmniVision OV8856 | ✅ | 1632×1224, 30 fps, 10 bits. Correção de cor não calibrada. Desde a 0.120.136: os 3264×2448 completos a 30 fps (fotos de 8 MP) e o ajuste de cor original |
| Macro de 2 MP — GalaxyCore GC2375 | ✅ | 10 bits |
| Profundidade de 2 MP — GalaxyCore GC5035 | 🟡 | Transmite. Desde a 0.124.143: o modo retrato do COSMIC Camera — fundo desfocado pela profundidade, o rosto fica nítido; precisa de uma calibração estéreo única do seu aparelho, as ferramentas estão no código (`begonia-camera`), não na imagem |
| Frontal de 20 MP — Samsung S5K3T1 | ✅ | 2592×1940, 30 fps, 10 bits |
| Flash / lanterna — LEDs do MT6360 | ✅ | Lanterna nas configurações rápidas |
| Gravação de vídeo | ✅ | No COSMIC Camera |

## Outros

| Item | Estado | Detalhes |
|---|---|---|
| Decodificação de vídeo por hardware — MediaTek VCODEC | 🟡 | H.264, HEVC, VP8, VP9, MPEG-2, MPEG-4 e H.263 no GStreamer (`v4l2h264dec` e outros); H.264/HEVC 1080p ≈ 100–130 fps, a saída é idêntica bit a bit à decodificação por software. A lógica do codec é o daemon fechado original `vpud`, rodando em um chroot. Apps que desenham com OpenGL recebem os quadros em blocos da MediaTek convertidos na GPU (nossa correção no Mesa); o «Reprodutor de vídeo» do GNOME (Showtime) não fecha mais, a imagem dele na tela ainda não foi conferida. Desde a 0.120.136: o decodificador entrega NV12 comum por padrão, então o ffmpeg (`h264_v4l2m2m` e outros) também funciona, bit a bit; Xvid em MP4/AVI toca como MPEG-4. Desde a 0.127.146: o Firefox decodifica H.264, HEVC e VP9 por hardware (nosso pacote ffmpeg e o NV12 em um só buffer do decodificador), apps baseados no mpv, como o PlasmaTube, usam o decodificador (`v4l2m2m-copy`). No Firefox o HEVC perde mais quadros que H.264 e VP9 (163 de ~720 em 25 s), e depois de trocar a fonte de um vídeo em reprodução, HEVC e VP9 passam para a CPU |
| Processador de IA — MediaTek APU 2.0 (2× Cadence Vision P6) | 🟡 | O driver está no pacote do kernel: energia sob demanda, o firmware original (carregado pelo bootloader) inicia nos dois núcleos, `/dev/vpu` para o grupo video; o algoritmo de exemplo dá resultados corretos em ≈ 0,85 ms (`vpuctl` no código). Nenhum app o usa; redes neurais precisam das bibliotecas fechadas da MediaTek. Desde a 0.123.142: redes neurais rodam nele com as próprias bibliotecas NeuroPilot da MediaTek — modelos TensorFlow Lite (8 bits), MobileNet v1 em ≈ 16 ms com o mesmo resultado da CPU — pelas ferramentas da NPU no código; as bibliotecas não estão na imagem, as ferramentas as pegam de um backup do seu aparelho. Desde a 0.129.148 a VPU roda a 624 MHz (no original, até 750 MHz): MobileNet v1 em ≈ 9 ms em vez de ≈ 16 ms, com os mesmos resultados; o app Neural Camera (pacote próprio) reconhece objetos na imagem da câmera ao vivo |
| Apps Android (Waydroid) | ✅ | Instale à parte (`sudo apk add waydroid`); com aceleração pela GPU |
| Widevine L1, apps de banco, jogos com antitrapaça | ❌ | Impossível sem um TEE certificado |
