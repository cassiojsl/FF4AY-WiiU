# Final Fantasy IV: The After Years for Wii U

An unofficial native port of *Final Fantasy IV: The After Years* (WiiWare) to the Wii U. The original code runs directly on the console's processor, while
graphics, sound, input and storage have been reimplemented for the Wii U.

**The game is not included.** The port reads the data from your own copy, supplied as a WAD file.

This is a fan project, not affiliated with or endorsed by Square Enix or Nintendo. Final Fantasy is a trademark of Square Enix.

## Screenshots

| | |
|---|---|
| ![A town with the minimap](docs/images/minimap.png) | ![A battle that goes on by itself](docs/images/auto-battle.png) |
| Minimap, and random encounters turned off with a stick press | Auto battle, with the windows extended to the edges |
| ![The world map with the CRT filter](docs/images/crt-filter.png) | ![The page of an enemy](docs/images/bestiary.png) |
| CRT filter | Bestiary |
| ![The list of tracks](docs/images/music-player.png) | ![A question on the Lunar Whale](docs/images/blue-planet.png) |
| Music player | Return to the Blue Planet |

## Highlights

### Improvements over the original

- **Resolution:** 720p at 60 frames per second, in widescreen or 4:3, shown on the TV and the GamePad at the same time.
- **Text:** high-resolution lettering.
- **Battle screen:** the lower windows extend to the edges of the screen in widescreen.
- **Controllers:** GamePad, Wii U Pro Controller, Classic Controller and Wii Remote, with configurable buttons.
- **Language selection:** the language can be changed at any time, without restarting the game.
- **Saved games:** stored on the SD card, with support for importing a save from the Wii.

### New features

- **Spanish and Brazilian Portuguese translations:** neither language was available in the original game, including its European version. English, French and
  Japanese are also supported.
- **Picture filters:** Sharp, Bilinear, Soft, Scanlines and CRT, with adjustable saturation.
- **Pixel fonts:** two optional fonts in the style of the classic games, Pixel and Classic.
- **Exploration:** faster walking, adjustable random encounters, and a minimap with a chest counter.
- **Battles:** auto battle with the − Button, full experience for every member still standing, balanced turns, and an option to pause time while choosing commands.
- **Quicksave:** a Quicksave that remains available after it is loaded.
- **Party management:** the party can be changed aboard the Falcon, before Challenge Dungeons, or at the press of a button.
- **Additional content:** Ceodore's Challenge Dungeon restored, a new Challenge Dungeon in The Crystals, two hidden Bands, and a way back to the Blue
  Planet.
- **Extras:** a bestiary, a list of learned Bands, and a music player with all 59 tracks.
- **Music:** map music can resume where it stopped after a battle, and silent areas can be given music.

Every new feature is optional and can be turned on or off under Options. The changes to battle rules and experience, the new Challenge Dungeon and the minimap are
disabled by default, to stay close to the original game.

## Requirements

