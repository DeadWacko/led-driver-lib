#include <stdio.h>
#include <stdlib.h> // для rand()
#include "pico/stdlib.h"
#include "ledlib.h"

// --- Config ---
#define PIN_LED_1  2
#define PIN_LED_2  3
#define PIN_LED_3  4

// Логические имена
#define ID_STAT  10
#define ID_NET   20
#define ID_ERR   30

// --- Patterns ---

// Паттерн "Двойное сердцебиение": Тук-тук ..... Тук-тук
// Четные = ON, Нечетные = OFF
static const uint32_t pat_heartbeat[] = {
    80, 100, 80, 900 // Вкл 80, Выкл 100, Вкл 80, Выкл 900
};

// Паттерн "SOS"
static const uint32_t pat_sos[] = {
    100,100, 100,100, 100,300,  // S ...
    300,100, 300,100, 300,300,  // O ---
    100,100, 100,100, 100,2000  // S ... (Pause)
};

// --- HAL ---
void gpio_writer(void *arg, bool state) {
    gpio_put((uint)(uintptr_t)arg, state);
}

// --- Objects ---
led_instance_t leds[3];
led_state_t led_states[3];
led_context_t ctx;

const led_config_t cfg_1 = { ID_STAT, false, gpio_writer, (void*)PIN_LED_1 };
const led_config_t cfg_2 = { ID_NET,  false, gpio_writer, (void*)PIN_LED_2 };
const led_config_t cfg_3 = { ID_ERR,  false, gpio_writer, (void*)PIN_LED_3 };

int main() {
    stdio_init_all();
    sleep_ms(2000); // Ждем USB

    // Инициализация железа
    const uint pins[] = {PIN_LED_1, PIN_LED_2, PIN_LED_3};
    for(int i=0; i<3; i++) {
        gpio_init(pins[i]);
        gpio_set_dir(pins[i], GPIO_OUT);
    }

    // Инициализация библиотеки
    led_init(&ctx, leds, 3);
    led_setup(&ctx, 0, &cfg_1, &led_states[0]);
    led_setup(&ctx, 1, &cfg_2, &led_states[1]);
    led_setup(&ctx, 2, &cfg_3, &led_states[2]);

    printf("LED Demo Started on GP2, GP3, GP4\n");

    // --- Начальные установки ---
    
    // LED 2 (NET): Режим "Поиск сети" (мигание 5Гц)
    led_set_blink(&ctx, ID_NET, 200, 50);

    // LED 3 (ERR): Паттерн Heartbeat
    led_set_pattern(&ctx, ID_ERR, pat_heartbeat, 4, true);

    uint32_t counter = 0;

    while (true) {
        uint64_t now = time_us_64();
        
        // --- 1. Обновление библиотеки ---
        led_update(&ctx, now);

        // --- 2. Демонстрация режимов для LED 1 (STAT) ---
        // Меняем режим каждые ~3 секунды
        if (counter % 300 == 0) {
            int phase = (counter / 300) % 4;
            switch(phase) {
                case 0:
                    printf("[LED 1] Static ON\n");
                    led_set_static(&ctx, ID_STAT, true);
                    break;
                case 1:
                    printf("[LED 1] Slow Blink (1s)\n");
                    led_set_blink(&ctx, ID_STAT, 1000, 50);
                    break;
                case 2:
                    printf("[LED 1] Static OFF\n");
                    led_set_static(&ctx, ID_STAT, false);
                    break;
                case 3:
                    printf("[LED 1] SOS Pattern\n");
                    led_set_pattern(&ctx, ID_STAT, pat_sos, 18, true);
                    break;
            }
        }

        // --- 3. Симуляция трафика для LED 2 (NET) ---
        // Светодиод мигает (ищет сеть), но "Trigger" заставляет его 
        // хаотично сбиваться, создавая эффект активности.
        if (rand() % 100 < 5) { // 5% шанс на каждом цикле
            led_trigger(&ctx, ID_NET, 30, now); // Вспышка/Пропуск на 30мс
        }

        counter++;
        sleep_ms(10); // Эмуляция нагрузки и тика системы (100Гц)
    }
}