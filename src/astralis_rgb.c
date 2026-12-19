/* SPDX-License-Identifier: MIT
 *
 * Astralis per-key RGB renderer for ZMK v0.3.
 * Based on Astra's "reciprocal phosphor" prototype 0.1 (MIT). Changes from it:
 * - idle/active follow ZMK's own activity state (CONFIG_ZMK_IDLE_TIMEOUT)
 *   instead of a separate 5-minute timer, so LEDs and OLED blank together;
 * - static mode and finished flares stop the frame loop (no 25 fps redraw
 *   of an unchanging frame);
 * - lower brightness scale while not on USB power;
 * - AST_RGB_TOG, converted on the left half so both halves stay in step;
 * - Studio parameter metadata;
 * - diagnostic mode shows colour-coded frames that can be read from photos,
 *   instead of needing USB logs.
 */
#define DT_DRV_COMPAT astralis_behavior_rgb
#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/activity.h>
#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/events/activity_state_changed.h>
#include <zmk/workqueue.h>
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
#include <zmk/usb.h>
#include <zmk/events/usb_conn_state_changed.h>
#endif
#include <dt-bindings/astralis/rgb.h>
#include <astralis/effect.h>

LOG_MODULE_REGISTER(astralis_rgb, LOG_LEVEL_INF);

#if !DT_HAS_CHOSEN(zmk_underglow)
#error "Astralis requires the existing zmk,underglow chosen LED strip"
#endif
#define STRIP DT_CHOSEN(zmk_underglow)
#define COUNT DT_PROP(STRIP, chain_length)
#define TOPO DT_PATH(astralis_lighting)
#if !DT_NODE_HAS_STATUS(TOPO, okay)
#error "Add the astralis_lighting node to each half's overlay"
#endif
#define RIGHT DT_PROP(TOPO, right_half)
#define NO_KEY UINT32_MAX
#define FRAME_MS 40

BUILD_ASSERT(COUNT > 0 && COUNT <= 256, "Invalid LED chain length");
static const struct device *const strip = DEVICE_DT_GET(STRIP);
static const uint32_t topology[] = DT_PROP(TOPO, led_map);
BUILD_ASSERT(ARRAY_SIZE(topology) % 3 == 0, "led-map must contain triples");

static struct led_rgb pixels[COUNT];
static struct {
    uint32_t pos;
    int64_t last_press;
    bool thumb, assigned;
} leds[COUNT];
static bool enabled = true, animate = IS_ENABLED(CONFIG_ASTRALIS_RGB_ANIMATE_DEFAULT);
static bool idle, sleeping;
static unsigned scale = 100;
static unsigned diagnostic_frame;
static int64_t epoch;
static atomic_t ready;
K_MUTEX_DEFINE(lock);

static void tick(struct k_work *work);
K_WORK_DELAYABLE_DEFINE(frame, tick);

static void schedule(k_timeout_t delay) {
    k_work_reschedule_for_queue(zmk_workqueue_lowprio_work_q(), &frame, delay);
}

static bool on_usb_power(void) {
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
    return zmk_usb_is_powered();
#else
    return false; /* the right half has no USB stack; treat it as battery */
#endif
}

static int write_pixels(void) {
    int err = led_strip_update_rgb(strip, pixels, COUNT);
    if (err < 0) {
        LOG_ERR("LED strip update failed: %d", err);
    }
    return err;
}

static void blank(void) {
    for (unsigned i = 0; i < COUNT; i++) {
        pixels[i] = (struct led_rgb){0};
    }
    write_pixels();
}

/* Diagnostic: frame 0 colours LED i by (i % 6), frame 1 by (i / 6).
 * Two photos give each LED's index without logs. A local key press switches frames. */
static const struct led_rgb diag_palette[6] = {
    {.r = 40}, {.g = 40}, {.b = 40}, {.r = 40, .g = 40}, {.r = 40, .b = 40}, {.r = 40, .g = 40, .b = 40},
};

