# Registro de mudanças

[English](CHANGELOG.md) · [Русский](CHANGELOG.ru.md) · [Español](CHANGELOG.es.md) · Português (Brasil)

O mais novo primeiro. As betas têm imagens; as outras versões são tags sem imagens. As mudanças desde a última beta, agrupadas por nível: [Novidades](docs/WHATS-NEW.pt-BR.md).

## 0.129.148 (2027-01-01)

- Kernel 6.16.4-r129:
  - bateria: a verificação de tensão baixa do medidor lia a tensão dez vezes menor. Uma queda abaixo de 3,4 V sob carga (por volta de 20 %) a ativava, o nível mostrado caía 1 % a cada 10 s e o celular desligava com um quinto da carga; só ligar um carregador parava isso. Agora a verificação lê milivolts (patch 0148);
  - processador de IA: a VPU roda a 624 MHz em vez de 312 (no original, até 750). MobileNet v1 em 8,8 ms em vez de 16,4, com a saída idêntica bit a bit à de 312 MHz e à da CPU; um teste de estresse de 2 minutos (14 041 execuções, 5 ciclos de energia) sem divergência, a VPU a 41 °C. A opção de módulo `mt6785_vpu dsp_khz=312000` volta à frequência anterior;
  - tela: a imagem que o bootloader deixou saindo é parada antes de o IOMMU começar, e as interrupções de tela do bootloader são desligadas (patch 0147). Menos falhas de IOMMU na inicialização; as restantes vêm de outro bloco da tela e continuam inofensivas. O kernel r128 tinha só a primeira metade do patch: o kernel desativava a interrupção da tela e a interface travava; o r128 não tem tag;
  - `CONFIG_INPUT_JOYDEV=m` para controles de jogo (`/dev/input/js*`).
- USSD funciona (ModemManager r51, `sources/packages/modemmanager`): o modem da MediaTek recusa o pedido em UCS-2, então o plugin `mtk-ccci` envia os códigos ASCII como estão; a resposta da rede que fecha a sessão é lida como resposta, não como erro. Testado: uma consulta de saldo respondida pelo app Telefone (Plasma Dialer) e por `mmcli --3gpp-ussd-initiate`.
- Neural Camera (`begonia-neural-camera` 1.0.0, pacote próprio; código em `sources/begonia-vpu/npu/app`): um app Kirigami que diz o que qualquer câmera vê (MobileNet v1), com o tempo por quadro na VPU ou na CPU, um menu de câmeras (lembrado; a frontal espelhada), troca de tema e «Sobre». A rede roda no `begonia-npud`, um serviço ativado por socket em volta do runtime NeuroPilot original que fecha depois de um minuto ocioso; precisa do chroot da NPU (`npu/install.sh`, a partir de um backup do seu celular). Testado no celular com o usuário: respostas certas, ≈ 9 ms por quadro na VPU.
- Discover r55 (`sources/packages/discover`): abre no catálogo inteiro (sem a página «mais populares» nem o aviso de sem conexão); num celular mostra só os apps cujos dados AppStream dizem que cabem numa tela de celular (comprimento de tela até 360 px ou toque, sem exigir tela maior) — o botão «Só apps para celular» no menu de ações mostra todos; funciona também dentro das categorias (menu esquerdo).
- ffmpeg 9.1-r52 (`sources/packages/ffmpeg`): HEVC em MKV não perde mais quadros no Firefox. O demultiplexador Matroska do Firefox dá a cada pacote o tempo até o próximo na ordem de decodificação, então com quadros B ficavam 133/0/67/0 ms e o caminho por hardware descartava os de duração zero; agora, se a duração do pacote está vazia ou difere mais que o dobro, usa-se o intervalo até o quadro anterior. Testado por ≈ 25 s: HEVC MKV perde 18 quadros de 735 (antes 143), H.264 10, VP9 22; a saída do `hevc_v4l2m2m` continua idêntica bit a bit à decodificação por software. Quando uma página troca a fonte de um vídeo tocando, o segundo codec ainda cai na CPU — um problema do Firefox.
- KWin 6.8.4-r50 (`sources/packages/kwin`): a trava de rotação não escapa mais quando a tela volta a ligar. Depois que a tela acorda, o KWin se inscreve de novo no sensor de orientação, a primeira leitura é «indefinida» e uma leitura real igual à anterior não era aplicada, então a tela ficava na orientação manual. Testado no celular.
- Digital: a tela de bloqueio escutava o dedo só nos primeiros 30 s (o tempo limite padrão do `pam_fprintd`); um toque depois disso não fazia nada. Agora escuta enquanto está visível, 5 tentativas (`sources/begonia-fp/dist/pam.d/fingerprint-auth`). Ainda não confirmado na tela.

