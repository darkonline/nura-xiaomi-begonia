# O que nossas mudanças fazem e para onde vão

[English](PATCHES.md) · [Русский](PATCHES.ru.md) · [Español](PATCHES.es.md) · Português (Brasil)

Esta beta é o postmarketOS (Nura) v26.12 com Plasma Mobile, mais as nossas mudanças. Elas ficam em níveis diferentes do sistema. O nível define quem teria que aceitar uma mudança para ela chegar a todos (o kernel Linux, o Mesa, o KDE, a distribuição, o autor de um app) e o que precisa ser recompilado quando esse projeto lança uma versão nova.

| Nível | O que é | Projeto de origem |
|---|---|---|
| **Kernel** | Patches para o Linux 6.16.4: drivers e a árvore de dispositivos (a descrição do hardware) | Linux (mainline), kernel MT6785 do postmarketOS |
| **Módulo do kernel** | Drivers compilados fora da árvore do kernel, na maioria portados do código Android da MediaTek | MediaTek (ainda sem equivalente no mainline) |
| **Biblioteca / sistema** | Mudanças em pacotes de outros projetos: Mesa, libcamera, ModemManager, iio-sensor-proxy | Cada projeto |
| **SO** | Nossos serviços, scripts e ajustes no pacote `begonia-support` | Pacote de dispositivo do postmarketOS |
| **Ambiente** | Plasma Mobile: configurações, botões das configurações rápidas, Discover, o teclado na tela | KDE |
| **App** | Nossos próprios apps pequenos e uma mudança no COSMIC Camera | Próprio / o autor do app |

Nenhuma das mudanças foi enviada aos projetos de origem ainda.

## Visão geral

