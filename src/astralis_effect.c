/* SPDX-License-Identifier: MIT */
#include <astralis/effect.h>
static const struct ast_rgb amber = {255, 176, 0};
static const struct ast_rgb green = {145, 234, 165};
/* Smoothstep in thousandths, with zero slope at endpoints; no floating point. */
static unsigned ease(unsigned x) {
    return (uint32_t)x * x * (3000u - 2u*x) / 1000000u;
}
static uint8_t lerp(uint8_t a, uint8_t b, unsigned t) {
    return ((unsigned)a * (1000u-t) + (unsigned)b*t + 500u)/1000u;
}
static uint8_t scaled(uint8_t c, unsigned p) {
    return ((unsigned)c*p + 500u)/1000u;
}
struct ast_rgb ast_render(bool right, bool thumb, bool animate, bool swap_hues,
                          uint32_t phase, uint32_t age, unsigned scale) {
    const struct ast_rgb a = (right != thumb) ? green : amber;
    const struct ast_rgb b = (right != thumb) ? amber : green;
    struct ast_rgb color = a;
    unsigned brightness = thumb ? 220u : 200u; /* tenths of a percent */
    if (animate && !thumb) {
        unsigned t = phase % AST_CYCLE_MS;
        if (t > AST_CYCLE_MS/2u) t = AST_CYCLE_MS-t;
        unsigned mix = ease(t*1000u/(AST_CYCLE_MS/2u));
        if (swap_hues) {
            color = (struct ast_rgb){lerp(a.r,b.r,mix),lerp(a.g,b.g,mix),lerp(a.b,b.b,mix)};
        } else {
            if (right) mix = 1000u-mix;
            brightness = 280u - 160u*mix/1000u;
        }
    }
    if (age < AST_DECAY_MS) {
        unsigned rem = (AST_DECAY_MS-age)*1000u/AST_DECAY_MS;
        /* Quadratic decay, immediate attack. */
        brightness += (thumb ? 180u : 200u)*rem*rem/1000000u;
    }
    if (brightness > AST_MAX_PERCENT*10u) brightness = AST_MAX_PERCENT*10u;
    if (scale > 100u) scale = 100u;
    brightness = brightness*scale/100u;
    return (struct ast_rgb){scaled(color.r,brightness),scaled(color.g,brightness),scaled(color.b,brightness)};
}
