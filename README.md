# Nobara Launcher PS4 v0.1.5 experimental (firmware 14.02)

Um aplicativo homebrew que valida a presenca dos arquivos do PS4 Multiboot e envia o carregador original ao BinLoader do GoldHEN exclusivamente em 127.0.0.1:9090. O aplicativo nao instala drivers, nao altera particoes e nao incorpora a distribuicao Linux. O PKG abre uma interface SDL de diagnostico, sem iniciar o Linux. X solicita acesso GoldHEN por acao explicita e verifica os diretorios e arquivos. Triangulo prepara o boot somente apos sucesso, e X confirma. O cancela. Usa a convencao SDK/CF do USB Link Fixer v1.3.1; a resposta de acesso e os testes de leitura continuam independentes. Exibe errno, tamanho e assinatura dos arquivos, e probes native/POSIX. A leitura parcial nao verifica a integridade completa da distribuicao. O log opcional fica em /data/nobara-launcher.log. O Multiboot e quem instala e inicia o Linux.

## Build

Aba [Actions](https://github.com/kauanbraga125-sketch/linux-ps4/actions): selecione a compilacao bem-sucedida e baixe o artefato NobaraLauncher-PS4-FW1402-v0.1.5. Inclui PKG, SHA-256, README e script de download dos arquivos originais. O host executa 21 testes de verificacao (sem executar payloads). O OpenOrbis v0.5.4 e verificado por SHA-256.

## Instalacao e primeiro teste (firmware 14.02)

1. Faca backup dos saves e dados importantes. Confirme o modelo CUH; Baikal continua experimental. Nao altere o firmware.
2. Baixe os quatro arquivos da [release original Multiboot beta 8](https://github.com/blue0x1/ps4-multiboot/releases/tag/v1.5.0-beta.8) ou use tools/baixar_multiboot.ps1 no Windows (verifica SHA-256). Use exclusivamente linux-2048mb-14.02.bin, de 538048 bytes. Nao abra o PKG v0.1 anterior.
3. Use GoldHEN FTP, porta 2121, transferencia **binaria**. Nao sobrescreva outros arquivos sem backup.

| Arquivo | Pasta no PS4 |
| --- | --- |
| bzImage, initramfs.cpio.gz, bootargs.txt | /data/linux/boot/ |
| linux-2048mb-14.02.bin | /data/payloads/ |
| nobara-ps4-rootfs.tar.xz | /user/home/ |

4. O Nobara deve ser um rootfs x86_64, nao imagem ISO ou disco. Nao extraia. Verifique a integridade no PC com xz -t (Linux/WSL) ou 7-Zip Testar.
5. Teste o boot do Multiboot original pelo GoldHEN primeiro. Selecione Nobara e Install to PS4. O upstream usa um arquivo de imagem no HD e deixa 10 GB livres para o sistema; nao prossiga se houver solicitacao de formatar o HD. Escolha tamanho suficiente para Nobara e jogos. A primeira inicializacao pode ficar sem sinal por 1-2 minutos. A documentacao upstream informa que no firmware 14.02 a primeira tentativa pode desligar o PS4; se isso ocorrer, verifique o console antes de repetir. Nao interrompa uma instalacao em andamento.
6. Instale o PKG v0.1.5 FW1402 experimental, ative o BinLoader local no GoldHEN e abra o aplicativo. Confira a tela, pressione X para verificar acesso e arquivos. Envie uma foto da tela ou o log antes de tentar o boot. Somente se o diagnostico passar, Triangulo prepara a confirmacao e X inicia; O cancela. Com apenas uma distro instalada, o Multiboot inicia automaticamente; com varias, pode mostrar o menu. O aviso de envio nao prova que o boot deu certo.

## Medicao real de arquivos (14.02)

O teste no console da v0.1.4 confirmou acesso GoldHEN e leitura de arquivos, mas os valores de stat.st_size ficaram consistentes com blocos alocados de 512 bytes, nao bytes. A v0.1.5 mede cada arquivo regular aberto com fseek/ftell em 64 bits, sem confiar no campo de tamanho do stat. O tamanho exato do payload 538048 bytes continua obrigatorio. Os testes host incluem um arquivo esparso maior que 4 GiB. A medicao no console ainda deve ser confirmada.

## Localizacao manual e caminho salvo

Pressione Quadrado para abrir o navegador (interno /user/home, /data, USB0-7). Use o direcional, X para abrir uma pasta ou selecionar arquivo, O para voltar. Triangulo no navegador limpa a selecao salva. O launcher verifica cabecalho e guarda a selecao em /data/nobara-launcher-selection.cfg, revalidada automaticamente no proximo X. Nao copia, move, renomeia nem apaga arquivos Linux. A selecao deve estar diretamente em /user/home e ter nome <nome>-ps4-rootfs.tar.xz, .tar.gz, .tar.bz2 ou <nome>-ps4.img para o Multiboot original encontra-la. Fora desse padrao o boot fica bloqueado ate corrigir o local/nome e selecionar de novo (ou limpar a selecao). A leitura de assinatura nao verifica integridade completa nem identifica o sistema operacional. Imagens sao verificadas pelo magic ext4. Se houver varias distros, a escolha final ocorre no Multiboot. O boot ainda exige Triangulo e X, sem envio automatico.

## GPU

Nao instale ps4-mesa.tar.xz automaticamente: a release requer glibc >= 2.38 e o Nobara de 2022 pode ser antigo demais. Os drivers originais tambem podem ser incompativeis com o kernel novo. Verifique glxinfo -B e vulkaninfo --summary; llvmpipe/lavapipe indicam renderizacao por software. FPS e funcionamento em hardware nao verificados.

## Creditos e licencas

Codigo novo MIT. Os componentes externos sao baixados da fonte original, nao incorporados neste repositorio. PS4 Multiboot (GPL-2.0), OpenOrbis e Nobara conservam suas licencas. Consulte https://github.com/blue0x1/ps4-multiboot e https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain. Nao afiliado aos projetos originais. ID NBRA00001 provisorio. Uso experimental em console proprio.
