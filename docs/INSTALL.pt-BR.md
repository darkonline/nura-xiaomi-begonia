# Instalação da beta 0.109.128

[English](INSTALL.md) · [Русский](INSTALL.ru.md) · [Español](INSTALL.es.md) · Português (Brasil)

> **Isto é uma beta.** A instalação apaga tudo no aparelho. Só siga em frente se estiver pronto para voltar ao Android gravando a MIUI pelo fastboot. Uma instalação limpa a partir destas imagens não foi testada do início ao fim (veja [problemas conhecidos](#problemas-conhecidos)). Se algo der errado, abra um Issue.

## Do que você precisa

- Um **Redmi Note 8 Pro (begonia)** com o **bootloader desbloqueado**: oficialmente com o Mi Unlock, ou com o [mtkclient](https://github.com/bkerler/mtkclient).
- **MIUI 12.5 (Android 11) no aparelho antes de instalar.** O sistema depende do que a MIUI deixa no aparelho: o bootloader, o firmware do modem e as partições de calibração. Testado com a V12.5.3.0.RGGRUXM.
- Um PC com Linux, macOS ou Windows, e o `fastboot` (Android platform-tools).
- O `vbmeta.img` da **ROM fastboot oficial da MIUI** da sua região. Ele fica na pasta `images` do arquivo.
- Da versão publicada: `boot.img`, `begonia-0.109.128-rootfs.img.zst` e `SHA256SUMS`.
- `zstd` para descompactar (Linux: o pacote `zstd`; Windows: [zstd](https://github.com/facebook/zstd/releases) ou 7-Zip-zstd).

## Antes de começar: faça backup (muito recomendado)

As partições `nvram`, `nvdata`, `nvcfg`, `persist`, `proinfo`, `protect1` e `protect2` guardam **dados únicos do seu aparelho**: IMEI, endereços MAC e calibração de rádio. A instalação não mexe nelas. Mas, se algum dia forem danificadas, não há de onde recuperá-las. Faça backup com o mtkclient:

```bash
python3 mtk.py r nvram,nvdata,nvcfg,persist,proinfo,protect1,protect2 nvram.bin,nvdata.bin,nvcfg.bin,persist.bin,proinfo.bin,protect1.bin,protect2.bin
```

Guarde o backup em dois lugares.

## Nunca faça isto

- **Nunca bloqueie o bootloader de novo** (`fastboot flashing lock`, ou «clean all and lock» no MiFlash). Com um sistema que não é o original, isso deixa o aparelho inutilizável, e só o BROM consegue recuperá-lo.
- Não grave nem apague nenhuma partição além de `boot`, `userdata` e `vbmeta`.

## Instalação

1. Confira os arquivos:
   ```bash
   sha256sum -c SHA256SUMS
   ```
2. Descompacte a imagem do sistema:
   ```bash
   zstd -d begonia-0.109.128-rootfs.img.zst
   ```
3. Coloque o aparelho em modo fastboot: desligue-o e segure **Volume para baixo + Liga/desliga** até aparecer o coelho do FASTBOOT. Conecte o cabo e confira:
   ```bash
   fastboot getvar product
   ```
   Deve aparecer `product: begonia`.
4. Grave o sistema em `userdata`. Isso apaga todos os dados do Android:
   ```bash
   fastboot flash userdata begonia-0.109.128-rootfs.img
   ```
5. Grave o kernel:
   ```bash
   fastboot flash boot boot.img
   ```
6. Desative a verificação de assinaturas. Sem isso o aparelho fica em loop de inicialização:
   ```bash
   fastboot --disable-verity --disable-verification flash vbmeta vbmeta.img
   ```
7. Reinicie o aparelho:
   ```bash
   fastboot reboot
   ```

A primeira inicialização demora mais que o normal, até 2–3 minutos. Nela o sistema cresce para ocupar a partição inteira e copia a calibração de rádio (veja abaixo).

## Primeiro login

- Usuário **`user`**, senha (PIN) **`147147`**. **Troque-a imediatamente:** rode `passwd` no terminal (QMLKonsole).
- Idioma: Configurações → Idioma e região.
- Via USB o aparelho aparece como uma placa de rede: `ssh user@172.16.42.1`.
- Para copiar arquivos do PC, mude o USB para o modo de arquivos (MTP): o app «Modo USB» ou o botão das configurações rápidas → «Transferência de arquivos». Aí o aparelho deixa de ser uma placa de rede; o cartão SD aparece como um segundo armazenamento. Para voltar: «Rede com um computador». O mesmo pelo terminal:

   ```bash
   gdbus call --system --dest com.meego.usb_moded --object-path /com/meego/usb_moded --method com.meego.usb_moded.set_mode mtp_ffs_mode
   ```

   Para voltar à rede: o mesmo comando com `developer_mode`.

## O que a primeira inicialização faz

O serviço `begonia-import` **só lê** as partições que a MIUI deixou e copia delas para `/var/lib`:

- a calibração e os endereços MAC do Wi-Fi e do Bluetooth (`nvdata`);
- a NVRAM do modem (`nvdata`, `protect1`, `protect2`) e a configuração do modem (`vendor`);
- o arquivo do GPS (`nvdata`);
- o programa do leitor de digitais (`vendor`; faz parte do firmware do aparelho e não é distribuído na imagem).

Nada é gravado nessas partições. Seus dados (IMEI, MACs) não estão na imagem: cada aparelho tem os seus. Se o serviço não encontrar uma partição (por exemplo, porque foi apagada), ele avisa no log: `journalctl -u begonia-import`. Para rodá-lo de novo: `sudo /usr/lib/begonia-import/begonia-import.sh --force`.

## Rede móvel

Para o LTE o modem precisa do nome do ponto de acesso (APN) da sua operadora. Manualmente, ele é definido assim:

```bash
sudo mmcli -m any --3gpp-set-initial-eps-bearer-settings="apn=internet,ip-type=ipv4v6"
```

Normalmente isso não é preciso: uma vez por SIM, o serviço `begonia-apn` procura o APN da operadora do SIM no banco de dados mobile-broadband-provider-info e o define. Defina manualmente se a operadora não estiver no banco de dados ou o APN estiver errado; troque `internet` pelo APN da sua operadora. Os dados móveis são configurados em Configurações → Rede móvel → Pontos de acesso.

## Atualizações

- **Nunca rode `sudo apk upgrade -a`.** Ele troca nosso kernel e nossos pacotes pelas versões do repositório do postmarketOS, e você perde o Wi-Fi, o modem, a suspensão e as câmeras.
- Um `sudo apk upgrade` simples é seguro enquanto o repositório do postmarketOS não tiver um pacote `linux-postmarketos-mediatek-mt6785` mais novo que `6.16.4-r109`. Confira antes de atualizar: `apk version linux-postmarketos-mediatek-mt6785`.
- As novas versões beta saem aqui, como imagens e pacotes `.apk`. Instale os pacotes com `sudo apk add --allow-untrusted <arquivo>.apk`. Os pacotes da 0.109.128 são compilados para o Nura v26.12. A partir da 0.105.124, baixe todos os `.apk` da versão para uma pasta e instale-os juntos: `sudo apk add --allow-untrusted *.apk`, depois reinicie. Não os instale sobre a 0.78 (v26.06): para sair da 0.78 é preciso uma instalação limpa a partir das imagens.

## Problemas conhecidos

- Uma instalação limpa a partir destas imagens não foi testada do início ao fim. Os pacotes em si (o kernel e os serviços) rodam no aparelho do desenvolvedor, e a imagem é montada com os mesmos pacotes.
- No log de inicialização aparecem umas 10 linhas `mtk-iommu ... fault`: a tela ainda está lendo a imagem do bootloader. São inofensivas.
- Às vezes o carregador USB PD não negocia 9 V na inicialização, e o aparelho carrega a 5 V. Reconecte o cabo. Corrigido na 0.126.145.
- Se o aparelho foi ligado ao conectar um carregador, ele mostra a tela de carga. Para iniciar o sistema, segure o botão liga/desliga por 2 s. Ainda não há tela de inicialização: por cerca de 20 s depois do logotipo do bootloader a tela fica preta com a luz de fundo acesa. Isso é normal.
- O painel de modo USB do sistema some logo depois que o cabo é conectado; mude o modo pelo app ou pelo botão «Modo USB».
- Discover: a página «Catálogo completo» mostra no início só alguns apps; a lista inteira fica em «Catálogo completo → Mais».
- A página de configurações de tela não cabe na tela; o brilho automático tem seu próprio botão nas configurações rápidas. Corrigido na 0.127.146.
- Com uma carga muito alta (cerca de 2,5 A, por exemplo dois apps de câmera ao mesmo tempo) o nível da bateria pode cair a 0 % em minutos com a bateria pela metade. O aparelho continua funcionando; o nível volta depois de reiniciar. Corrigido na 0.120.136.
- O SSH está ativado e aberto em todas as redes, inclusive no Wi-Fi, com a senha `147147`. **Troque a senha antes de entrar em uma rede Wi-Fi**, ou desative o SSH: `sudo systemctl disable --now sshd`.

## Voltar ao Android

Grave a ROM fastboot oficial da MIUI com o MiFlash no modo **«clean all»** (não «clean all and lock»), ou com `flash_all.sh` / `flash_all.bat` (não `flash_all_lock`).