## 0.127.146 (2026-12-31)

- Kernel 6.16.4-r127, módulos externos: o decodificador de vídeo também oferece NV12 em um só buffer (`V4L2_PIX_FMT_NV12`), o formato que o Firefox pede; NV12M e MM21 continuam como antes, o GStreamer continua com NV12M.
- O desligamento (patch 0146) segue o kernel MT6785 do fabricante: os registradores do PMIC e do RTC são escritos em contexto de processo, depois o kernel reinicia o aparelho se o PMIC continuar ligado. Conferido: sem cabo o aparelho desliga e liga pelo botão liga/desliga, o relógio mantém a hora; com um carregador conectado ele volta para a tela de carga, como no sistema original. O desligamento pode levar até 90 s quando um app não fecha (o systemd espera por ele). Relatado por vicentolabs (port do Cheip OS).
- ffmpeg 9.1-r51 (nosso pacote, `sources/packages/ffmpeg`): os decodificadores V4L2 entregam os quadros como DRM PRIME (DMA-buf) — o conjunto de patches do LibreELEC mais duas correções nossas: os deslocamentos dos planos (`data_offset`) e os carimbos de tempo para quem chama sem definir uma base de tempo. O Firefox não define, então cada quadro recebia o carimbo de tempo 0 e nenhuma duração, e a imagem ficava parada no primeiro quadro. O Firefox ESR agora reproduz H.264, HEVC e VP9 por hardware com as configurações padrão — conferido na tela com arquivos locais (H.264 1080p, HEVC e VP9 720p): cerca de 30 fps, 18–20 quadros perdidos de ~730 em 25 s para H.264 e VP9; o HEVC perde mais (163), ainda não resolvido. Um perfil em que `media.hardware-video-decoding.enabled` já foi definido como false guarda isso no `prefs.js`; remova essa linha. A saída de `h264/hevc/vp9_v4l2m2m` do ffmpeg é idêntica bit a bit à decodificação por software.
- Apps baseados no mpv (PlasmaTube): o mpv nunca escolhe sozinho o decodificador V4L2, e o PlasmaTube pede `hwdec=auto-safe`; um perfil em `/etc/skel/.config/mpvqt/mpvqt.conf` muda para `v4l2m2m-copy` assim que um arquivo é carregado (para um usuário existente, copie-o para `~/.config/mpvqt/`). Conferido com a libmpv do jeito que o PlasmaTube a usa: H.264 1080p a 30 fps sem perdas, tempo de CPU em 8 s 7,8 → 1,4 s. O PlasmaTube com YouTube não foi conferido na tela.
- Câmera principal: fotos de 64 MP no COSMIC Camera r18. No modo Foto, um botão «64 MP» na barra superior as ativa (o app esconde ali o seletor de formato). O visor fica em 16 MP; o obturador muda o sensor para 9280×6944 por um quadro: o visor pausa por cerca de 1,5 s, a lente fica onde o visor a focou, a foto é tirada quando a exposição estabiliza; sem foto ao vivo nem rajada HDR+ para essas fotos. Um visor ao vivo em 64 MP não é possível: o DMA da câmera estoura em menos de um segundo quando a interface também desenha. Precisa da opção do módulo `s5kgw1 modes_64m=1` (`sources/begonia-camera/modprobe/begonia-s5kgw1.conf`, instalada pelo `begonia-config`; não está na imagem).
- Carga rápida medida com um carregador USB PD (nominal de 45 W; o aparelho pede 9 V / 3 A a qualquer carregador): a partir de 29 % os dois carregadores funcionam, a bateria recebe 3,3 A a 4,33 V ≈ 14,5 W, cerca de 1 % por minuto, 29 → 32 °C; ≈ 16 W do carregador (uma estimativa: a entrada do segundo carregador não é medida). As correntes são as originais.

