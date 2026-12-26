#include <coreinit/thread.h>
#include <whb/proc.h>

#include "game.h"
#include "load/start.h"
#include "log.h"
#include "os/home.h"
#include "mods/bestiary.h"
#include "mods/choices.h"
#include "mods/language.h"
#include "os/stop.h"
#include "script.h"
#include "sound/output.h"
#include "sound/record.h"

enum { STACK_SIZE = 0x100000 };
static uint8_t stack[STACK_SIZE] __attribute__((aligned(32)));
static OSThread thread;

extern void *const game_constructors[], *const game_constructors_end[];
extern char g__f_text[], g__e_text[];
extern uint32_t game_exceptions[], game_exceptions_end[];
int g_main(int, char **);
int memory_open(void);
void video_close(void);

uint32_t g_low_memory[0x100 / 4] = {[0xF8 / 4] = 243000000, [0xFC / 4] = 729000000};  // The Wii's bus and processor clocks.

// For the game's C++ runtime: its exception tables and the code they cover, up to an empty entry.
uint32_t g__eti_init_info[8] = {(uint32_t)game_exceptions, (uint32_t)game_exceptions_end, (uint32_t)g__f_text};

static int game_thread(int argc, void *argv) {
  (void)argc, (void)argv;
  g__eti_init_info[3] = (uint32_t)(g__e_text - g__f_text);
  for (void *const *constructor = game_constructors; constructor < game_constructors_end; constructor++) {
    if (*constructor) game_enter(*constructor, 0, 0);
  }
  log_line("enter g_main");
  game_enter(g_main, 0, 0);
  log_line("g_main returned");
  return 0;
}

static void play(void) {
  home_open();
  int ready = memory_open();
  if (ready) OSCreateThread(&thread, game_thread, 0, 0, stack + STACK_SIZE, STACK_SIZE, 16, OS_THREAD_ATTRIB_AFFINITY_CPU1 | OS_THREAD_ATTRIB_DETACHED);
  if (ready) OSSetThreadName(&thread, "game"), OSResumeThread(&thread);
  while (WHBProcIsRunning()) home_tick(), record_tick(), OSSleepTicks(OSMillisecondsToTicks(16));
  log_line("closing: the sound");
  output_close();
  log_line("closing: the game");
  if (!ready || stop_wait(3000)) {
    choices_save(), bestiary_save();  // Both wait a little before they write, and there is no more time for that.
    log_line("closing: the picture");
    video_close();
  } else {  // Busy with something long, such as reading a file: stopped where it is.
    log_line("the game thread did not stop in time");
    OSSuspendThread(&thread);
  }
}

int main(void) {
  WHBProcInit();
  log_open();
  log_line("ff4tay for Wii U");
  choices_open();
  script_open();
  if (start()) play();
  log_close();
  WHBProcShutdown();
  return 0;
}
