# Novidades da 0.109.128 desde a 0.105.124

[English](WHATS-NEW.md) · [Русский](WHATS-NEW.ru.md) · [Español](WHATS-NEW.es.md) · Português (Brasil) · [Todas as versões](../CHANGELOG.pt-BR.md) · [O que nossas mudanças afetam](PATCHES.pt-BR.md)

A versão anterior é a 0.105.124 (25 de dezembro de 2026). O nível entre colchetes diz qual parte do sistema mudou. O que mudou depois desta versão, versão por versão (ainda sem imagens): [registro de mudanças](../CHANGELOG.pt-BR.md).

## Agora funciona

| O quê | Nível |
|---|---|
| **Câmera principal a 16 MP**: fotos e RAW em 4640×3472, visor e vídeo em 4 MP, 30 fps (uma foto de 16 MP pelo COSMIC Camera ainda não foi conferida) | Kernel, libcamera, app |
| **Câmera principal em 10 bits** por pixel, no formato empacotado da MediaTek, como no sistema original (desempacotado na GPU) | Kernel, libcamera |
| **Cores e sombreamento de lente da câmera principal** a partir do ajuste original (matrizes de cor, balanço de branco, sombreamento dos cantos) | libcamera |
| **Foco automático cerca de duas vezes mais rápido** (uma varredura completa em 1,2 s em vez de 2,4 s) | libcamera |
| **Processador de IA (VPU)**: o driver está no pacote do kernel; `/dev/vpu`, o firmware original roda nos dois núcleos. Nenhum app usa ainda | Módulo do kernel |
| **App «Controle IR»**: controles de TV pelo emissor de infravermelho (LG testado, Toshiba incluído, os seus como arquivos TOML) | App |
| **Botão de configurações rápidas «Brilho automático»** | Ambiente |
| **Desbloqueio por PIN sem «Próximo»**: a tela de bloqueio confere o PIN depois do último dígito | Ambiente |
| **Adaptadores Wi-Fi USB** com chips Ralink e Atheros (drivers; o firmware é instalado à parte), um **adaptador Bluetooth USB** testado | Kernel |

## Corrigido

| O quê | Nível |
|---|---|
| As câmeras usam 10 vezes menos CPU para as estatísticas; a GPU pega os quadros sem cópia | Kernel |
| Uma tempestade de erros de captura da câmera não inunda mais o sistema | Kernel |
| As estatísticas da câmera são tiradas da parte visível do quadro (a exposição e o balanço de branco usavam o canto superior esquerdo) | libcamera |
| Discover: o aviso «sem internet» se fecha sozinho assim que a rede volta | Ambiente |

## Versões alteradas

- Kernel `linux-postmarketos-mediatek-mt6785` 6.16.4-r105 → **6.16.4-r109** (patches 0001–0124 → 0001–0128).
- `begonia-support` 0.105.124 → **0.109.128**.
- libcamera r53 → **r59**, COSMIC Camera r6 → **r7**, Discover r53 → **r54**, plasma-mobile — **r50** (nossa versão). Veja [O que nossas mudanças afetam](PATCHES.pt-BR.md).

## Problemas conhecidos

- Com uma carga muito alta (cerca de 2,5 A, por exemplo dois apps de câmera ao mesmo tempo) o nível da bateria pode cair a 0 % em minutos com a bateria pela metade; o aparelho continua funcionando e o nível volta depois de reiniciar. Corrigido na 0.120.136.
- A bússola pode errar muito (até 150°). Corrigido na 0.125.144: a cerca de 5° de um iPhone.
- A proteção térmica só funciona até a primeira suspensão profunda: depois disso os sensores de temperatura param de ser lidos, então não há limitação de frequência nem desligamento de emergência até reiniciar. Corrigido na 0.120.136.
- Rádio FM com PipeWire: depois de um tempo o som fica lento e vira ruído. Corrigido na 0.125.144.1: um novo app de FM toca por uma fonte própria do PipeWire (conferido de ouvido).
- Impressão digital: o cadastro de um dedo parava depois do primeiro toque, então não dava para usar o desbloqueio. Corrigido na 0.126.145.
- Às vezes o carregador USB PD não negocia 9 V na inicialização, e o aparelho carrega a 5 V. Corrigido na 0.126.145.
- Firefox (0.127.146): o HEVC perde mais quadros que H.264 e VP9; quando uma página troca a fonte de um vídeo em reprodução, HEVC e VP9 são decodificados pela CPU. HEVC corrigido na 0.129.148 (18 de 735 quadros); a troca de fonte é um problema do Firefox, não corrigido.
- Sob carga, por volta de 20 %, o nível da bateria podia cair para 1 % em minutos e o celular desligar (uma verificação de tensão baixa lia a tensão dez vezes menor); um carregador parava isso. Corrigido na 0.129.148.
- Digital: a tela de bloqueio escutava o dedo só nos primeiros 30 s. Corrigido na 0.129.148 (ainda não confirmado na tela).

## Ainda não funciona

Os 64 MP completos da câmera principal (o modo do kernel existe desde a 0.123.142; fotos no COSMIC Camera desde a 0.127.146), o microfone de fones Bluetooth (HFP; funciona desde a 0.120.136). Uma conversa telefônica não foi testada. Detalhes: [Estado do hardware](HARDWARE.pt-BR.md).