- Configurações de tela do KDE (`kscreen` 6.8.4-r52, nosso pacote `sources/packages/kscreen`): a página agora cabe na tela de um celular — os rótulos vão acima dos campos e nada passa da borda direita (três correções em QML: a área de rolagem do painel, o separador que fixava a largura mínima do painel e o formulário de configurações globais que ficava com a primeira largura). Conferido na tela.
- Predefinição de dispositivo do Plasma Mobile (`begonia-config`: `/usr/share/plasma-mobile-device-presets/xiaomi,begonia.conf`): uma barra de status mais alta com margens laterais e um vão no meio para a câmera frontal. Não terminado: com a data e o dia da semana visíveis, os ícones ainda chegam ao furo da câmera.
- Cheip OS: as notas em [`cheip/`](cheip/) são uma entrega única aos mantenedores do port do Cheip OS; depois desta versão elas não são mais atualizadas aqui.

## 0.126.145 (2026-12-29)

- Kernel 6.16.4-r126: o USB PD negocia 9 V na inicialização. Durante a inicialização o kernel levava até 66 ms para publicar no sysfs as ofertas do carregador antes de respondê-las; o carregador espera cerca de 30 ms, depois reinicia o PD, e o aparelho ficava em 5 V. Agora o aparelho responde primeiro e publica as ofertas depois do contrato. Conferido: 3 de 3 reinicializações com um carregador PD, 9 V / 3 A.
- O desbloqueio por digital na tela de bloqueio funciona: cadastre um dedo uma vez em um terminal (`fprintd-enroll`; cerca de 13 toques), depois um toque no leitor desbloqueia a tela em 0,1–1,5 s. Corrigido no `begonia-fpcd`: o fprintd inicia o cadastro logo depois da verificação de duplicatas, enquanto o serviço ainda esperava o dedo sair, e o serviço descartava esse comando — o cadastro parava depois do primeiro toque.

## 0.125.144.1 (2026-12-29)

- O rádio FM funciona. O app Rádio FM foi reescrito como um app Kirigami (Qt Quick) no estilo do KDE e passou para um pacote próprio, `begonia-fm-radio` (o `begonia-support` depende dele). As estações encontradas em uma busca e as estações salvas são listas separadas: uma estrela salva uma estação, uma estação salva fica mesmo quando uma busca posterior não a encontra, e excluir pode ser desfeito. O nome da estação pelo RDS (também em estações que o fazem rolar ou o alternam com anúncios, telefones e a hora), o RadioText com a faixa atual e o tipo de programa; um espectro do som enquanto a janela está ativa. A janela cabe em telas estreitas.
- Som do FM com PipeWire: o app toca por uma fonte própria do PipeWire (a captura de FM da placa de som); conferido de ouvido em estações com boa recepção. Corrigido: o microfone entrava no som do FM — o `pw-loopback` do PipeWire perde todas as propriedades quando o nome do nó dele não é ASCII, e o WirePlumber ligava o microfone nele; o nó agora se chama `begonia-fm`.
- `fm_tool`: o RadioText (grupos 2A/2B) e o tipo de programa são montados a partir dos grupos RDS brutos (a montagem do próprio driver nunca completava o texto); a busca informa o nível em dBm.
- Plasma Mobile r51: um ícone de fone na barra de status enquanto o som vai para fones (o conector, um fone Bluetooth ou USB); no mudo, a barra de status mostra o ícone de mudo como antes.

## 0.125.144 (2026-12-29)

