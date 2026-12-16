#include "driver.h"

Buzzer::Buzzer(uint32_t gpioPin)
    : pin(gpioPin), active(false) {}

void Buzzer::init() {
    // Configure output in High Drive on LOW side (active-LOW)
    nrf_gpio_pin_set(pin);

    nrf_gpio_cfg(
        pin,
        NRF_GPIO_PIN_DIR_OUTPUT,
        NRF_GPIO_PIN_INPUT_DISCONNECT,
        NRF_GPIO_PIN_NOPULL,
        NRF_GPIO_PIN_H0S1,
        NRF_GPIO_PIN_NOSENSE
    );

    active = false;
}

void Buzzer::activate() {
    nrf_gpio_pin_clear(pin);
    active = true;
}

void Buzzer::deactivate() {
    nrf_gpio_pin_set(pin);
    active = false;
}

bool Buzzer::isActive() const {
    return active;
}
