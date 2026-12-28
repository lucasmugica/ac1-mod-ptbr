# Assassin's Creed 1: português, mapa de colecionáveis e indetectável

*[English version](README.en.md)*

Um pacote para o **Assassin's Creed: Director's Cut** (Steam), o primeiro jogo, de 2008. Feito e usado no PS5 com a [Playden](https://github.com/leolobato/playden-ps5).

| O que faz | Como fica |
| --- | --- |
| **Tradução pt-BR** | Menus, tutoriais, missões, cartas e e-mails em português |
| **Legendas pt-BR** | O jogo original não tem legenda nenhuma. Aqui as conversas e as falas de rua ganham legenda em português |
| **Colecionáveis no mapa** | As 420 bandeiras e os 60 templários aparecem no mapa do próprio jogo e somem conforme você pega |
| **Minimapa de coleta** (opcional) | O minimapa mostra só bandeiras e templários, e enxerga 5x mais longe |
| **Indetectável** (opcional) | Os guardas não te notam. Liga e desliga segurando L3 + R3 |

Cada parte funciona sozinha: instale só o que quiser. Nada altera o seu save.

![Mapa de Damasco com as bandeiras e os templários que faltam](imagens/mapa-tudo.jpg)

## Instalar

Você precisa ter o jogo. **Feche o jogo antes.**

1. Baixe este repositório: botão verde **Code**, depois **Download ZIP**, e extraia numa pasta.
2. Para usar controle, baixe também o [EaglePatchAC1](https://github.com/Sergeanur/EaglePatch/releases) e coloque `EaglePatchAC1.asi` e `EaglePatchAC1.ini` na pasta `terceiros`.
3. Clique duas vezes em `INSTALAR.cmd` e responda as perguntas.

O instalador guarda a sua `binkw32.dll` original na pasta `backup`, confere cada arquivo depois de copiar e não mexe em nada que não reconheça.

### PS5 com a Playden

- Ligue um servidor FTP no PS5 e tenha em mãos o IP e a porta. No instalador, escolha a opção 2.
- Na Playden, abra as configurações do jogo e, em Controls:
  - **Controller**: Xbox controller
  - **Controller layout**, em Templates: Gamepad
- As duas opções são necessárias. Só trocar a primeira deixa os botões mandando teclas do teclado.
- Se a Playden reinstalar o jogo, rode o instalador de novo.

### Instalar na mão

1. Na pasta do jogo, renomeie `binkw32.dll` para `binkw32_orig.dll`.
2. Copie para lá os arquivos da pasta `pacote`. Se não quiser alguma parte, deixe de fora:

| Parte | Arquivos |
| --- | --- |
| Base (sempre) | `binkw32.dll` |
| Tradução | `ac1-ptbr.bin` |
| Legendas | `SubtitleSynchAC1.asi`, `SubtitleSynchAC1.ini`, `subtitles.json`, `subtitles_secondary.json`, `subtitles.ttf` |
| Mapa | `ac1-mapa.bin` |
| Mapa com o minimapa de coleta | `ac1-mapa-coleta.bin`, renomeado para `ac1-mapa.bin` (um ou outro, não os dois) |
| Indetectável | `ac1-invisivel.txt` |

3. Controle: copie também os dois arquivos do EaglePatchAC1 para a pasta do jogo. Não precisa do ASI Loader, a `binkw32.dll` daqui já carrega ele.

Pasta do jogo na Playden: `/data/playden/games/15100` (memória do console) ou `/mnt/ext1/playden/games/15100` (M.2).

## Usar

**Idioma.** Deixe o jogo em **inglês**. A tradução troca o texto inglês na hora de mostrar.

**Mapa.** Mude o filtro da legenda na tela do mapa:

| Filtro | Mostra |
| --- | --- |
| Todos os Objetivos | Bandeiras (claras) e templários (vermelhos) |
| Todos os Elementos | O mapa normal do jogo, sem as nossas marcas |
| Objetivos | Só bandeiras |
| Objetivos opcionais | Só templários |

As marcas próximas também aparecem no minimapa. A do templário mostra onde ele nasce, então ele pode estar alguns metros ao lado. Ponha o Marcador do Jogador (X no controle) em cima de uma marca para seguir a direção.

**Minimapa limpo.** Com um marcador posto, o minimapa mostra só ele e esconde os outros ícones. Ao pegar a bandeira ou matar o templário marcado, o marcador some sozinho e os outros ícones voltam. Para desligar isso, rode `python fonte/mapa/gerar-mapa.py 3` e instale de novo.

**Minimapa de coleta.** Para caçar o que falta depois de zerar. No instalador, responda "s" na pergunta do minimapa. Aí ele:

- mostra só as bandeiras e os templários que faltam, sem os ícones das missões (os esconderijos ainda aparecem quando você está fugindo);
- enxerga 5x mais longe que o normal, com até 26 marcas, sempre as mais próximas;
- volta ao zoom normal quando você põe um marcador, para chegar no lugar certo.

O mapa grande continua igual, com todas as missões. Para outro zoom, de 1 a 20, rode por exemplo `python fonte/mapa/gerar-mapa.py 27 8` e instale de novo. Para voltar ao minimapa normal, instale de novo respondendo "n".

![Só os templários no mapa](imagens/mapa-templarios.jpg)

**Indetectável.** Começa ligado quando instalado. Segure **L3 + R3** por pouco mais de meio segundo: vibração longa ligou, vibração curta desligou. Para começar desligado, troque o `1` por `0` dentro do `ac1-invisivel.txt`. Desligue nas missões que exigem luta ou ser visto. Se você ligar no meio de uma briga, ela ainda precisa terminar.

**Ícones do PlayStation na tela.** Não fazem parte deste pacote. Use o [mod do Samael no Nexus](https://www.nexusmods.com/assassinscreed/mods/71), que funciona junto. A tradução já chama os botões de L1, R1, L2 e R2.

## Remover

Rode o `INSTALAR.cmd` e escolha "remover tudo". Na mão: apague os arquivos da tabela e renomeie `binkw32_orig.dll` de volta para `binkw32.dll`.

## O que foi testado

- **PS5 com a Playden 0.13.0, versão DirectX 10 do jogo, Steam:** tudo o que está aqui foi usado jogando.
- **O instalador** foi testado numa pasta de PC e contra um servidor FTP de teste. Ainda não foi usado contra o FTP de um PS5 de verdade.
- **PC com Windows:** deve funcionar, mas ninguém jogou assim ainda.
- **Versão DirectX 9 (`AssassinsCreed_Dx9.exe`):** não testada jogando. O indetectável só funciona pela metade nela.

## Problemas conhecidos

- Algumas palavras continuam em inglês, como "Legend" e "Back" na tela do mapa.
- Algumas missões podem não avançar com o indetectável ligado.
- Um antivírus pode reclamar da `binkw32.dll`, por ela entrar no lugar de um arquivo do jogo. O código está em `fonte`, dá para ler e compilar.

**Não funcionou?** Abra uma issue com o arquivo `ac1-conquistas.log`, que aparece na pasta do jogo. Cada parte escreve uma linha nele: `TEXTOS`, `MOD`, `INVISIVEL` e `MAPA`, terminando em `ok` ou `ERRO` com o motivo.

## Corrigir ou mudar

- **Uma legenda:** edite `pacote/subtitles.json` ou `subtitles_secondary.json` e copie para a pasta do jogo.
- **Um texto de menu:** edite `fonte/traducao/textos.txt` e rode `python fonte/traducao/gerar-bin.py`.
- **O mapa:** as posições estão em `fonte/mapa/posicoes.csv`. Depois rode `python fonte/mapa/gerar-mapa.py`.
- **A DLL:** `fonte/compilar.ps1`, só precisa do LLVM.

Correções de tradução são bem-vindas. A tradução e o código foram feitos com ajuda de IA, então pode haver frase estranha.

## Como funciona

O jogo carrega uma `binkw32.dll`, a biblioteca de vídeo. A daqui entra no lugar dela, repassa as 66 funções para a original e faz as mudanças na memória. Nenhum arquivo do jogo é alterado além dessa troca de nome.

- **Tradução:** intercepta a busca de textos e só troca quando o código e o texto em inglês batem.
- **Mapa:** o jogo tem ícones prontos de bandeira e templário que não usa. A DLL passa as posições pela mesma função que desenha os outros marcadores e lê na memória quais você já pegou.
- **Indetectável:** usa um modo "Invisible" que os desenvolvedores deixaram no jogo e faz os guardas te tratarem como escondido.

## Créditos

O controle, os ícones e o programa que desenha as legendas são trabalho de outras pessoas. Veja [CREDITOS.md](CREDITOS.md).

Projeto de fã, sem ligação com a Ubisoft nem com a Playden. Assassin's Creed é marca da Ubisoft. Este repositório não inclui o jogo.