- A Wii U running [Aroma](https://aroma.foryour.cafe), or [Cemu](https://cemu.info) on a PC.
- The WAD of the North American version of the game (WF4E). Other regions are not supported.
- Optionally, the WAD of the North American downloadable content.

## Installation

1. Extract `ff4tay.zip` to the root of the SD card. This creates the folder `wiiu/apps/ff4tay/`.
2. Copy the WAD of the game to that folder, along with the WAD of the downloadable content, if available. Any file name is accepted.
3. Launch the game from the Wii U Menu. If a required file is missing, a message indicates which one.

The Wii common key is required to decrypt the WAD. The port looks for it in the game's folder (`common-key.bin`) and then in the console itself. If it is not
found, the port offers to retrieve it from [Dolphin's source code](https://github.com/dolphin-emu/dolphin) on GitHub, and does so only with your confirmation.

To import a save from the Wii, copy it to the SD card using the Wii's data management screen. It is imported at startup if the port has no save of its own.

See [docs/install.md](docs/install.md) for detailed instructions, also included in the download as `INSTALL.txt`.

## Controls

| Action | GamePad, Pro Controller, Classic Controller | Wii Remote (sideways) |
|---|---|---|
| Move | D-pad or left stick | D-pad |
| Confirm | A | 2 |
| Cancel | B | 1 |
| Open the menu | X | A |
| Toggle random encounters | Press the right stick | – |
| Toggle faster walking | Press the left stick | – |

The stick shortcuts are available on the GamePad and the Pro Controller. The HOME Button opens the HOME Menu. Buttons can be reassigned under Options, Controls.

## Options

Options can be opened from the title screen or, during a story, from Settings in the game's menu. Most changes take effect immediately. The new Challenge Dungeon
and the return to the Blue Planet require the tale to be reopened; changes to map music and entrances apply when a new map is loaded.

| Page | Settings |
|---|---|
| Picture | Aspect ratio, filter, saturation, font, battle windows |
| Sound | Volume |
| Controls | Button assignment |
| Gameplay | Faster walking, random encounters, persistent Quicksave, hidden Bands, Optimize that only removes equipment, detailed descriptions, skipping the opening logos |
| Battle | Auto battle, balanced turns, time stop, full experience, Cover that persists after a Band, and changes to Piercing Sight, Analyze, Bluff, Payback Wave, Pressure and Illusions |
| Party and places | Party changes, Challenge Dungeons, return to the Blue Planet, minimap, map music |
| Extras | Bestiary, Bands, music player |
| Language | English, French, Japanese, Spanish, Portuguese |

In the save and load screens, press the − Button to delete a saved game. Confirmation is always requested.

## Building

Building requires Windows, devkitPro with Wii U support, Python 3, decomp-toolkit at `bin/dtk.exe`, the WAD files in the project folder, and the common key at
`keys/common-key.bin`. See [docs/tools.md](docs/tools.md) for the versions used.

    python tools/extract.py *.wad    # once
    python tools/split.py            # and after each change in config/
    python tools/build.py            # build/ff4tay.wuhb
    python tools/package.py          # build/ff4tay.zip

The package is created only if it contains none of the game's code or data.

## Credits

This port would not have been possible without the work of the following people and projects. License texts are included in the download, as `LICENSE.txt` and in
the `licenses` folder.

| Author | Contribution | License |
|---|---|---|
| **ff4tay-pixel**, [ff4tay-recomp](https://github.com/ff4tay-pixel/ff4tay-recomp) | The map of the game's code that made this port possible, and the basis of most new features: gameplay options, dungeons, bestiary, Band list, music player, descriptions and filters | GPL-3.0, `LICENSE.txt` |
| **ff4tay-pixel**, [ff4tay-translations](https://github.com/ff4tay-pixel/ff4tay-translations) | Spanish and Portuguese translations, with 83 Portuguese texts added by this port | Not stated |
| **Zontex**, [wii-recomp](https://github.com/Zontex/wii-recomp) | The engine of the PC version, from which the filters derive | GPL-3.0, `LICENSE.txt` |
| **aap** | The im3d shaders used for all rendering | MIT, `licenses/im3d-shaders.txt` |
| **Google**, Droid Sans | The smooth font, in the form made for [Dolphin](https://github.com/dolphin-emu/dolphin) and in high resolution | Apache 2.0, `licenses/font.txt` |
| **Veylon**, [Final Fantasy 3/6 Font](https://fontstruct.com) | The pixel font | CC BY 3.0, `licenses/pixel-font.txt` |
| **David Fens**, [Final Fantasy](https://fontstruct.com) | The classic font | FontStruct Non-Commercial, `licenses/classic-font.txt` |
| **wiiu-env**, [libmocha](https://github.com/wiiu-env/libmocha) | Access to the key stored in the console | LGPL-3.0, `licenses/libmocha.txt` |
| **The author of this port** | The icon, an original piece of fan art: `assets/icon-original.jpg` | Same as the port |
| [curl](https://curl.se) | Retrieval of the key, on request | curl, `licenses/curl.txt` |
| [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) | Secure connections and WAD decryption | Apache 2.0, `licenses/mbedtls.txt` |
| [Brotli](https://github.com/google/brotli) | Used by curl | MIT, `licenses/brotli.txt` |
| [zlib](https://zlib.net) | Used by curl | zlib, `licenses/zlib.txt` |

Development tools, not included in the download: [decomp-toolkit](https://github.com/encounter/decomp-toolkit) by **encounter**,
[CafeGLSL](https://github.com/Exzap/CafeGLSL) by **Exzap**, devkitPPC and [wut](https://github.com/devkitPro/wut) by **devkitPro**, and the
[Aroma kernel module](https://github.com/wiiu-env/KernelModule), used on the console. **Cemu** and **Dolphin** were used for testing and for comparison with the
original.

## License

This project is licensed under the GNU General Public License, version 3 or later. See [LICENSE](LICENSE).
