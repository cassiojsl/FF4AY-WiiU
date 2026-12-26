# Final Fantasy IV: The After Years for the Wii U

A native Wii U port of Final Fantasy IV: The After Years (WiiWare). It runs the original Wii code on the Wii U's processor, of the same family, with the picture, the sound, the
controllers and the files made anew for the console: 720p on the TV and the GamePad, at 60 frames a second.

It uses your own copy of the game: **the game itself is not included here or in the download**. The port reads the WAD you put in its folder.

This is an unofficial fan project, not affiliated with Square Enix or Nintendo. Final Fantasy is a trademark of Square Enix.

## What you need

- A Wii U with [Aroma](https://aroma.foryour.cafe), or [Cemu](https://cemu.info) on a PC.
- The WAD of the game, the American one (WF4E). That of the DLC is optional.

## Install

1. Unpack `ff4tay.zip` at the root of the SD card. It makes `wiiu/apps/ff4tay/`.
2. Put the WAD of the game in that folder and, if you have it, that of the DLC. Any name will do.
3. Open the game from the Wii U's menu. If something is missing, it says what.

More in [docs/install.md](docs/install.md), which comes in the download as `INSTALL.txt`.

The Wii's common key opens the encrypted WAD. It is looked for in the folder (`common-key.bin`), then in the console itself, and only then, if you press A, is it read from [Dolphin's source code](https://github.com/dolphin-emu/dolphin) on GitHub. To bring your save from the Wii, copy it to the SD card with the Wii's own menu: if the port has none, it takes it from there.

## Controllers

| Action | GamePad, Pro Controller, Classic | Wii Remote on its side |
|---|---|---|
| Walk, move the cursor | pad or left stick | pad |
| Confirm | A | 2 |
| Cancel | B | 1 |
| Open the menu | X | A |
| Random battles off and on, while walking | press the right stick | – |
| Faster walking on and off, while walking | press the left stick | – |

HOME opens the Wii U's menu. In Options, Controls changes what each button does.

## Options

At the title and, in a story, in the game's menu, under Settings. Almost all of it works at once, the language too.
The new dungeon and the way back to the Blue Planet take opening their tale again; and the music and doors of the maps, changing maps.

| Page | What there is |
|---|---|
| Picture | widescreen or 4:3; filter (Sharp, Bilinear, Soft, Scanlines, CRT); saturation; smooth, pixel or classic letters; the battle bar to the edges of the screen or with the original's margin (only in widescreen) |
| Sound | volume |
| Controls | what each button does |
| Gameplay | always running in towns and caves (B walks), random battles (none, normal, many), a Quicksave that stays, the two hidden Bands, an Optimize that only takes off, new descriptions, no logos |
| Battle | auto battle with − (off once the battle ends), balanced turns, time that stops as you choose, full EXP for everyone, six commands that work on bosses or on all the enemies, and Cover that goes on after a Band |
| Party and places | party setup with −, on the Falcon and before the Challenge Dungeons; Ceodore's dungeon; a new dungeon in The Crystals; music in the silent places; back to the Blue Planet in part 2; a minimap with how many chests are open; map music that goes on after a battle |
| Extras | bestiary, list of Bands and a player with the 59 tracks |
| Language | English, French, Japanese, Spanish and Portuguese |

What changes battles, EXP or the maps starts off. Most of what is only for comfort starts on; skipping the logos and the new descriptions start off.

In the lists to save and to load, − erases a saved game, after asking.

## Known limits

- Only the American game. The European and the Japanese are refused, and it says so.
- In Portuguese and Spanish, the final credits and the names stay in English.
- The names of the music, what the Bands do and the messages of the port are only in English, but for two at the start, that the game's WAD is missing and that your copy is being checked, which are in the console's language (English, French, German, Italian, Spanish and Portuguese).
- The new dungeon was only checked up to its first guardian.

## Build

On Windows. You need devkitPro for the Wii U, Python 3, decomp-toolkit as `bin/dtk.exe`, the WAD in the folder and the common key in
`keys/common-key.bin`. The versions are in [docs/tools.md](docs/tools.md).

    python tools/extract.py *.wad    # once
    python tools/split.py            # and after each change in config/
    python tools/build.py            # build/ff4tay.wuhb
    python tools/package.py          # build/ff4tay.zip, only if nothing of the game is in it

## Credits

This port would not exist without the work of these people. `LICENSE.txt` and the folder `licenses` are in the download.

| Who | What comes from there | Licence |
|---|---|---|
| **ff4tay-pixel**, [ff4tay-recomp](https://github.com/ff4tay-pixel/ff4tay-recomp) | The map of the game's code, which made the port possible, and almost all that is new: the mods, the dungeons, the bestiary, the list of Bands, the player, the descriptions and the filters | GPL-3.0, `LICENSE.txt` |
| **ff4tay-pixel**, [ff4tay-translations](https://github.com/ff4tay-pixel/ff4tay-translations) | The Spanish and Portuguese translations; 83 texts of the Portuguese one were added by this port | not stated |
| **Zontex**, [wii-recomp](https://github.com/Zontex/wii-recomp) | The engine of the PC version, where the filters come from | GPL-3.0, `LICENSE.txt` |
| **aap** | The shaders of im3d, which draw everything | MIT, `licenses/im3d-shaders.txt` |
| **Google**, Droid Sans | The smooth letters, as made for [Dolphin](https://github.com/dolphin-emu/dolphin) and larger | Apache 2.0, `licenses/font.txt` |
| **Veylon**, [Final Fantasy 3/6 Font](https://fontstruct.com) | The pixel letters | CC BY 3.0, `licenses/pixel-font.txt` |
| **David Fens**, [Final Fantasy](https://fontstruct.com) | The classic letters | FontStruct Non-Commercial, `licenses/classic-font.txt` |
| **wiiu-env**, [libmocha](https://github.com/wiiu-env/libmocha) | Reading the key the console holds | LGPL-3.0, `licenses/libmocha.txt` |
| **The author of this port** | The icon, a piece of fan art: `assets/icon-original.jpg` | as the port |
| [curl](https://curl.se) | Looking for the key on the internet, when asked to | curl, `licenses/curl.txt` |
| [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) | The safe connection, and opening the WADs | Apache 2.0, `licenses/mbedtls.txt` |
| [Brotli](https://github.com/google/brotli) | Used by curl | MIT, `licenses/brotli.txt` |
| [zlib](https://zlib.net) | Used by curl | zlib, `licenses/zlib.txt` |

Tools, not in the package: **encounter**, [decomp-toolkit](https://github.com/encounter/decomp-toolkit); **Exzap**,
[CafeGLSL](https://github.com/Exzap/CafeGLSL); **devkitPro**, devkitPPC and [wut](https://github.com/devkitPro/wut); the kernel module of
[Aroma](https://github.com/wiiu-env/KernelModule), used on the console; **Cemu** and **Dolphin**, where it was all tried and compared with the original.

## Licence

GPL, version 3 or later: [LICENSE](LICENSE).