| Área | Nível | O que a mudança faz | Onde |
|---|---|---|---|
| Bateria e carga | Kernel | Medidor de carga da MediaTek do kernel Android; perfil e ID de bateria originais; correntes de carga originais, regras de temperatura JEITA, USB PD 9 V e o segundo carregador (SMB1351) | patches 0001–0004, 0007–0015, 0017, 0021, 0025, 0028–0030, 0035, 0039, 0064, 0069, 0106–0111, 0113, 0120–0123, 0131, 0140, 0145, 0148 |
| Energia, relógio, reinício | Kernel | Desligar, reiniciar para fastboot/recovery, armazenamento no relógio de tempo real, o barramento do PMIC | 0016, 0019, 0022, 0024, 0049, 0146 |
| CPU, GPU, temperatura | Kernel | Sensores de temperatura e limitação (também depois da suspensão), repouso da CPU, GPU limitada aos 806 MHz originais, limitação com bateria fraca | 0018, 0020, 0023, 0066, 0132, 0136 |
| Tela e touch | Kernel | O firmware do touch e a configuração do painel escolhidos pelo painel informado pelo bootloader (CSOT ou Tianma) | 0137–0139, 0147 |
| Suspensão profunda | Kernel | Suspensão do sistema pelo controlador de energia da MediaTek (SPM), domínios de energia e clocks que precisam ficar ligados | 0034, 0055–0058, 0068, 0133 |
| USB | Kernel | Modo dispositivo sem cabo, USB depois da suspensão, host OTG depois da suspensão e ao desconectar | 0059–0062, 0065, 0069, 0103–0105 |
| Wi-Fi, Bluetooth, FM, GPS | Kernel + módulo do kernel | Memória e pinos para o chip de conectividade (árvore de dispositivos); os drivers de Wi-Fi, Bluetooth, FM e GPS da MediaTek portados para o 6.16 | 0026, 0027, 0054, 0070, 0072, 0129, 0130; `sources/extmod` |
| Modem | Kernel + módulo do kernel + biblioteca | Memória e energia do modem; driver CCCI da MediaTek portado para o 6.16; substitutos abertos dos daemons do modem; um plugin do ModemManager para este modem | 0048, 0050, 0051; `sources/extmod`, `sources/begonia-modem`, ModemManager |
| Áudio | Kernel + módulo do kernel | Front end de áudio e driver de máquina do MT6785, conector de fone, microfones, o amplificador do alto-falante (TFA9874) | 0031, 0032, 0037, 0038, 0040–0046, 0063, 0078, 0094; `sources/extmod` |
| Sensores, IR, LEDs, NFC | Kernel | Calibração de luz e proximidade, orientação de montagem dos sensores, emissor IR, nome do LED do flash, uma correção de NFC; desde a 0.125.144: a escala do magnetômetro | 0033, 0036, 0047, 0052, 0053, 0067, 0079, 0112, 0144 |
| Câmeras | Kernel + biblioteca + app | Driver de captura CAMSV da MediaTek; drivers para os cinco sensores e o motor de foco; suporte no libcamera, foco automático e processamento na GPU; botões de lente no COSMIC Camera | 0071, 0073–0077, 0080–0093, 0095–0099, 0114, 0116–0118, 0124–0128, 0134, 0135, 0141–0143; libcamera; COSMIC Camera |
| Decodificação de vídeo | Kernel + módulo do kernel + biblioteca | Hardware do decodificador de vídeo na árvore de dispositivos; driver do decodificador da MediaTek portado para o 6.16 (com o daemon original `vpud`); o Mesa converte na GPU os quadros em blocos da MediaTek | 0100–0102; `sources/extmod`; Mesa |
| Processador de IA (VPU) | Kernel + módulo do kernel | Nó e alimentação da VPU na árvore de dispositivos; um driver que liga a VPU sob demanda, inicia o firmware original e roda os algoritmos dele por `/dev/vpu`; desde a 0.122.140: mapeamentos de buffers e pedidos brutos para o runtime NeuroPilot original da MediaTek (redes neurais; nossas ferramentas de NPU desde a 0.123.142) | 0119; `sources/extmod`, `sources/begonia-vpu` |
| Leitor de digitais | Kernel + serviço + biblioteca | Barramento SPI do leitor; o serviço `begonia-fpcd` roda o programa original do leitor (tirado da própria partição vendor do aparelho, não vai na versão publicada); um driver do libfprint para o fprintd e a tela de bloqueio | 0115; `begonia-fpcd`, libfprint |
| Bússola | Biblioteca + app | O iio-sensor-proxy lê o magnetômetro bruto e se calibra sozinho (desde a 0.125.144: uma autocalibração que funciona); o app «Bússola» | 0144; iio-sensor-proxy; `begonia-support` |
| Serviços do sistema | SO | Inicialização de Wi-Fi/BT/FM/GPS/modem, suspensão automática, a tela de carga com o aparelho desligado, cópia na primeira inicialização dos dados de calibração do próprio aparelho, APN móvel pela operadora, coleta de logs de falhas, correções da ancoragem USB | `begonia-support` |
| Plasma Mobile | Ambiente | O botão da lanterna abre o brilho com um toque longo, botões de modo USB e brilho automático, desbloqueio por PIN sem «Próximo», gerenciamento de energia sem perder a rede na suspensão, tecla de idioma do teclado e sugestões de palavras, catálogo do Discover para pacotes do Alpine; desde a 0.125.144.1: um ícone de fone na barra de status | `begonia-support`, plasma-mobile, plasma-keyboard, Discover |
| Apps | App | Rádio FM (desde a 0.125.144.1: um app Kirigami em pacote próprio), NFC, Lanterna, Nível, Bússola, Modo USB, Controle IR | `begonia-support`, `begonia-fm-radio` |

## Patches do kernel por área

Os arquivos de patch estão em [`sources/kernel/`](../sources/kernel). Cada um é uma única mudança sobre o Linux 6.16.4.

### Bateria e carga

