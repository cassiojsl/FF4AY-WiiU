#include "mods/note.h"

#include <string.h>

#include "log.h"

Note note;

void note_write(void) {
  log_line("note: steps %u battles %u waiting %u gauges %u exp %u shares %u attacks %u", (unsigned)note.steps, (unsigned)note.battles, (unsigned)note.waiting,
           (unsigned)note.gauges, (unsigned)note.exp, (unsigned)note.shares, (unsigned)note.attacks);
  memset(&note, 0, sizeof note);
}
