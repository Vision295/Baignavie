#include "actioners.h"
#include <nrf_gpio.h>


/* 
c: consider the different possibilities 
and addings for this minimal code to do more things 
(write some code for leds for example but don’t use this code because no led are on the system so far)
*/

#define BUZZER_PIN 28 


void initActioners() {
    // Initialize any necessary components for actioners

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

void activateBuzzer() {
    // Code to activate the buzzer
    nrf_gpio_pin_set(BUZZER_PIN);
}

void deactivateBuzzer() {
    // Code to deactivate the buzzer
    nrf_gpio_pin_clear(BUZZER_PIN);
}
