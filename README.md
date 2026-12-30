# NexoVR 1.0.2 (beta)

<p align="center"><a href="https://nexovr.app/"><img src="docs/midia/previa.jpg" alt="NexoVR" width="820"></a></p>

**[Website](https://nexovr.app/)** · **[Download](https://github.com/Lilpez/NexoVR/releases/latest)** · [X](https://x.com/lpzdev) · [Discord](https://discord.gg/FUQRkbt2ht) · Support: [Ko-fi](https://ko-fi.com/lpzdev) / [Pix](https://livepix.gg/lpzdev)

Play native PS VR2 games on a Meta Quest, from a PS5 that can run homebrew. No PS VR2 headset needed.
PS VR1 (PS4) games also work in part: that support is **experimental**.

**[Português abaixo](#português)**

> **This is a beta.** Games tested on a Quest 2 with a PS5 on 13.60: Horizon Call of the Mountain, No Man's Sky, Beat Saber, Synapse and Paint the Town Red.
> It can still have bugs and crash the game or the PS5, so save your progress first.
>
> Something broke? In the app: Settings, Advanced, Report a problem. Or [tell us here](https://github.com/Lilpez/NexoVR/issues/new/choose).

## What you need

- A PS5 that can already run payloads (ELF loader on port 9021). NexoVR does not unlock the console.
- A Meta Quest with developer mode on, and PS VR2 games installed on the PS5.
- Quest and PS5 on the same network (5 GHz or 6 GHz Wi-Fi for the Quest), or a USB cable between them.

## Tested on

**Quest 2** with a **PS5 on firmware 13.60**. Support for Quest Pro, 3 and 3S and for other firmware versions is experimental.
The original Quest (Quest 1) has its own app, `NexoVR-Quest1.apk`, with lighter settings. It is experimental too: it may stutter. Tell us how it goes.
Played by us: Horizon Call of the Mountain, No Man's Sky, Beat Saber, Synapse, Paint the Town Red VR.  
**Steam Frame** support is in the code but **not tested on a headset yet**: see [the notes](fantasma/app_quest/STEAM_FRAME.md).  
Reported working by players: Pistol Whip, Vertigo 2, Moss, Demeo, Angry Birds VR, Tennis On-Court, Switchback VR. [Full list](https://nexovr.app/games.html).

## Install

1. Install `NexoVR.apk` on the Quest (SideQuest, or `adb install NexoVR.apk`). **On a Quest 1, use `NexoVR-Quest1.apk`**: the other one closes when it opens.
2. **Close every game** on the PS5. If you just closed one, wait 1 minute.
3. Open NexoVR on the Quest and choose **Start on PS5**. The app finds the console on your network, or you type its IP.
   You can also send `NexoVR-PS5.elf` from a PC to the payload loader (port 9021).
4. Wait for "NexoVR 1.0.2 ready" on the TV.
5. Pick a game in the library. The left menu button opens the menu; hold it for one second to recenter.

After restarting the console, start NexoVR on it again. For the cable, accept "USB debugging" inside the Quest.

## Updates and reports

- **Updates:** the app checks this page when it opens. Choose **Update** in the Connection tab; the Quest asks you to confirm. Coming from 1.0.0, install the new version by hand over the old one.
- **Reports:** Settings, Advanced, Report a problem. Only when you press Send, your text, the last game opened and the app and PS5 logs go to the developer's private folder. Network addresses are removed from the logs.

## Know before you start

- This is a beta and changes games in memory while they run. **It can crash the game or the console.** Save your progress first.
- **Never send the payload right after closing a game**: wait 1 minute, or the console may crash.
- If the game pauses or the controls stop, check the DualSense: the PS5 pauses when it runs out of battery.
- PS VR1 support only starts when you open a PS VR1 game **from the NexoVR library on the Quest**, not from the PS5 home screen.
  If another game was just closed, "Opening..." can take up to 1 minute. If you never open one, it never runs.
- To turn PS VR1 support off, create an empty file `/data/nexovr/sem_vr1` on the PS5 before sending the payload.

## PS VR1 games (experimental)

**Not every game works.** Some may not open, or may close by themselves. Try yours and tell us the game and what happened.

| Game | Result |
|---|---|
| Ninja Legends (CUSA20667) | Played, about 60 fps |
| The Playroom VR (CUSA04318) | Closes when it opens |

The picture is softer than in PS VR2 games for now. The log is in `/data/nexovr/vr1/agent.log` on the PS5.
These results come from our development builds.

## License

NexoVR is made by [LPZ](https://linktr.ee/lpzdev). You can use and change it, but keep the credit and give your version another name
(`NOTICE.md`). Free software, GPL-3.0-or-later (`LICENSE`); the source is in this repository (`fantasma/`). It builds on Ghost VR, PS5VR, VIVR and others: see
`CREDITS.md`. No game files or Sony libraries are included. Not affiliated with Sony or Meta.

---

# Português

> **Versão beta.** Jogos testados num Quest 2 com PS5 13.60: Horizon Call of the Mountain, No Man's Sky, Beat Saber, Synapse e Paint the Town Red.
> Ainda pode ter erros e derrubar o jogo ou o PS5, então salve seu progresso antes.
>
> Algo deu errado? No app: Configurações, Avançado, Relatar um problema. Ou [conte aqui](https://github.com/Lilpez/NexoVR/issues/new/choose).

Jogue os jogos de PS VR2 num Meta Quest, com um PS5 que rode programas caseiros. Não precisa ter o PS VR2.
Jogos de PS VR1 (de PS4) também funcionam em parte: esse suporte é **experimental**.

## O que precisa

- Um PS5 que já aceite payloads (carregador de ELF na porta 9021). O NexoVR não desbloqueia o console.
- Um Meta Quest com o modo desenvolvedor ligado, e jogos de PS VR2 instalados no PS5.
- Quest e PS5 na mesma rede (Quest no Wi-Fi de 5 ou 6 GHz), ou um cabo USB entre os dois.

## Onde foi testado

**Quest 2** com **PS5 no sistema 13.60**. O suporte a Quest Pro, 3 e 3S e a outras versões do sistema é experimental.
O primeiro Quest (Quest 1) tem um app próprio, o `NexoVR-Quest1.apk`, com ajustes mais leves. Também é experimental: pode engasgar. Conte como foi.
Jogos que jogamos: Horizon Call of the Mountain, No Man's Sky, Beat Saber, Synapse e Paint the Town Red VR.  
Confirmados por jogadores: Pistol Whip, Vertigo 2, Moss, Demeo, Angry Birds VR, Tennis On-Court e Switchback VR. [Lista completa](https://nexovr.app/games.html).

## Instalar

1. Instale o `NexoVR.apk` no Quest (pelo SideQuest ou `adb install NexoVR.apk`). **No Quest 1, use o `NexoVR-Quest1.apk`**: o outro fecha ao abrir.
2. **Feche todos os jogos** no PS5. Se acabou de fechar um, espere 1 minuto.
3. Abra o NexoVR no Quest e escolha **Ligar no PS5**. O app acha o console na rede, ou você digita o IP.
   Também dá para enviar o `NexoVR-PS5.elf` pelo PC ao carregador de payloads (porta 9021).
4. Espere o aviso "NexoVR 1.0.2 pronto" na TV.
5. Escolha um jogo na biblioteca. O botão de menu do controle esquerdo abre o menu; segure por 1 segundo para centralizar.

Depois de reiniciar o console, ligue o NexoVR nele de novo. Para usar o cabo, aceite a "depuração USB" dentro do Quest.

## Atualizações e relatos

- **Atualizações:** o app confere esta página quando abre. Escolha **Atualizar** na aba Conexão; o Quest pede uma confirmação. Quem tem a 1.0.0 instala a versão nova na mão, por cima.
- **Relatos:** Configurações, Avançado, Relatar um problema. Só quando você aperta Enviar, o seu texto, o último jogo aberto e os registros do app e do PS5 vão para uma pasta privada do desenvolvedor. Os endereços de rede são tirados dos registros.

## Antes de começar

- É uma versão beta e altera o jogo na memória enquanto ele roda. **Pode derrubar o jogo ou o console.** Salve seu progresso antes.
- **Nunca envie o programa logo depois de fechar um jogo**: espere 1 minuto, ou o console pode cair.
- Se o jogo pausar ou os controles pararem, veja o DualSense: o PS5 pausa quando ele descarrega.
- O suporte a PS VR1 só liga quando você abre um jogo de PS VR1 **pela biblioteca do NexoVR no Quest**, não pela tela inicial do PS5.
  Se outro jogo acabou de fechar, o "Abrindo..." pode levar até 1 minuto. Se você nunca abrir um, ele nunca liga.
- Para desligar o suporte a PS VR1, crie um arquivo vazio `/data/nexovr/sem_vr1` no PS5 antes de enviar o programa.

## Jogos de PS VR1 (experimental)

**Nem todo jogo funciona.** Alguns podem não abrir ou fechar sozinhos. Teste o seu e conte qual era o jogo e o que aconteceu.

| Jogo | Resultado |
|---|---|
| Ninja Legends (CUSA20667) | Jogado, cerca de 60 quadros por segundo |
| The Playroom VR (CUSA04318) | Fecha ao abrir |

Por enquanto a imagem é menos nítida que nos jogos de PS VR2. O registro fica em `/data/nexovr/vr1/agent.log`, no PS5.
Esses resultados são das nossas versões de desenvolvimento.

## Licença

O NexoVR é feito pelo [LPZ](https://linktr.ee/lpzdev). Pode usar e modificar, mas mantenha o crédito e dê outro nome à sua versão
(`NOTICE.md`). Programa livre, GPL-3.0-or-later (`LICENSE`); o código está neste repositório (`fantasma/`). Usa trabalho do Ghost VR, PS5VR, VIVR e outros:
veja `CREDITS.md`. Não inclui arquivos de jogos nem bibliotecas da Sony. Sem ligação com a Sony ou a Meta.