- Kernel 6.16.4-r125: bússola — o magnetômetro AK09918 lê o campo com o valor fixo de 0,15 µT por unidade; ele não tem fuse ROM, e os valores lidos ali deixavam o campo 1,5 vez mais forte.
- Bússola (iio-sensor-proxy r54): a autocalibração funciona — um ajuste é conferido com o campo da Terra em µT, os giros mais rápidos e os pontos tirados perto de um ímã são descartados, e o resultado é guardado sob o nó da árvore de dispositivos (ele se perdia quando os números dos barramentos I2C mudavam). Comparada com um iPhone: a cerca de 5° nas quatro direções depois de 1–2 minutos girando o aparelho em todas as direções (também com a tela para baixo) com a Bússola aberta. O rumo é o norte magnético; um iPhone configurado para o norte verdadeiro difere pela declinação local.
- Problemas conhecidos: rádio FM — o novo caminho de áudio do app de FM (desde a 0.120.136) não está terminado: no último teste não havia som; na 0.109.128 o som ficava lento e virava ruído depois de um tempo.

## 0.124.143 (2026-12-29)

- Kernel 6.16.4-r124: câmeras — com o segundo bloco de captura ligado (opção do módulo `mtk_camsv_mt6785 camsv1=1`) o libcamera vê as cinco câmeras; o link da câmera de profundidade com o segundo bloco começava ativado, então ele listava quatro. O modo retrato ativa esse link só enquanto está em uso.
- COSMIC Camera r15: um botão Retrato para o modo retrato abaixo (só aparece quando as ferramentas dele e a calibração estão instaladas); um toque em uma câmera sem foco automático não enche mais o log com «Control 0x00000025 not found».
- Modo retrato (`sources/begonia-camera`, não está na imagem): fundo desfocado pela câmera de profundidade. A câmera de profundidade transmite no segundo bloco de captura ao lado da principal; para cada foto, o quadro tirado no mesmo momento (com menos de 25 ms de diferença) é emparelhado com o OpenCV e um `_portrait.jpg` é gravado ao lado da foto (com o EXIF), 4–9 s depois. O assunto é um toque; se não houver, o maior rosto; se não, o centro; a zona em foco cobre o rosto do nariz às orelhas. Precisa de uma calibração estéreo única do seu aparelho (um tabuleiro ChArUco no monitor de um PC; ferramentas em `stereo/`).

## 0.123.142 (2026-12-29)

- Kernel 6.16.4-r123: câmera principal (S5KGW1) — o modo completo de 64 MP (9280×6944, 15 fps) atrás da opção do módulo `s5kgw1 modes_64m=1`; o bloco de captura recebe 4 pixels por ciclo para ele (as outras câmeras como antes); os apps ainda não conseguem usá-lo.
- Ferramentas de NPU (`sources/begonia-vpu/npu`, não estão na imagem): redes neurais na VPU com as próprias bibliotecas NeuroPilot da MediaTek, que as ferramentas pegam de um backup do seu aparelho — um executor de modelos TensorFlow Lite (modelos de 8 bits pelo delegado Neuron original), conferências com a CPU, uma demo que diz o que há em cada foto nova e o inicializador `begonia-npu`. MobileNet v1: ≈ 16 ms na VPU com o mesmo resultado da CPU.

## 0.122.140 (2026-12-29)

- Kernel 6.16.4-r122: processador de IA (VPU) — o driver agora atende o runtime NeuroPilot original da MediaTek: mapeamentos de buffers persistentes e os pedidos próprios do runtime, nos dois núcleos da VPU ao mesmo tempo (as ferramentas que o usam chegaram na 0.123.142).

## 0.121.140 (2026-12-29)

- Kernel 6.16.4-r121:
  - tela: o firmware do touch e a configuração do painel seguem o painel informado pelo bootloader, então as variantes CSOT e Tianma usam a mesma imagem (a configuração do Tianma vem da árvore mt6785-mainline de Dinolek; não testado em um aparelho com Tianma);
  - bateria: na descarga o nível mostrado cai no ritmo da carga medida (podia cair até duas vezes mais rápido).
