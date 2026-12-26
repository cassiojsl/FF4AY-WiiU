// The vertices the game writes, which on the Wii went straight to the graphics chip.
#pragma once
#include <stdint.h>

typedef struct { float x, y, z; uint8_t color[4]; float s, t; } Vertex;  // s and t as the game gives them.

// As GXSetVtxDesc, GXClearVtxDesc, GXSetVtxAttrFmt and GXBegin.
void vertices_describe(uint32_t attribute, uint32_t type);
void vertices_clear_description(void);
void vertices_format(uint32_t format, uint32_t attribute, uint32_t count, uint32_t type, uint32_t shift);
void vertices_begin(uint32_t format, uint32_t count);

// What was written since vertices_begin, once. Good until the next one.
const Vertex *vertices_take(uint32_t *count);

// Notes in the log, once for each, something of GX that the game was not seen to use.
void vertices_report(const char *function, uint32_t value);

extern uint32_t *volatile fifo_cursor, *volatile fifo_end;  // Of build/fifo.S.
