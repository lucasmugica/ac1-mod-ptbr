# Assassin's Creed 1: collectibles on the map, undetectable mode and Brazilian Portuguese

*[Versão em português](README.md)*

A mod pack for **Assassin's Creed: Director's Cut** (Steam), the first game. Made and used on a PS5 with [Playden](https://github.com/leolobato/playden-ps5).

| Part | What it does |
| --- | --- |
| **Collectibles on the map** | All 420 flags and 60 Templars show on the game's own map and disappear as you collect them |
| **Collecting minimap** (optional) | The minimap shows only flags and Templars, and sees 5x farther |
| **Undetectable** (optional) | Guards don't notice you. Hold L3 + R3 to turn it on or off |
| **Brazilian Portuguese** | Menus, tutorials, missions and letters, plus subtitles for dialogue |

Each part works on its own. Your save is never modified.

![Damascus map with the missing flags and Templars](imagens/mapa-tudo.jpg)

## Install

You need to own the game. **Close it first.** The installer asks its questions in Portuguese, so the command line is easier in English:

```powershell
# PC: map and undetectable mode only, no translation
powershell -ExecutionPolicy Bypass -File .\instalar.ps1 -Pasta "C:\path\to\Assassin's Creed" -Partes mapa,indetectavel

# Same, with the collecting minimap
powershell -ExecutionPolicy Bypass -File .\instalar.ps1 -Pasta "C:\path\to\Assassin's Creed" -Partes mapa,minimapa,indetectavel

# PS5 with Playden, over FTP
powershell -ExecutionPolicy Bypass -File .\instalar.ps1 -Ps5 192.168.0.10 -Porta 2121 -Partes mapa,indetectavel

# Undo everything
powershell -ExecutionPolicy Bypass -File .\instalar.ps1 -Pasta "C:\path\to\Assassin's Creed" -Acao remover
```

**By hand:** in the game folder, rename `binkw32.dll` to `binkw32_orig.dll`. Then copy `binkw32.dll` from `pacote`, plus `ac1-mapa.bin` for the map (or `ac1-mapa-coleta.bin` renamed to `ac1-mapa.bin` for the map with the collecting minimap) and `ac1-invisivel.txt` for undetectable mode.

**Controller:** put `EaglePatchAC1.asi` and `EaglePatchAC1.ini` from [EaglePatch](https://github.com/Sergeanur/EaglePatch/releases) in the `terceiros` folder before installing, or straight in the game folder. No ASI loader needed. On Playden, set Controller to "Xbox controller" **and** Controller layout to the "Gamepad" template.

## Use

Change the map filter to choose what you see:

| Filter | Shows |
| --- | --- |
| 1st, all objectives | Flags (light) and Templars (red) |
| 2nd, all elements | The normal game map, without our markers |
| 3rd, objectives | Flags only |
| 4th, optional objectives | Templars only |

A Templar's marker is his spawn point, so he may stand a few metres away.

While you have a Player Marker placed, the minimap shows only that marker. Collect that flag or kill that Templar and the marker clears itself, bringing the other icons back.

**Collecting minimap** (`minimapa` part, best after finishing the story): the minimap shows only the flags and Templars you are missing, hides mission icons, and sees 5x farther, with up to 26 markers, always the nearest ones. Hiding spots still show while you are being chased. Placing a Player Marker brings back the normal zoom. The big map doesn't change. For another zoom, from 1 to 20, run for example `python fonte/mapa/gerar-mapa.py 27 8` and install again.

Undetectable starts on when installed. Hold **L3 + R3** for just over half a second: long rumble is on, short rumble is off. Put `0` in `ac1-invisivel.txt` to start off. Turn it off in missions that need a fight or need you to be seen.

## Tested

- **PS5 with Playden 0.13.0, DirectX 10 version, Steam:** every part was used in real play.
- **Installer:** tested on a PC folder and against a test FTP server, not yet against a real PS5's FTP server.
- **Windows PC:** should work, but nobody has played it that way yet.
- **DirectX 9 version:** not tested in play. Undetectable mode only half works there.

If something fails, open an issue with `ac1-conquistas.log` from the game folder.

Code and translation were made with AI help. See [CREDITOS.md](CREDITOS.md) for the other people's work this relies on. Fan project, not affiliated with Ubisoft or Playden. The game is not included.
