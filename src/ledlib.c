#include "ledlib.h"
#include <string.h>

#define MS_TO_US(x) ((uint64_t)(x) * 1000ULL)

static int find_led(led_context_t *ctx, uint8_t id) {
    for (size_t i = 0; i < ctx->count; i++) {
        if (ctx->leds[i].config && ctx->leds[i].config->id == id) return (int)i;
    }
    return -1;
}

bool led_init(led_context_t *ctx, led_instance_t *leds, size_t count) {
    if (!ctx || !leds) return false;
    ctx->leds = leds;
    ctx->count = count;
    return true;
}

void led_setup(led_context_t *ctx, uint8_t index, const led_config_t *cfg, led_state_t *st) {
    if (index >= ctx->count) return;
    memset(st, 0, sizeof(led_state_t));
    st->mode = LED_MODE_STATIC;
    st->force_update = true; // Гарантируем первое обновление
    ctx->leds[index].config = cfg;
    ctx->leds[index].state = st;
}

// --- Logic ---

void led_set_static(led_context_t *ctx, uint8_t led_id, bool on) {
    int i = find_led(ctx, led_id);
    if (i < 0) return;
    led_state_t *st = ctx->leds[i].state;
    
    st->mode = LED_MODE_STATIC;
    st->target_state = on;
}

void led_set_blink(led_context_t *ctx, uint8_t led_id, uint16_t period_ms, uint8_t duty) {
    int i = find_led(ctx, led_id);
    if (i < 0) return;
    led_state_t *st = ctx->leds[i].state;

    if (period_ms == 0) period_ms = 1000;
    if (duty > 100) duty = 100;

    st->mode = LED_MODE_BLINK;
    st->blink_period_us = MS_TO_US(period_ms);
    st->blink_on_us = (st->blink_period_us * duty) / 100;
    st->state_start_time = 0; // Сброс фазы при смене режима
    st->force_update = true;  // Режим сменился -> обновить пин
}

void led_set_pattern(led_context_t *ctx, uint8_t led_id, const uint32_t *pattern, size_t len, bool repeat) {
    int i = find_led(ctx, led_id);
    if (i < 0) return;
    led_state_t *st = ctx->leds[i].state;

    if (!pattern || len == 0) return;

    st->mode = LED_MODE_PATTERN;
    st->pattern_arr = pattern;
    st->pattern_len = len;
    st->pattern_repeat = repeat;
    st->pattern_idx = 0;
    st->state_start_time = 0;
    st->force_update = true;
}

void led_trigger(led_context_t *ctx, uint8_t led_id, uint16_t duration_ms, uint64_t now_us) {
    int i = find_led(ctx, led_id);
    if (i < 0) return;
    // Атомарное обновление дедлайна
    ctx->leds[i].state->activity_end_time = now_us + MS_TO_US(duration_ms);
}

// --- Hot Path (No Division, Phase Correct) ---

void led_update(led_context_t *ctx, uint64_t now_us) {
    for (size_t i = 0; i < ctx->count; i++) {
        led_instance_t *led = &ctx->leds[i];
        
        if (!led->config || !led->state) continue;
        
        const led_config_t *cfg = led->config;
        led_state_t *st = led->state;

        bool logical = false;

        switch (st->mode) {
            case LED_MODE_STATIC:
                logical = st->target_state;
                break;

            case LED_MODE_BLINK: {
                if (st->state_start_time == 0) st->state_start_time = now_us;
                
                uint64_t elapsed = now_us - st->state_start_time;
                
                // Phase Correction
                if (elapsed >= st->blink_period_us) {
                    st->state_start_time += st->blink_period_us;
                    elapsed -= st->blink_period_us;
                    
                    if (elapsed >= st->blink_period_us) {
                        st->state_start_time = now_us;
                        elapsed = 0;
                    }
                }
                logical = (elapsed < st->blink_on_us);
                break;
            }

            case LED_MODE_PATTERN: {
                if (st->state_start_time == 0) st->state_start_time = now_us;
                
                uint64_t delta = now_us - st->state_start_time;
                uint64_t step_us = MS_TO_US(st->pattern_arr[st->pattern_idx]);

                while (delta >= step_us) {
                    st->state_start_time += step_us;
                    delta -= step_us;

                    st->pattern_idx++;
                    if (st->pattern_idx >= st->pattern_len) {
                        if (st->pattern_repeat) {
                            st->pattern_idx = 0;
                        } else {
                            st->mode = LED_MODE_STATIC;
                            st->target_state = false;
                            st->pattern_idx = 0;
                            logical = false;
                            goto apply_output; 
                        }
                    }
                    step_us = MS_TO_US(st->pattern_arr[st->pattern_idx]);
                }
                
                logical = (st->pattern_idx & 1) == 0;
                break;
            }
        }
        
        apply_output:;

        if (now_us < st->activity_end_time) {
            logical = !logical;
        }

        bool hw_val = cfg->active_low ? !logical : logical;

        if (st->force_update || hw_val != st->last_written_state) {
            cfg->write_fn(cfg->hw_arg, hw_val);
            st->last_written_state = hw_val;
            st->force_update = false;
        }
    }
}