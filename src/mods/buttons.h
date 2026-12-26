// Which button of a GamePad, Pro or Classic Controller does what. The D-pad, the sticks and HOME are not changed, nor a Wii Remote by itself.
#pragma once
#include <stdint.h>

#include "choices.h"
#include "os/controllers.h"

enum { BUTTONS = LAST_BUTTON - FIRST_BUTTON + 1 };

void buttons_apply(WiiPad *pads, int count);  // As the game should see them.
void buttons_set(int command, int button);    // The one that had that button gets the one this had, so each has its own.
void buttons_reset(void);
void buttons_as_they_are(int on);  // For the page where they are chosen, which nobody can then be locked out of.
int buttons_pressed(void);         // Which went down since the last time this was asked, whatever it does, or -1.
