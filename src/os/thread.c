// Threads, mutexes, queues, messages and alarms. All the game's threads run on core 1, one at a time, as on the Wii.
#include <coreinit/alarm.h>
#include <coreinit/interrupts.h>
#include <coreinit/messagequeue.h>
#include <coreinit/mutex.h>
#include <coreinit/thread.h>

#include "game.h"
#include "log.h"
#include "shadow.h"
#include "ticks.h"

// The game's stacks are too small for the Wii U's system functions, so threads get one of ours.
enum { STACK_SIZE = 0x20000, MOST_MESSAGES = 256 };
typedef struct { OSThread thread; uint8_t stack[STACK_SIZE] __attribute__((aligned(32))); } Thread;
typedef struct { OSMessageQueue queue; OSMessage messages[MOST_MESSAGES]; } Messages;
typedef struct { OSAlarm alarm; void *game_alarm, *handler; } Alarm;

int g_OSDisableInterrupts(void) { return OSDisableInterrupts(); }
int g_OSEnableInterrupts(void) { return OSEnableInterrupts(); }
int g_OSRestoreInterrupts(int enabled) { return OSRestoreInterrupts(enabled); }

static void set_up_mutex(void *mutex) { OSInitMutex(mutex); }
static void set_up_queue(void *queue) { OSInitThreadQueue(queue); }
static void set_up_alarm(void *alarm) { OSCreateAlarm(alarm); }

static OSMutex *mutex_of(void *mutex, int again) {
  OSMutex *ours = shadow(mutex, SHADOW_MUTEX, sizeof *ours, set_up_mutex);
  if (again) OSInitMutex(ours);
  return ours;
}

void g_fn_800BA06C(void *mutex) { mutex_of(mutex, 1); }              // OSInitMutex
void g_fn_800BA0A4(void *mutex) { OSLockMutex(mutex_of(mutex, 0)); }    // OSLockMutex
void g_fn_800BA180(void *mutex) { OSUnlockMutex(mutex_of(mutex, 0)); }  // OSUnlockMutex

static OSThreadQueue *queue_of(void *queue, int again) {
  OSThreadQueue *ours = shadow(queue, SHADOW_QUEUE, sizeof *ours, set_up_queue);
  if (again) OSInitThreadQueue(ours);
  return ours;
}

void g_OSInitThreadQueue(void *queue) { queue_of(queue, 1); }
void g_OSSleepThread(void *queue) { OSSleepThread(queue_of(queue, 0)); }
void g_fn_800BCD0C(void *queue) { OSWakeupThread(queue_of(queue, 0)); }  // OSWakeupThread

static Thread *thread_of(void *thread) {
  return shadow(thread, SHADOW_THREAD, sizeof(Thread), 0);
}

static int enter(int function, void *argument) { return (int)game_enter((void *)function, (uint32_t)argument, 0); }

int g_OSCreateThread(void *thread, void *function, void *argument, void *stack, uint32_t stack_size, int priority, uint16_t detached) {
  (void)stack, (void)stack_size;
  Thread *ours = thread_of(thread);
  log_line("thread %p at %p, priority %d", thread, function, priority);
  if (!ours || !OSCreateThread(&ours->thread, enter, (int)function, argument, ours->stack + STACK_SIZE, STACK_SIZE, priority,
                               OS_THREAD_ATTRIB_AFFINITY_CPU1 | (detached & 1 ? OS_THREAD_ATTRIB_DETACHED : 0))) return 0;
  OSSetThreadName(&ours->thread, "game thread");
  return 1;
}

int g_OSResumeThread(void *thread) { return OSResumeThread(&thread_of(thread)->thread); }
int g_OSIsThreadTerminated(void *thread) { return OSIsThreadTerminated(&thread_of(thread)->thread); }
int g_fn_800BC6B4(void *thread, int *result) { return OSJoinThread(&thread_of(thread)->thread, result); }  // OSJoinThread
int g_OSDisableScheduler(void) { return 0; }

static Messages *messages_of(void *queue) {
  return shadow(queue, SHADOW_MESSAGES, sizeof(Messages), 0);
}

void g_OSInitMessageQueue(void *queue, void *messages, int count) {
  (void)messages;
  if (count > MOST_MESSAGES) log_line("panic: a queue of %d messages", count);
  OSInitMessageQueue(&messages_of(queue)->queue, messages_of(queue)->messages, count);
}

static int send(void *queue, void *message, OSMessageFlags flags) {
  OSMessage ours = {message, {0, 0, 0}};
  return OSSendMessage(&messages_of(queue)->queue, &ours, flags);
}

// Flags: 1 waits for room, or for a message. The same on both.
int g_OSSendMessage(void *queue, void *message, int flags) { return send(queue, message, flags & 1); }
int g_OSJamMessage(void *queue, void *message, int flags) { return send(queue, message, (flags & 1) | OS_MESSAGE_FLAGS_HIGH_PRIORITY); }

int g_OSReceiveMessage(void *queue, void **message, int flags) {
  OSMessage ours;
  if (!OSReceiveMessage(&messages_of(queue)->queue, &ours, flags & 1)) return 0;
  if (message) *message = ours.message;
  return 1;
}

static void ring(OSAlarm *alarm, OSContext *context) {
  (void)context;
  Alarm *ours = (Alarm *)alarm;
  game_enter(ours->handler, (uint32_t)ours->game_alarm, 0);
}

static Alarm *alarm_of(void *alarm, int again) {
  Alarm *ours = shadow(alarm, SHADOW_ALARM, sizeof *ours, set_up_alarm);
  if (again) OSCreateAlarm(&ours->alarm);
  ours->game_alarm = alarm;
  return ours;
}

void g_OSCreateAlarm(void *alarm) { alarm_of(alarm, 1); }
void g_OSCancelAlarm(void *alarm) { OSCancelAlarm(&alarm_of(alarm, 0)->alarm); }

void g_OSSetAlarm(void *alarm, uint64_t after, void *handler) {
  Alarm *ours = alarm_of(alarm, 0);
  ours->handler = handler;
  OSSetAlarm(&ours->alarm, ticks_from_wii(after), ring);
}

void g_OSSetPeriodicAlarm(void *alarm, uint64_t start, uint64_t period, void *handler) {
  Alarm *ours = alarm_of(alarm, 0);
  ours->handler = handler;
  OSSetPeriodicAlarm(&ours->alarm, ticks_from_wii(start), ticks_from_wii(period), ring);
}