- **0001–0002** — corrigem as leituras do ADC auxiliar do MT6359.
- **0003–0004, 0007–0013, 0015, 0017** — importam o medidor de carga e o gerenciador de bateria da MediaTek do kernel Android e fazem com que compilem e funcionem no mainline.
- **0014** — o carregador MT6360 informa as mudanças de estado.
- **0021, 0113** — o nível inicial da bateria vem da leitura de tensão do bootloader, não da tensão sob carga; um nível salvo desatualizado é corrigido na inicialização.
- **0025** — capacidade nominal a partir do perfil de bateria original (4466 mAh).
- **0028** — 100 % e «Cheia» no fim da carga.
- **0029, 0030** — corrente de carga original por tipo de carregador, regras JEITA (temperatura) por software, carregadores USB PD que a detecção USB informa como não padrão.
- **0035** — estado da bateria «Carregando» quando um cabo é conectado.
- **0039** — tensões de ID de bateria originais, para escolher o perfil de bateria certo.
- **0064** — depois da inicialização, o nível mostrado não fica muito atrás do real.
- **0131** — o nível mostrado volta ao real depois de uma queda de tensão sob carga alta (0.120.136).
- **0140** — na descarga o nível mostrado cai no ritmo do real; ele caía até duas vezes mais rápido (um erro de unidades no algoritmo da MediaTek) (0.121.140).
- **0148** — a verificação de tensão baixa do medidor da bateria lê a tensão em mV (ela dividia por dez, então uma queda abaixo de 3,4 V sob carga levava o nível a 1 % e desligava o celular).
- **0145** — USB PD na inicialização: o aparelho responde primeiro às ofertas do carregador e as publica no sysfs depois do contrato; durante a inicialização a publicação levava até 66 ms, o carregador reiniciava o PD e o aparelho ficava em 5 V (0.126.145).
- **0069** — o MT6360 desliga o detector de carregador depois da detecção (senão o PC perdia o aparelho depois de trocar o modo USB).
- **0106–0111** — o segundo chip carregador Qualcomm SMB1351 no I2C8, USB PD 9 V / 3 A, regras originais para a carga em paralelo.
- **0120–0123** — carga como no original: compensação IR da bateria e a corrente própria do carregador principal (MT6360), o limite de tensão do segundo carregador acima do principal, a carga em paralelo termina em 0,75 A do carregador principal; o SMB1351 é detectado quando a carga começa; tensão de fim de carga de 4,33 V.
- **0119** — nó da árvore de dispositivos da VPU (acelerador de IA) e sua alimentação; o driver é um módulo do kernel (`sources/extmod/vpu`).

### Energia, relógio, reinício

- **0016** — o relógio de tempo real expõe seus registradores livres (usados pelo medidor de carga).
- **0019** — o PMIC na árvore de dispositivos.
- **0022** — desligamento pelo PMIC, como no original.
- **0146** — desligamento na ordem do kernel MT6785 do fabricante: os registradores do PMIC e do RTC são escritos em contexto de processo (eram escritos com as interrupções desligadas, onde o barramento do PMIC não pode dormir), depois o kernel espera e reinicia o aparelho se o PMIC continuar ligado — com um carregador conectado o aparelho volta para a tela de carga, como no original (0.127.146; conferido com e sem carregador).
- **0024** — `reboot bootloader` e `reboot recovery` definem os sinalizadores que o bootloader lê.
- **0049** — o barramento do PMIC desliga a verificação CRC depois de um erro de CRC, como no original (senão, uma tempestade de interrupções).

### CPU, GPU, temperatura, núcleo do kernel

- **0005–0006** — exportam de novo `irq_to_desc` para os drivers importados da MediaTek.
- **0018** — o ADC auxiliar na árvore de dispositivos.
- **0020** — sensores de temperatura LVTS com a calibração do eFuse.
- **0023** — estado de repouso da CPU (núcleo desligado).
- **0066** — a GPU é limitada a 806 MHz, como no original para o G90T.
- **0132** — limitação por tensão baixa da bateria com o comparador LBAT do MT6359: abaixo de 3,25 V a CPU e abaixo de 3,1 V a GPU ficam mais lentas, como no original (0.120.136).
- **0136** — os controladores de temperatura LVTS são configurados de novo depois da suspensão: o controlador de energia corta a alimentação deles, e depois da primeira suspensão profunda os sensores paravam de ser lidos, então a limitação só funcionava até ali (0.120.136).

### Tela e touch

- **0137, 0138** — o firmware da tela de toque é escolhido pelo painel informado pelo bootloader, CSOT ou Tianma (0.121.140).
- **0139** — a variante com painel Tianma: a sequência de configuração dela, da árvore mt6785-mainline de Dinolek, escolhida do mesmo jeito, então uma só imagem serve para as duas variantes (0.121.140; touch e tela conferidos depois em um aparelho com Tianma por um testador do port do Cheip OS).
- **0147** — a tela para a imagem que o bootloader deixou saindo antes de o IOMMU começar (menos falhas de IOMMU na inicialização; as restantes vêm de outro bloco da tela) e desliga as interrupções de tela deixadas pelo bootloader.

### Suspensão profunda

