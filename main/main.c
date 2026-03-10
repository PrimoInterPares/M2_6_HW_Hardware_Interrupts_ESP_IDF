#include <stdio.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"

#define ACTIVE_TASK 1 

#define PIN_BUTTON GPIO_NUM_4 

static const char *TAG = "HW_DEBOUNCE";

uint32_t get_millis() {
    return (uint32_t)(esp_timer_get_time() / 1000ULL);
}

#if ACTIVE_TASK == 1

static volatile bool button_pressed = false;
static uint32_t counter = 0;

static void IRAM_ATTR button_isr_handler(void* arg) {
    button_pressed = true;
}

void app_main(void) {
    ESP_LOGI(TAG, "TASK 1");

    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_POSEDGE, 
        .pin_bit_mask = (1ULL << PIN_BUTTON),
        .mode = GPIO_MODE_INPUT,
        .pull_down_en = 0,
        .pull_up_en = 0
    };
    gpio_config(&io_conf);

    gpio_install_isr_service(0);
    gpio_isr_handler_add(PIN_BUTTON, button_isr_handler, NULL);

    while (1) {
        if (button_pressed) {
            button_pressed = false; // Обов'язково скидаємо прапорець!
            counter++;
            ESP_LOGI(TAG, "Клік! Лічильник: %" PRIu32, counter);
        }
        vTaskDelay(pdMS_TO_TICKS(10)); // Віддаємо час ОС
    }
}

#elif ACTIVE_TASK == 2

static volatile bool button_pressed = false;
static uint32_t counter = 0;
static uint32_t last_interrupt_time = 0;

static void IRAM_ATTR button_isr_handler(void* arg) {
    button_pressed = true;
}

void app_main(void) {
    ESP_LOGI(TAG, "TASK 2");

    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_POSEDGE, 
        .pin_bit_mask = (1ULL << PIN_BUTTON),
        .mode = GPIO_MODE_INPUT,
        .pull_down_en = 0, 
        .pull_up_en = 0
    };
    gpio_config(&io_conf);
    gpio_install_isr_service(0);
    gpio_isr_handler_add(PIN_BUTTON, button_isr_handler, NULL);

    while (1) {
        if (button_pressed) {
            button_pressed = false;
            uint32_t current_time = get_millis();

            if (current_time - last_interrupt_time > 50) {
                counter++;
                ESP_LOGI(TAG, "Клік! Лічильник: %" PRIu32, counter);
                last_interrupt_time = current_time;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

#elif ACTIVE_TASK == 3

static volatile bool isr_triggered = false;
static uint32_t counter = 0;

static bool checking_state = false;
static uint32_t check_start_time = 0;

static void IRAM_ATTR button_isr_handler(void* arg) {
    isr_triggered = true; 
}

void app_main(void) {
    ESP_LOGI(TAG, "TASK 3");

    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_POSEDGE, 
        .pin_bit_mask = (1ULL << PIN_BUTTON),
        .mode = GPIO_MODE_INPUT,
        .pull_down_en = 0, 
        .pull_up_en = 0
    };
    gpio_config(&io_conf);
    gpio_install_isr_service(0);
    gpio_isr_handler_add(PIN_BUTTON, button_isr_handler, NULL);

    while (1) {
        if (isr_triggered) {
            isr_triggered = false;
            checking_state = true;
            check_start_time = get_millis();
        }

        if (checking_state && (get_millis() - check_start_time >= 50)) {
            checking_state = false; 
            
            if (gpio_get_level(PIN_BUTTON) == 1) {
                counter++;
                ESP_LOGI(TAG, "Клік! Лічильник: %" PRIu32, counter);
            } else {
                ESP_LOGW(TAG, "Шум відфільтровано");
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

#elif ACTIVE_TASK == 4

typedef enum {
    IDLE,
    DEBOUNCE_PRESS,
    PRESSED,
    DEBOUNCE_RELEASE
} button_state_t;

static uint32_t counter = 0;

void app_main(void) {
    ESP_LOGI(TAG, "TASK 4");

    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_DISABLE, 
        .pin_bit_mask = (1ULL << PIN_BUTTON),
        .mode = GPIO_MODE_INPUT,
        .pull_down_en = 0, 
        .pull_up_en = 0
    };
    gpio_config(&io_conf);

    button_state_t state = IDLE;
    uint32_t state_timer = 0;

    while (1) {
        uint32_t current_time = get_millis();
        bool is_high = (gpio_get_level(PIN_BUTTON) == 1);

        switch (state) {
            case IDLE:
                if (is_high) {
                    state_timer = current_time;
                    state = DEBOUNCE_PRESS; 
                }
                break;

            case DEBOUNCE_PRESS:
                if (current_time - state_timer >= 50) { 
                    if (is_high) { 
                        counter++;
                        ESP_LOGI(TAG, "Клік (Машина станів)! Лічильник: %" PRIu32, counter);
                        state = PRESSED;
                    } else {
                        state = IDLE;
                    }
                }
                break;

            case PRESSED:
                if (!is_high) { 
                    state_timer = current_time;
                    state = DEBOUNCE_RELEASE;
                }
                break;

            case DEBOUNCE_RELEASE:
                if (current_time - state_timer >= 50) {
                    if (!is_high) {
                        state = IDLE; 
                    } else {
                        state = PRESSED;
                    }
                }
                break;
        }

        vTaskDelay(pdMS_TO_TICKS(5)); 
    }
}

#endif