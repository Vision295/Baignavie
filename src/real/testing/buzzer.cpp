#include <nrf_gpio.h>

#define BUZZER_PIN 28  // D2 = P0.28

void setup() {
    // Configurer la sortie en High Drive côté LOW
    nrf_gpio_pin_set(BUZZER_PIN);

    nrf_gpio_cfg(
        BUZZER_PIN,
        NRF_GPIO_PIN_DIR_OUTPUT,
        NRF_GPIO_PIN_INPUT_DISCONNECT,
        NRF_GPIO_PIN_NOPULL,
        NRF_GPIO_PIN_H0S1,
        NRF_GPIO_PIN_NOSENSE
    );
}

void loop() {
    // Activer
    nrf_gpio_pin_clear(BUZZER_PIN);
    delay(1000);

    // Désactiver
    nrf_gpio_pin_set(BUZZER_PIN);
    delay(2000);
}
