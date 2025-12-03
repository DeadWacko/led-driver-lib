/**
 * @file ledlib.h
 * @brief High-Performance LED Animation Library (Phase-Correct & Drift-Free)
 * @version 2.1.0 Gold Master
 */

#ifndef LEDLIB_H
#define LEDLIB_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// --- Режимы ---
typedef enum {
    LED_MODE_STATIC = 0,
    LED_MODE_BLINK,
    LED_MODE_PATTERN
} led_mode_t;

// --- Функциональные типы ---
typedef void (*led_write_fn_t)(void *arg, bool state);

// --- Конфигурация (ROM) ---
typedef struct {
    uint8_t id;             ///< ID для поиска
    bool active_low;        ///< true: 0 = ON
    led_write_fn_t write_fn;///< Драйвер
    void *hw_arg;           ///< Аргумент (PIN)
} led_config_t;

// --- Состояние (RAM) ---
typedef struct {
    led_mode_t mode;

    // BLINK CACHE
    uint64_t blink_period_us;   
    uint64_t blink_on_us;       

    // PATTERN
    // ВАЖНО: Массив должен быть static const (жить вечно)!
    const uint32_t *pattern_arr;
    size_t pattern_len;
    size_t pattern_idx;
    bool pattern_repeat;

    // TIMERS
    uint64_t state_start_time;  ///< Начало фазы (для коррекции дрейфа)
    uint64_t activity_end_time; ///< Дедлайн инверсии (Router effect)
    
    // STATE CACHE
    bool target_state;          ///< Логический уровень
    bool last_written_state;    ///< Физический уровень
    bool force_update;          ///< Флаг принудительной записи (Init)
} led_state_t;

typedef struct {
    const led_config_t *config;
    led_state_t *state;
} led_instance_t;

typedef struct {
    led_instance_t *leds;
    size_t count;
} led_context_t;

// --- API ---

bool led_init(led_context_t *ctx, led_instance_t *leds, size_t count);
void led_setup(led_context_t *ctx, uint8_t index, const led_config_t *cfg, led_state_t *st);

// Главный цикл (Drift-Free logic)
void led_update(led_context_t *ctx, uint64_t now_us);

// --- Control ---

void led_set_static(led_context_t *ctx, uint8_t led_id, bool on);
void led_set_blink(led_context_t *ctx, uint8_t led_id, uint16_t period_ms, uint8_t duty);
void led_set_pattern(led_context_t *ctx, uint8_t led_id, const uint32_t *pattern, size_t len, bool repeat);
void led_trigger(led_context_t *ctx, uint8_t led_id, uint16_t duration_ms, uint64_t now_us);

#ifdef __cplusplus
}
#endif

#endif // LEDLIB_H