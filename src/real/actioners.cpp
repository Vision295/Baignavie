#include <Arduino.h> // !claude
#include "actioners.h"
#include <nrf_gpio.h>


/*
c: consider the different possibilities
and addings for this minimal code to do more things
(write some code for leds for example but don’t use this code because no led are on the system so far)
*/
/* !claude : possible additions
 *  - LEDs (below, not called): external LED on a free pin, or the onboard
 *    RGB LED of the XIAO (LED_RED / LED_GREEN / LED_BLUE, active LOW)
 *  - beeping pattern instead of a continuous tone (needs a non-blocking timer)
 *  - vibration motor of the HackSpark kit (through a transistor, like the buzzer)
 *  - BLE notification to a lifeguard phone (nRF52840 radio)
 */

#define BUZZER_PIN 28  // D2 = P0.28
#define LED_PIN    LED_RED // !claude : change to the pin of an external LED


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

// !claude : the buzzer is active LOW (see testing/buzzer.cpp)
void activateBuzzer() {
    // Activer
    nrf_gpio_pin_clear(BUZZER_PIN);
}

void deactivateBuzzer() {
    // Désactiver
    nrf_gpio_pin_set(BUZZER_PIN);
}

// !claude : not called yet (no LED on the system so far)
void initLed() {
    pinMode(LED_PIN, OUTPUT);
    setLed(false);
}

void setLed(bool on) {
    digitalWrite(LED_PIN, on ? LOW : HIGH); // active LOW for the onboard LED, invert for an external one
}
