# Final Fantasy IV: The After Years for the Wii U

The game itself is not included. The port runs your own copy, the American WiiWare one (WF4E), read from your WAD.

## What you need

- A Wii U with Aroma, or Cemu on a PC.
- The WAD of the game. The WAD of the DLC is optional: without it, only its tales are missing from Select Story.
- The Wii's common key. See below.

## Install

1. Unpack the download at the root of the SD card. This makes the folder `wiiu/apps/ff4tay/`.
2. Put the WAD of the game in that folder and, if you have it, the WAD of the DLC. The names of the files don't matter.
3. Open the game from the Wii U Menu.

The first time, it checks the WADs, which takes a few seconds. If something is missing, a message says what.

    sd:/wiiu/apps/ff4tay/
        ff4tay.wuhb
        (the WAD of the game)
        (the WAD of the DLC, if you have it)
        common-key.bin    only if the console does not provide it
        save/             made by the game

On Cemu, the SD card is the folder `sdcard`, inside Cemu's data folder.

## The common key

The Wii uses it to open a WAD. The port looks for it in this order:

1. A file in the game's folder: `common-key.bin` (16 bytes), or BootMii's `keys.bin`.
2. The Wii U itself, which holds this key.
3. The internet: the game asks first and, if you press A, gets the key from the Dolphin project's page and keeps it in the folder.

## Bring your save from the Wii

1. On the Wii (or in the Wii U's Wii mode), go to Wii Options, Data Management, Save Data, and copy the game's save to the SD card.
   This makes `private/wii/title/WF4E/data.bin`.
2. Open the port with that card in the console. If it has no save of yours, it copies the one from the Wii.

Another key of the Wii, the one for the SD card, is needed to open that file. The port looks for it in `sd-key.bin`, in the game's folder. If it is not
there, it asks before getting it from the internet. The Wii's file is never changed.

If the port already has a save, nothing is copied. To use the one from the Wii instead, move the folder `save` somewhere else and open the game again.

## Options

At the title, choose Options. During a story, open the game's menu, then Settings and Options. There you find the picture, the sound, the buttons, the
changes to the game, the bestiary, the music and the language: English, French, Japanese, Spanish or Portuguese. The language changes at once.

The options are kept in `ff4tay.ini`, at the root of the SD card. Delete that file to go back to the original choices.

## Saves

They are in `wiiu/apps/ff4tay/save/`. To make a backup, copy that folder.

## License

The port is free software, under the GPL, version 3 or later (`LICENSE.txt`). The licenses of what it uses are in `licenses/`. Final Fantasy is a trademark
of Square Enix, which has no relation to this project.