static void render_diagnostic(void) {
    for (unsigned i = 0; i < COUNT; i++) {
        unsigned code = diagnostic_frame ? (i / 6) : (i % 6);
        pixels[i] = code < 6 ? diag_palette[code] : (struct led_rgb){0};
    }
}

static void tick(struct k_work *work) {
    ARG_UNUSED(work);
    k_mutex_lock(&lock, K_FOREVER);
    /* Diagnostic frames ignore idle so a wake-up press cannot flip the frame. */
    if (!enabled || sleeping || (idle && !IS_ENABLED(CONFIG_ASTRALIS_RGB_DIAGNOSTIC))) {
        blank();
        k_mutex_unlock(&lock);
        return;
    }
    if (IS_ENABLED(CONFIG_ASTRALIS_RGB_DIAGNOSTIC)) {
        render_diagnostic();
        write_pixels();
        k_mutex_unlock(&lock);
        return; /* redrawn on the next key press */
    }
    int64_t now = k_uptime_get();
    unsigned s = scale;
    if (!on_usb_power()) {
        s = s * CONFIG_ASTRALIS_RGB_BATTERY_SCALE / 100;
    }
    bool decaying = false;
    for (unsigned i = 0; i < COUNT; i++) {
        int64_t elapsed = now - leds[i].last_press;
        uint32_t age = AST_DECAY_MS;
        if (leds[i].last_press >= 0 && elapsed < AST_DECAY_MS) {
            age = (uint32_t)elapsed;
            decaying = true;
        }
        struct ast_rgb c = ast_render(RIGHT, leds[i].thumb, animate,
                                      IS_ENABLED(CONFIG_ASTRALIS_RGB_COLOR_EXCHANGE),
                                      (uint32_t)((now - epoch) % AST_CYCLE_MS), age, s);
        pixels[i] = (struct led_rgb){.r = c.r, .g = c.g, .b = c.b};
    }
    if (write_pixels() == 0 && (animate || decaying)) {
        schedule(K_MSEC(FRAME_MS));
    }
    k_mutex_unlock(&lock);
}

