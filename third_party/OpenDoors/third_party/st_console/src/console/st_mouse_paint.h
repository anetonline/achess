/* Copyright (c) 2026 Stephen Hurd; SPDX-License-Identifier: BSD-2-Clause */
#ifndef ST_MOUSE_PAINT_H
#define ST_MOUSE_PAINT_H

#include <stdbool.h>
#include <stdint.h>

/* Compare in the units the consumer paints (cells or logical pixels).
 * Its event loop can wake at the monotonic deadline for a trailing move. */
struct st_mouse_paint {
	int32_t  x, y;
	uint64_t next_ms;
	bool     valid;
};

static inline uint64_t
st_mouse_paint_deadline(const struct st_mouse_paint *paint, int32_t x, int32_t y)
{
	return paint->valid && paint->x == x && paint->y == y ? UINT64_MAX : paint->next_ms;
}

static inline void
st_mouse_paint_record(struct st_mouse_paint *paint, int32_t x, int32_t y, uint64_t now)
{
	*paint = (struct st_mouse_paint){.x = x, .y = y, .next_ms = now + 10, .valid = true};
}

#endif