- **0034** — o watchdog é alimentado a tempo e parado durante a suspensão.
- **0055** — clocks dos domínios de energia multimídia, para que possam desligar.
- **0056** — um clock que nunca pode ser desligado (sem ele o aparelho reiniciava durante a suspensão).
- **0057** — suspensão do sistema pelo SPM da MediaTek, com os argumentos originais e o comando ao SSPM para desligar o clock de 26 MHz.
- **0058** — os domínios de conectividade e do modem ficam ligados na suspensão para poderem acordar o aparelho.
- **0068** — as mudanças de brilho dos LEDs esperam o barramento I2C acordar.
- **0133** — os registradores de estado do watchdog do SPM são escritos no log do kernel na inicialização, para achar a causa de um travamento na suspensão (0.120.136).

### USB

- **0059, 0060** — o controlador USB inicia em modo dispositivo e fica parado sem cabo.
- **0061, 0103** — configuram de novo o bloco USB depois que a suspensão cortou a alimentação dele.
- **0062** — informam o gadget USB de que o cabo foi desconectado.
- **0065** — param o controlador de dispositivo para a suspensão quando nenhum host está conectado (suspensão em um carregador de tomada).
- **0104, 0105** — o host OTG depois de uma perda de energia, e ao desconectar.

### Wi-Fi, Bluetooth, FM, GPS

- **0026, 0027** — memória reservada para o chip de conectividade e o firmware do Wi-Fi; alimentação do Wi-Fi/BT em 3,3 V.
- **0054** — o caminho de áudio do rádio FM para a placa de som.
- **0129, 0130** — voz do Bluetooth (SCO) pelo BTCVSD: o nó da árvore de dispositivos e o front end da placa de som «BTCVSD» (0.120.136).
- **0070, 0072** — o pino do amplificador da antena do GPS.

### Modem

- **0048** — o modem na árvore de dispositivos, tensões de alimentação originais.
- **0050** — as alimentações do modem ficam ligadas, como no original.
- **0051** — o caminho de dados do modem (DPMAIF).

### Áudio

- **0031, 0032** — front end de áudio do MT6785 e o driver de máquina MT6785 + MT6359.
- **0037** — os controles de volume do MT6359 estavam invertidos.
- **0038** — gravação em 44,1 kHz.
- **0040–0042** — detecção do conector de fone, limiar original.
- **0043–0045** — o amplificador do alto-falante no I2S3.
- **0046** — microfones com acoplamento DC (antes a entrada saturava).
- **0063** — o limite de volume original dos fones.
- **0078** — mixagem mono para o único alto-falante.
- **0094** — sem o modo de memória de 32 bits (dava som distorcido).

### Sensores, IR, LEDs, NFC

- **0033** — o emissor IR.
- **0036, 0047, 0052, 0053** — o sensor de luz (TSL2591) com calibração por luxímetro; o limiar de proximidade.
- **0067** — NFC: cartões com vários protocolos (por exemplo, cartões de banco) não podiam ser lidos.
- **0079** — o nome do LED do flash para a lanterna padrão.
- **0112** — matrizes de montagem do acelerômetro e da bússola.
- **0144** — a bússola: o AK09918 não tem fuse ROM, a sensibilidade dele é fixa, 0,15 µT por unidade; o campo era lido 1,5 vez mais forte (0.125.144).

### Câmeras