static int init(void) {
    if (!device_is_ready(strip)) {
        return -ENODEV;
    }
    unsigned thumbs = 0, mains = 0;
    for (unsigned i = 0; i < COUNT; i++) {
        leds[i].pos = NO_KEY;
        leds[i].last_press = -1;
    }
    if (!IS_ENABLED(CONFIG_ASTRALIS_RGB_DIAGNOSTIC)) {
        for (unsigned j = 0; j < ARRAY_SIZE(topology); j += 3) {
            uint32_t i = topology[j], pos = topology[j + 1], thumb = topology[j + 2];
            if (i >= COUNT || thumb > 1 || leds[i].assigned) {
                LOG_ERR("Invalid or duplicate LED mapping at triple %u", j / 3);
                blank();
                return -EINVAL;
            }
            leds[i].assigned = true;
            leds[i].pos = pos;
            leds[i].thumb = thumb;
            if (thumb) {
                thumbs++;
            } else if (pos != NO_KEY) {
                mains++;
            }
        }
        if (!thumbs || !mains) {
            LOG_ERR("Missing real main/thumb mapping; build with diagnostic mode first");
            blank();
            return -EINVAL;
        }
    }
    epoch = k_uptime_get();
    atomic_set(&ready, 1);
    schedule(K_MSEC(100));
    return 0;
}
SYS_INIT(init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

static int listener(const zmk_event_t *eh) {
    if (!atomic_get(&ready)) {
        return ZMK_EV_EVENT_BUBBLE;
    }
    const struct zmk_position_state_changed *p = as_zmk_position_state_changed(eh);
    const struct zmk_activity_state_changed *a = as_zmk_activity_state_changed(eh);
    k_mutex_lock(&lock, K_FOREVER);
    if (a) {
        switch (a->state) {
        case ZMK_ACTIVITY_SLEEP:
            sleeping = true;
            blank(); /* synchronous, before ZMK powers off */
            break;
        case ZMK_ACTIVITY_IDLE:
            idle = true;
            schedule(K_NO_WAIT); /* tick blanks and stops */
            break;
        case ZMK_ACTIVITY_ACTIVE:
            idle = false;
            sleeping = false;
            schedule(K_NO_WAIT);
            break;
        }
    } else if (p && p->state) {
        if (p->source == ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL) {
            if (IS_ENABLED(CONFIG_ASTRALIS_RGB_DIAGNOSTIC)) {
                diagnostic_frame ^= 1;
            }
            int64_t now = k_uptime_get();
            for (unsigned i = 0; i < COUNT; i++) {
                if (leds[i].pos == p->position) {
                    leds[i].last_press = now;
                }
            }
        }
        if (enabled) {
            schedule(K_NO_WAIT);
        }
    }
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
    else if (as_zmk_usb_conn_state_changed(eh)) {
        schedule(K_NO_WAIT); /* battery scale may have changed */
    }
#endif
    k_mutex_unlock(&lock);
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(astralis_rgb, listener);
ZMK_SUBSCRIPTION(astralis_rgb, zmk_position_state_changed);
ZMK_SUBSCRIPTION(astralis_rgb, zmk_activity_state_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(astralis_rgb, zmk_usb_conn_state_changed);
#endif

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
static const struct behavior_parameter_value_metadata param_values[] = {
    {.display_name = "Toggle", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = AST_RGB_TOG},
    {.display_name = "On", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = AST_RGB_ON},
    {.display_name = "Off", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = AST_RGB_OFF},
    {.display_name = "Sync phase", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = AST_RGB_SYNC},
    {.display_name = "Static", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = AST_RGB_STATIC},
    {.display_name = "Animate", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = AST_RGB_ANIMATE},
    {.display_name = "Normal", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = AST_RGB_NORMAL},
    {.display_name = "Dim", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = AST_RGB_DIM},
    {.display_name = "Low", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = AST_RGB_LOW},
};
static const struct behavior_parameter_metadata_set param_set = {
    .param1_values = param_values,
    .param1_values_len = ARRAY_SIZE(param_values),
};
static const struct behavior_parameter_metadata metadata = {
    .sets_len = 1,
    .sets = &param_set,
};
#endif

/* Runs on the left half before the command is sent to both halves. */
static int convert(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    ARG_UNUSED(event);
    if (binding->param1 == AST_RGB_TOG) {
        binding->param1 = enabled ? AST_RGB_OFF : AST_RGB_ON;
    }
    return 0;
}

static int pressed(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    ARG_UNUSED(event);
    if (!atomic_get(&ready)) {
        return -ENODEV;
    }
    k_mutex_lock(&lock, K_FOREVER);
    int ret = ZMK_BEHAVIOR_OPAQUE;
    switch (binding->param1) {
    case AST_RGB_OFF: enabled = false; break;
    case AST_RGB_ON: enabled = true; break;
    case AST_RGB_TOG: enabled = !enabled; break; /* only if not converted */
    case AST_RGB_SYNC: epoch = k_uptime_get(); break;
    case AST_RGB_STATIC: animate = false; break;
    case AST_RGB_ANIMATE: animate = true; epoch = k_uptime_get(); break;
    case AST_RGB_DIM: scale = 50; break;
    case AST_RGB_NORMAL: scale = 100; break;
    case AST_RGB_LOW: scale = 25; break;
    default: ret = -ENOTSUP; break;
    }
    schedule(K_NO_WAIT); /* tick blanks when disabled */
    k_mutex_unlock(&lock);
    return ret;
}

static int released(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    ARG_UNUSED(binding);
    ARG_UNUSED(event);
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api api = {
    .binding_convert_central_state_dependent_params = convert,
    .binding_pressed = pressed,
    .binding_released = released,
    .locality = BEHAVIOR_LOCALITY_GLOBAL,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .parameter_metadata = &metadata,
#endif
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,
                        &api);
#endif
