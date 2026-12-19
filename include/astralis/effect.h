/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#define AST_CYCLE_MS 30000u
#define AST_DECAY_MS 700u
#define AST_MAX_PERCENT 45u
struct ast_rgb { uint8_t r, g, b; };
/* phase is elapsed milliseconds since local synchronization; age is since press. */
struct ast_rgb ast_render(bool right, bool thumb, bool animate, bool swap_hues,
                          uint32_t phase, uint32_t age, unsigned scale);