- **0073, 0074, 0080, 0087** — os controladores I2C multicanal onde ficam as câmeras, também depois da suspensão.
- **0076, 0082, 0085, 0089, 0096, 0114** — um novo driver de captura bruta CAMSV da MediaTek: portas CSI, dois sensores atrás de uma chave, C-PHY, 2 pixels por ciclo de clock, saída de 16 bits.
- **0116, 0117** — o segundo bloco de captura CAMSV1 para a câmera de profundidade (para transmitir junto com a câmera principal). Desligado por padrão, ativado com o parâmetro do módulo `camsv1=1`; ainda não testado.
- **0118** — a câmera de profundidade pode ser configurada de novo depois de usar a câmera principal.
- **0124** — o motor de foco da câmera principal anda um passo por período de estabilização do controle antivibração dele: sem mais cliques baixos.
- **0071, 0075, 0077** — ultra-wide OmniVision OV8856.
- **0081, 0083** — frontal Samsung S5K3T1 (driver novo).
- **0084, 0086** — macro GalaxyCore GC2375 (driver novo).
- **0088, 0090** — principal Samsung S5KGW1 (driver novo).
- **0091–0093, 0095, 0099** — o motor de foco da câmera principal (DW9800): energia, limite de velocidade, posição de repouso silenciosa.
- **0097, 0098** — profundidade GalaxyCore GC5035 (driver novo).
- **0125–0127** — CAMSV: saída empacotada de 10 bits da MediaTek para a câmera principal (como no original), buffers com cache e passo de linha de 64 bytes, quadros de até 4640×3472, uma proteção contra tempestades de erros de captura.
- **0128** — o modo de 16 MP (4640×3472) do S5KGW1, da tabela de pré-visualização original.
- **0134, 0135** — a ultra-wide nos 3264×2448 completos, 30 fps, da tabela de captura original; o driver mantém a ordem Bayer escolhida (0.120.136).
- **0141, 0142** — o modo completo de 64 MP (9280×6944, 15 fps) do S5KGW1 a partir das tabelas originais, atrás do parâmetro do módulo `s5kgw1 modes_64m=1`; o CAMSV escolhe os pixels por ciclo pela taxa de link do sensor (4 para 64 MP, as outras câmeras como antes) e aceita quadros de até 9280×6944 (0.123.142).
- **0143** — com o segundo bloco de captura (`camsv1=1`) os links dos sensores para ele começam desativados, assim o libcamera pode ligar cada câmera ao primeiro bloco e lista as cinco (o link da câmera de profundidade começava ativado e o libcamera via quatro); o modo retrato o ativa para a câmera de profundidade só enquanto está em uso (0.124.143).

### Decodificação de vídeo

- **0100–0102** — o processador do codec de vídeo e o decodificador na árvore de dispositivos, e o clock que mantém funcionando o domínio de energia do decodificador.

### Leitor de digitais

- **0115** — o barramento SPI do leitor. O leitor em si fica a cargo do serviço `begonia-fpcd` (veja «Nossos componentes»).

## Módulos do kernel compilados fora da árvore

São compilados junto com o pacote do kernel a partir de [`sources/extmod/`](../sources/extmod): Wi-Fi (gen4m), Bluetooth, rádio FM e GPS da MediaTek e a camada comum deles (WMT, BTIF); o driver do modem CCCI; o driver do amplificador NXP TFA98xx; o decodificador de vídeo da MediaTek com seus auxiliares; o driver da VPU (processador de IA). São ports dos drivers GPL de Android da MediaTek para o Linux 6.16, com as nossas correções (gerenciamento de energia, suspensão, ponto de acesso, domínios regulatórios, saída de vídeo linear; desde a 0.127.146 também NV12 em um só buffer para o Firefox).

## Pacotes de outros projetos que alteramos

| Pacote | Nível | Nossa mudança |
|---|---|---|
| Mesa 26.3 | Biblioteca | Panfrost: os quadros de vídeo em blocos da MediaTek são convertidos corretamente (sem travar, imagem certa) |
| ffmpeg 9.1 | Biblioteca | Desde a 0.127.146: os decodificadores V4L2 entregam os quadros como DRM PRIME (patches do LibreELEC) com os deslocamentos dos planos de `data_offset`, e os carimbos de tempo são mantidos quando quem chama não define uma base de tempo — H.264, HEVC e VP9 por hardware no Firefox |
| libfprint | Biblioteca | Driver `begonia_fpc`: cadastro e comparação de digitais pelo serviço `begonia-fpcd` |
| libcamera | Biblioteca | CAMSV da MediaTek e os cinco sensores; foco automático por contraste; processamento na GPU de sensores de 10 bits e do formato empacotado da MediaTek; ajuste original de cor e de sombreamento de lente para a câmera principal; desde a 0.120.136: ajuste original para as cinco câmeras, foco automático em uma área escolhida, redução de ruído e nitidez na GPU, balanço de branco em todos os quadros |
| ModemManager | Biblioteca | Plugin embutido para o modem CCCI da MediaTek (baseado no plugin do plinius-mainline): dados, modo de rede, APN inicial do LTE Desde a 0.129.148: USSD. |
| iio-sensor-proxy | Biblioteca | Bússola a partir do magnetômetro bruto (AK09918); desde a 0.125.144: a calibração é guardada sob o nó da árvore de dispositivos e conferida com o campo da Terra, sem os giros mais rápidos e os pontos perto de um ímã |
| Discover | Ambiente | Back end de pacotes do Alpine mais rápido; categorias de apps; links `appstream://` abrem o pacote certo Desde a 0.129.148: abre no catálogo inteiro; por padrão só apps para celular (comprimento de tela e toque do AppStream), um botão mostra todos. |
| plasma-mobile | Ambiente | A tela de bloqueio confere o PIN depois do último dígito, quando o tamanho dele é conhecido (o PIN em si não é guardado); desde a 0.125.144.1: um ícone de fone na barra de status enquanto o som vai para fones (o conector, Bluetooth, USB) |
| KWin 6.8 | Ambiente | Desde a 0.129.148: a trava de rotação se mantém quando a tela volta a ligar (a primeira leitura de orientação depois de reinscrever o sensor é aplicada) |
| kscreen 6.8 | Ambiente | Desde a 0.127.146: a página de configurações de tela cabe na tela de um celular (os formulários colocam os rótulos acima dos campos) |
| plasma-keyboard | Ambiente | A tecla de idioma muda para o próximo idioma; sugestões de palavras em russo e inglês |
| hunspell-ru | SO | Dicionário russo para as sugestões de palavras |
| COSMIC Camera | App | Botões de lente «0.5 · 1× · 2», macro automático, as câmeras de profundidade e macro na lista de câmeras; RAW no tamanho da foto; desde a 0.120.136: nível do horizonte, foco por toque, exposição deslizando, fotos a partir do RAW empacotado da MediaTek processadas na GPU; desde a 0.121.140: o buffer de foto ao vivo para enquanto a tela está bloqueada; desde a 0.124.143: o botão Retrato (fundo desfocado pela câmera de profundidade, `sources/begonia-camera`); desde a 0.127.146: fotos de 64 MP (o botão «64 MP»; o sensor muda para o modo completo só para a foto) |

