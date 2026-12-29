# ConkerLive-Reloaded-PS5-Builder

Build **Conker: Live & Reloaded** (the 2005 game for the original Xbox) as a native PS5 homebrew title from **your own disc image**.
Choose your settings on the PC, then create a complete **PPSA91989** folder ready to transfer to your console.

*[Leer en español](README.es.md)*

![Files page](docs/screenshots/files.png)

> **Status: early.** Version 0.1.0 starts and plays on a PS5 with firmware 14.23. Steady 120 pictures a second at the highest quality is not
> reached yet: choose 60, or a lower quality, if the picture is not smooth. Please report with your log.

> **New in 0.1.2**
> - Water shows again: rivers and pools could stay invisible, and some particles too
> - Saves and settings are kept outside the title's folder, so an update no longer deletes them
>
> **New in 0.1.1**
> - The picture and the music on the PS5's home screen come from your own disc: the builder takes them from it on your PC
> - The picture is redrawn for 4K by a small neural network that is part of the builder ([Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN)). Nothing is sent anywhere
> - Waits in the graphics driver no longer keep the processor busy (from [PS5SX2](https://github.com/Swordpdf/PS5SX2))

## What is this?

- **It is a Windows program, not the game.** You give it your disc image and it makes a PS5 title out of it, on your PC.
- **It is not an emulator.** The game's Xbox code is translated to C++ and compiled for the PS5's processor. Its graphics are drawn through
  Vulkan, up to 4K and 120 pictures a second.
- **It is not a download of the game.** Without your own disc there is nothing to play.

## No game files, no affiliation

This is an unofficial, non-commercial fan project. It is **not affiliated with, endorsed by or connected to Microsoft, Rare, Sony or any other
rights holder**.

- We only share code. **No game code, graphics, sound, disc image, firmware or encryption key is included** in this repository or its releases.
- **You need your own copy of the game.** The builder reads your disc image on your own PC and does not change it. Do not ask for one here.
- The folder it creates contains your copy of the game. It is for your own use: **do not share it**, and do not share its `eboot.bin`.

Read [LEGAL.md](LEGAL.md) before you use or share this project. Rights holders will find there how to reach us.

The builder makes the title's icon, background and home screen music from **your disc image**, on your PC. They only go into your folder: do not
add them to this repository or to a release. The drawings that are here, of a horse chestnut, are original ([`ps5/make_art.py`](ps5/make_art.py)).

## What you need

- Windows 10 or 11, 64-bit, with about 12 GB of free space. 8 GB of memory or more is better.
- Your own **Conker: Live & Reloaded for the original Xbox, European edition**, dumped as an `.iso`. Other editions are not supported yet.
- A PS5 homebrew setup that supports native titles, using [ShadowMountPlus](https://github.com/drakmor/shadowMountPlus). Tested on firmware 14.23.

## Step by step

### 1. Prepare the builder

1. Open **[Releases](https://github.com/v0idwalker-ai855/ConkerLive-Reloaded-PS5-Builder/releases)** and download the **ConkerLive-Reloaded-PS5-Builder** ZIP, not the "Source code" files.
   Extract **all of it** and keep the `toolchain` folder beside the program.
2. Dump your own disc to an `.iso` file.
3. Open **ConkerLive-Reloaded-PS5-Builder.exe**. It uses your system's language; change it at the bottom left.

### 2. Go through the pages

| Page | What to do |
| --- | --- |
| Files | Drop your `.iso` into the window and choose the output folder |
| Cover | Shows the picture and plays the music that the PS5's home screen gets from your disc. Nothing to choose |
| Graphics, Picture, Controls, Camera, General | The settings the game starts with. You can change them later on the console |
| Build | Press **Create PS5 folder**. Your disc's program is translated and compiled on your PC, which takes several minutes |

### 3. Copy it to the PS5

1. Start an FTP server on the console and connect to it from your PC, with FileZilla for example.
2. Copy the whole **PPSA91989** folder to **/data/homebrew/**.
3. Mount it with ShadowMountPlus. The game appears on the home screen.

### 4. Play

The settings screen opens first. Close it to start the game. Press **L3 + R3** to open it again while playing.

### Update a title you already have

Build the folder again and replace only `eboot.bin` and `sce_sys`. From version 0.1.2 on, your settings and saves
are in `/data/ConkerLive-Reloaded` on the console, outside the title's folder, so you can also delete the folder before you copy the new one.

**Coming from 0.1.0 or 0.1.1:** do not delete the old folder. Replace the two files in it and start the game once: it copies your saves out of
`userdata` by itself.

![Graphics page](docs/screenshots/graphics.png)

## Settings

The PC builder and the settings screen on the console have the same main options; the console has more of them.

| Setting | What it does |
| --- | --- |
| Quality | Sets resolution, MSAA, SMAA and anisotropic filter together |
| Frames per second | 30 as on the Xbox, 60 or 120. The pictures in between are drawn from the game's real 3D scene |
| Steady frame rate | The 3D's resolution goes down by itself in heavy scenes, and up again after them |
| Sharpening | 100 % at first |
| Buttons | Every button can be changed. The game shows PlayStation buttons |
| Square hits straight away | One button takes out the pan or the bat, swings and puts it away. Off: as on the Xbox, taking it out and swinging are two buttons |
| Game language | Follows the console's language, or one you choose |

The builder is in 15 languages: English, 简体中文, हिन्दी, Español, Français, العربية, বাংলা, Português, Русский, اردو, Bahasa Indonesia, Deutsch, 日本語, 한국어,
Türkçe. The screen on the console is in English, Spanish, French, German, Italian and Portuguese. Except for English, no native speaker has checked
them yet. Corrections are welcome in [`i18n`](i18n).

## Files

| Path inside PPSA91989 | Contents |
| --- | --- |
| eboot.bin | The title, with the code compiled from your disc |
| sce_sys/, sce_module/ | Title metadata, icon, background and runtime module |
| assets/ | Your disc image and the settings of the first start |
| userdata/ | Settings and saves of versions before 0.1.2. Now they are in `/data/ConkerLive-Reloaded` |
| logs/console.log, logs/startup.log | Logs: attach both when you report a problem |

The builder's own log is `%LOCALAPPDATA%\ConkerLive-Reloaded-PS5-Builder\last-build.log`.

## Problems

| What happens | What to try |
| --- | --- |
| The builder does not accept the disc | Only the European edition works for now |
| The build stops | Check the free space and that the whole ZIP was extracted. Look at `last-build.log` |
| The game closes on the PS5 | Report it with `logs/console.log` and `logs/startup.log` |
| The game is slow or jerky | Choose 60 frames per second or a lower quality. Then report it with `logs/console.log`: its `pace:` lines show where the time goes |
| Something appears a moment late the first time | The graphics programs of a place are prepared while you play it the first time. The next time they are ready |

Open an **issue** to report a problem and say which console firmware you use. Never attach the disc image, `eboot.bin` or any other game file.

## How it works

1. The builder checks your disc's `default.xbe` by its SHA-1 and translates its machine code to C++ with the recompiler of
   [Live & Recompiled](https://github.com/Mabec-games/live-and-recompiled).
2. Clang compiles the result for the PS5. LLD links it with the runtime and the RADV Vulkan driver.
3. The program is converted to the console's format and put into the title folder with your disc image.

`ps5/image_symbols.h` and `engine/src/conker/game.toml` hold addresses and names of functions, not game code.

## Build it from source

On Ubuntu 24.04, with the packages listed at the top of [`scripts/build_ps5.sh`](scripts/build_ps5.sh):

```sh
scripts/build_ps5.sh   # the PS5 SDK, RADV and the runtime; no game needed
scripts/build_kit.sh   # the Windows builder and its toolchain folder, in dist/
```

| Folder | Contents |
| --- | --- |
| builder | The Windows program |
| engine | Live & Recompiled with the changes for the PS5 |
| ps5 | The title: start-up, controller, sound, art, the driver's patch |
| i18n | The builder's texts in 15 languages |
| scripts | Build scripts |

## Credits

**This project is built on [Live & Recompiled](https://github.com/Mabec-games/live-and-recompiled) by Mabec-games**, which does the hard part: the
recompiler, the Xbox runtime and the renderer. The idea of a PC builder, the native start-up code, the linking and the packaging come from
[TheSimpsonsGame-PS5-Builder](https://github.com/LoZazaMastro/TheSimpsonsGame-PS5-Builder) by LoZazaMastro. Thank you!

The full list is in [CREDITS.md](CREDITS.md).

## License

[GPL-3.0](LICENSE). Parts by others keep their own licenses, listed in [CREDITS.md](CREDITS.md). No warranty.
