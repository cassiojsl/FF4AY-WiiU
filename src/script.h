// For the tests: a list on the SD card of what to do at which frame. Without ff4tay-test.txt nothing happens.
//   <frame> shot <name>                      writes ff4tay-<name>.bmp
//   <frame> press <buttons in hex> <frames>  as a Wii Remote reports them
//   <frame> pad <buttons in hex> <frames>    the same as the GamePad reports them (VPAD)
//   <frame> gone                             the Wii Remote is off from there on
//   <frame> home <milliseconds> [close]      the system takes the screens for so long, and gives them back or closes the game
//   0 saves <folder>                         where on the card the saves are
//   0 folder <folder>                        and the WADs and the key
//   0 console <number>                     the language the console is set to
//   0 page <address>                         where to fetch a key from
//   0 answer <letters>                       to the port's own questions, in turn: a, b, or x to close the program
//   <frame> full                             from there on the card is as if full
//   <frame> record <seconds>                 keeps the sound from there on, and writes ff4tay-sound.wav
//   0 loud                                   without it a script plays in silence
//   <frame> fast                             from there on, as many frames as there is time for
//   <frame> slow                             from there on the picture is in the slow memory; quick goes back
//   <frame> note                             writes what the mods have counted since the last one
//   <frame> join <characters in hex>          a bit for each of the first 32, who can join the party from there on
//   <frame> part2                            The Crystals begin aboard the Lunar Whale of Part 2 from there on
//   <frame> quit
#pragma once
#include <stdint.h>

void script_open(void);
void script_frame(uint32_t frame);
int script_silent(void);         // Whether nothing should be heard.
int script_active(void);         // Whether there is a script. The real controllers are left alone then.
uint32_t script_remote(void);    // The buttons held now, as a Wii Remote's
uint32_t script_gamepad(void);   // and as the GamePad's.
int script_has_remote(void);     // Each is there from its first press on.
int script_has_gamepad(void);
const char *script_folder(void);  // For the WADs, or 0 for where the player puts them.
const char *script_page(void);
int script_console(void);  // Or -1.
int script_answer(void);  // The next one: 1 for A, 2 for B, 0 to close, or -1.
const char *script_saves(void);  // The folder on the card for them, or 0 for the player's own.
int script_home(int *close);     // The milliseconds, once, when it is time.
