# Nobara Launcher PS4 v0.1.6 — diagnostico seguro, firmware 14.02

**Esta versao nao inicia Linux.** Depois de dois desligamentos e CE-36329-3 no console de teste, removemos o caminho de envio pelo BinLoader. O launcher conserva a interface, solicitacao de acesso GoldHEN, explorador e selecao salva. Nenhum payload e executado. O kernel do Multiboot e o carregador 14.02 nao foram alterados; a causa do desligamento permanece nao confirmada. Nao use v0.1.5 para repetir o boot enquanto a causa nao for isolada.

## Como usar
1. Ative GoldHEN normalmente. Nao precisa ativar BinLoader.
2. Instale o PKG de diagnostico. Abra e pressione X. Aguarde a leitura dos quatro arquivos (~30 MB).
3. Envie foto e /data/nobara-launcher.log via FTP. SHA256 BETA8 mostra OK ou ERRO para BZ, INIT, ARGS e PAYLOAD; o log inclui hashes lidos/esperados. Um arquivo de boot personalizado tambem pode divergir; isso nao prova corrupcao.
4. Quadrado abre o navegador; X escolhe; O volta; Triangulo dentro do navegador limpa a selecao salva. Fora dele, Triangulo nao inicia nada. O encerra.
5. Informe a versao GoldHEN, CUH e southbridge em Configuracoes > Sistema > Informacoes do sistema. GH SDK nao representa a versao comercial do GoldHEN. USB PASTAS LEGIVEIS indica diretorios acessiveis, nao comprova dispositivos conectados.

## Verificacao
Hashes oficiais da [release beta.8](https://github.com/blue0x1/ps4-multiboot/releases/tag/v1.5.0-beta.8) fixados no codigo. O Nobara rootfs e verificado apenas pelo cabecalho/tamanho; teste sua integridade separadamente no PC com xz -t ou 7-Zip. Nao copia, extrai, apaga ou formata dados Linux. Log e configuracao em /data sao as unicas gravacoes do launcher.

## Registro do kernel
Ative o Klog Server do GoldHEN e no PC execute tools/capturar_klog.ps1 -IP <IP-do-PS4> (porta 3232; captura passiva de ate 180 segundos). O arquivo pode estar vazio ou terminar antes da falha. Nao envia dados nem payloads. O script nao foi testado em PS4/Windows neste build. Se um teste de boot for autorizado posteriormente, a documentacao do Multiboot orienta usar o menu PayLoader do GoldHEN e um pendrive FAT32 com rotulo PS4BOOT para coletar logs. Nao repita o boot antes de conferir diagnostico e backup.

## Build
[Actions](https://github.com/kauanbraga125-sketch/linux-ps4/actions): artefato NobaraLauncher-PS4-FW1402-v0.1.6. Testes host incluem vetores SHA-256, arquivos ausentes/alterados, selecao e arquivos >4 GiB. Nenhum teste host executa o payload. O SDK OpenOrbis v0.5.4 e verificado por SHA-256.

## Creditos
Codigo novo MIT. PS4 Multiboot, WebKitty, GoldHEN e OpenOrbis sao projetos independentes e preservam suas licencas. ID NBRA00001. Uso experimental em console proprio.