## Nossos componentes

- **`begonia-support`** (SO): serviços do sistema para Wi-Fi/BT/FM, GNSS, o modem, o daemon de vídeo, a suspensão automática, a tela de carga, importação na primeira inicialização dos dados de calibração das próprias partições do aparelho (só leitura), APN móvel pela operadora, logs de falhas; configuração do NetworkManager, PipeWire, firewall, udev e polkit. Código: [`sources/begonia-config`](../sources/begonia-config).
- **Configurações do Plasma Mobile** (Ambiente): o botão da lanterna abre o brilho com um toque longo; botões de modo USB e brilho automático; o gerenciamento de energia usa a nossa suspensão, então o Wi-Fi continua conectado na suspensão; o Discover é a loja de apps.
- **Apps** (App): Rádio FM (desde a 0.125.144.1 um app Kirigami, o pacote `begonia-fm-radio`: estações encontradas e salvas, o nome RDS, o RadioText e o tipo de programa, um espectro do som; código em [`sources/begonia-wifi/fmapp`](../sources/begonia-wifi/fmapp)), NFC, Lanterna (brilho), Nível, Bússola, Modo USB, Controle IR.
- **Substitutos abertos dos daemons da MediaTek**: o inicializador do Wi-Fi/BT, a ponte do Bluetooth, a ferramenta de FM ([`sources/begonia-wifi`](../sources/begonia-wifi)); os daemons de arquivos e RPC do modem e a inicialização dele ([`sources/begonia-modem`](../sources/begonia-modem)).
- **`begonia-fpcd`** (SO): o serviço de digitais — roda o programa original do leitor FPC fora do TEE e dá ao libfprint um protocolo de socket simples; os modelos de digitais ficam no aparelho, legíveis só pelo root ([`sources/begonia-fp`](../sources/begonia-fp)).
- **Ferramentas de NPU** (desde a 0.123.142, não estão na imagem): redes neurais na VPU com as bibliotecas NeuroPilot originais da MediaTek — uma biblioteca que dá a elas a interface de VPU original sobre o nosso driver, um executor de TensorFlow Lite, conferências com a CPU, uma demo com fotos; as bibliotecas vêm de um backup do seu aparelho ([`sources/begonia-vpu`](../sources/begonia-vpu)).

Binários originais que ainda rodam: o daemon de vídeo `vpud` e o daemon de GNSS `mnld` (Android de 32 bits, em um chroot), mais o firmware; com as ferramentas de NPU, também as bibliotecas NeuroPilot da MediaTek (Android de 64 bits, em um chroot, não distribuídas). Veja [Componentes proprietários](../README.pt-BR.md#componentes-proprietários).