- firmware-xiaomi-begonia (o pacote de Dinolek do mt6785-mainline): o firmware da tela de toque das duas variantes de painel.
- COSMIC Camera r13: o buffer de foto ao vivo para enquanto a tela está bloqueada (ele mantinha o microfone aberto, então o aparelho não entrava em suspensão).

## 0.120.136 (2026-12-28)

- Kernel 6.16.4-r120:
  - voz de fones Bluetooth (HFP): o dispositivo de som «BTCVSD» para o caminho de voz pela memória do chip de conectividade; junto com o novo `bt_bridge`, CVSD e mSBC funcionam nos dois sentidos (conferido de ouvido com um fone Bluetooth);
  - proteção térmica depois da suspensão: os sensores de temperatura são configurados de novo ao retomar — antes eles paravam de ser lidos depois da primeira suspensão profunda, então a limitação e o desligamento de emergência só funcionavam até ali (também na 0.109.128);
  - bateria: depois de uma queda de tensão sob carga alta, o nível mostrado volta à carga medida (podia cair a 0 % e ficar ali até carregar);
  - bateria fraca: abaixo de 3,25 V a CPU e abaixo de 3,1 V a GPU ficam mais lentas, e voltam acima de 3,4 V — como no original;
  - Wi-Fi: uma busca de Wi-Fi Direct não derruba mais a conexão Wi-Fi;
  - decodificador de vídeo: saída NV12 comum por padrão, então o ffmpeg (`h264_v4l2m2m` e outros) também decodifica certo, não só o GStreamer; Xvid em MP4/AVI é decodificado como MPEG-4; um fluxo que termina logo depois do cabeçalho (um `.m4v` curto) agora termina em vez de travar;
  - câmera ultra-wide (OV8856): os 3264×2448 completos a 30 fps, então fotos de 8 MP (antes 1632×1224);
  - modem: mais três canais do multiplexador do modem estão disponíveis como `wwan0at3`–`wwan0at5` (para diagnóstico);
  - log do kernel mais silencioso: as mensagens de rotina dos drivers de Wi-Fi, Bluetooth, GPS, modem e vídeo passaram para o nível de depuração; os registradores de estado do watchdog do controlador de suspensão são gravados na inicialização (para achar um travamento raro na suspensão).
- Câmeras (libcamera r66): ajuste original de cor e de sombreamento de lente para as câmeras ultra-wide, frontal, macro e de profundidade; foco automático em uma área escolhida; redução de ruído e nitidez na GPU, mais fortes com ganho alto; as fotos não saem mais verdes de vez em quando (o balanço de branco também é aplicado a quadros sem estatísticas); sombreamento de lente sem tom de cor.
- COSMIC Camera r12: um nível do horizonte, foco por toque (câmeras com motor de foco), exposição deslizando para cima e para baixo (±2 EV), um visual preto e amarelo, sem botão «Macro» separado (o macro automático continua); a câmera principal tira fotos de 16 MP a partir do RAW empacotado da MediaTek, processadas na GPU (Vulkan) (na 0.109.128 ela funcionava como um único fluxo de 2048×1536 com fotos de 3 MP).
- App de FM: um novo caminho de áudio — uma fonte própria do PipeWire enquanto toca, ligada à saída pelo app; a busca roda no mudo (o som nos fones atrapalha a recepção: o cabo deles é a antena); nomes de estações a partir do texto RDS rolante. Não terminado — veja os problemas conhecidos da 0.125.144.

## 0.109.128 — terceira beta (2026-12-26)

- Kernel 6.16.4-r109:
  - câmera principal (Samsung S5KGW1): 10 bits por pixel no formato empacotado da MediaTek, como no original (desempacotado na GPU); um modo de 16 MP (4640×3472, 30 fps) ao lado do de 4 MP — o visor roda em 4 MP, a foto ou o RAW são tirados em 16 MP; a opção do módulo `s5kgw1 modes_16m=0` deixa só 4 MP;
  - câmeras: buffers de captura com cache e passo de linha de 64 bytes — as estatísticas 3A da câmera principal custam 10 vezes menos CPU, a GPU pega os quadros sem cópia; uma tempestade de erros de captura não inunda mais o sistema (as interrupções do bloco são silenciadas);
  - processador de IA (VPU): o driver `mt6785_vpu` está no pacote do kernel — energia sob demanda, o firmware original (carregado pelo bootloader) inicia nos dois núcleos, `/dev/vpu` para o grupo video; o algoritmo de exemplo roda corretamente; nenhum app o usa ainda;
  - adaptadores Wi-Fi USB com chips Ralink (RT2500/RT73/RT2800 USB, por exemplo RT5370) e Atheros (ath9k_htc, carl9170); o firmware deles está nos pacotes do Alpine `linux-firmware-other`, `-ath9k_htc`, `-rtlwifi`, `-rtw88` (não na imagem).
- Câmeras (libcamera): matrizes de cor, balanço de branco e tabelas de sombreamento de lente originais para a câmera principal; foco automático duas vezes mais rápido (estatísticas a cada dois quadros, primeiro um refoco local); estatísticas sobre a parte visível do quadro; o visor e o vídeo começam no menor modo de pelo menos 1080p.
- COSMIC Camera: o fluxo RAW é pedido no tamanho da foto, então as fotos da câmera principal têm 16 MP (conferido com o libcamera; uma foto pelo app ainda não foi conferida).
- App «Controle IR»: um controle remoto para TVs e outros aparelhos pelo emissor de infravermelho; os controles são arquivos TOML do ir-keytable (os seus vão em `~/.local/share/begonia-ir-remote/remotes`). Incluídos: TV LG (testada em uma LG NANO896PC) e Toshiba CT-90405.
- Botão das configurações rápidas «Brilho automático»: liga e desliga o brilho automático do KWin (a página de configurações de tela não cabe na tela do celular, então não havia como ligá-lo). O controle de brilho ensina a ele o nível que você prefere para a luz atual.
- Tela de bloqueio: depois de um desbloqueio pelo botão, o PIN é conferido assim que o último dígito é digitado — sem tocar em «Próximo» (só o tamanho do PIN é lembrado, nunca o PIN).
- Discover: o aviso «sem internet» se fecha sozinho assim que a rede volta.
- Testado: um adaptador Bluetooth USB (CSR8510) funciona por OTG como segundo adaptador.
- Problemas conhecidos: o nível da bateria pode cair a 0 % em minutos com uma carga muito alta (cerca de 2,5 A, por exemplo dois apps de câmera ao mesmo tempo) com a bateria pela metade: a regra original de tensão baixa derruba o nível e depois ele só sobe durante a carga; uma reinicialização mostra o nível certo (corrigido na 0.120.136). A bússola pode errar muito (até 150°): a autocalibração rejeita as medições (corrigido na 0.125.144). A proteção térmica só funciona até a primeira suspensão profunda (corrigido na 0.120.136).

## 0.105.124 — segunda beta (2026-12-25)

- Kernel 6.16.4-r105:
  - decodificação de vídeo por hardware (MediaTek VCODEC com o `vpud` original): H.264, HEVC, VP8, VP9, MPEG-2, MPEG-4, H.263 no GStreamer; cópia de quadros mais rápida para 1080p;
  - carga rápida: USB PD 9 V / 3 A e o segundo carregador Qualcomm SMB1351, com as regras de corrente originais; o segundo carregador funciona como no original (o limite de tensão dele fica acima do principal e ele para quando a corrente própria do carregador principal cai para 0,75 A), compensação IR da bateria como no original; o segundo carregador é detectado mesmo quando o aparelho iniciou sem carregador;
  - tensão de fim de carga de 4,33 V — o degrau mais baixo da regra original (o sistema original baixa de 4,39 para 4,33 V com os ciclos de carga; o número de ciclos de uma bateria usada não é conhecido);
  - acabaram os cliques baixos do motor de foco da câmera principal: um passo por período de estabilização do controle antivibração dele;
  - nó da árvore de dispositivos da VPU (acelerador de IA); ainda sem driver, nada é alimentado;
  - USB OTG depois da suspensão (pendrives não eram detectados depois da primeira suspensão); desconectar um dispositivo USB não derruba mais o host USB; áudio USB (fones USB-C);
  - o nível da bateria não fica mais baixo demais depois de uma inicialização (conferido com a leitura de tensão do bootloader);
  - o tratamento de falhas do modem mantém o aparelho acordado até o modem voltar;
  - os eixos do acelerômetro e da bússola vêm da árvore de dispositivos;
  - drivers para mais dispositivos USB por OTG: UAS, NTFS3, serial USB, Ethernet USB, adaptadores Bluetooth e Wi-Fi;
  - o barramento SPI do leitor de digitais;
  - o driver do modem multiplexa o canal AT (3GPP 27.010, como o `gsm0710muxd` original): o modem só atende chamadas de voz nos canais do multiplexador, e uma chamada feita agora chega à rede;
  - um segundo bloco de captura CAMSV opcional para a câmera de profundidade (parâmetro do módulo `camsv1=1`, desligado por padrão, ainda não testado); a câmera de profundidade pode ser configurada de novo depois de usar a câmera principal.
- Leitor de digitais: o serviço `begonia-fpcd` roda o programa original do leitor FPC (copiado da própria partição vendor do aparelho na primeira inicialização, não distribuído) e um driver do libfprint para o fprintd e a tela de bloqueio. Testados o toque, a captura, o «não confere» e o funcionamento depois da suspensão; o cadastro de um dedo e o desbloqueio ainda não testados.
- Rádio FM: RDS conferido com fones como antena — o nome da estação chega nas estações que transmitem RDS; o `fm_tool` mostra contadores de blocos RDS (`blocks`).
- Câmeras: as câmeras ultra-wide, frontal, macro e de profundidade entregam 10 bits por pixel em vez de 8 (libcamera, debayer na GPU). A câmera principal fica em 8 bits.
- Sistema:
  - o APN móvel é definido automaticamente pela operadora do SIM (uma vez por SIM);
  - modo de arquivos USB (MTP) pelo seletor padrão de modo USB, o cartão SD aparece como um segundo armazenamento; o endereço da rede USB volta depois de trocar de modo;
  - o som passa para um dispositivo recém-conectado (fone USB-C, Bluetooth); sem suspensão automática enquanto há um dispositivo no OTG;
  - bússola do sistema (iio-sensor-proxy com suporte ao AK09918) e o app «Bússola»;
  - o Discover é a loja de apps, com um back end de pacotes do Alpine mais rápido e o catálogo do Alpine 3.25; KDE Connect para ligar com outros dispositivos;
  - o modo de ancoragem USB dá ao PC um DNS que funciona (ele tinha rede mas não internet);
  - COSMIC Camera: o botão «0.5» funciona direto da câmera macro;
  - teclado na tela: a tecla do globo muda para o próximo idioma; sugestões de palavras em russo e inglês;
  - apps Lanterna (brilho da lanterna) e Nível; o app Bússola funciona de novo;
  - o reprodutor de vídeo não fecha mais ao abrir um vídeo; os apps OpenGL recebem a imagem certa do decodificador por hardware (Mesa);
  - app e botão das configurações rápidas «Modo USB»; o botão da lanterna abre o brilho com um toque longo; categorias de apps no Discover;
  - traduções para o russo de mais partes do Plasma Mobile e do Firefox.

## 0.78 — primeira beta (2026-12-23)

- Kernel `linux-postmarketos-mediatek-mt6785` 6.16.4-r78 (patches 0001–0099).
- `begonia-support` 0.78: serviços para Wi-Fi/BT/FM, modem, GNSS, suspensão, a tela de carga, MTP; importação na primeira inicialização da própria NVRAM do aparelho (só leitura); ampliação do sistema de arquivos raiz na primeira inicialização.
- Plasma Mobile, PipeWire, COSMIC Camera (libcamera 0.8 com os sensores do begonia e foco automático por contraste), KClock.
