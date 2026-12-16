#ifndef BUZZER_DRIVER_H
#define BUZZER_DRIVER_H

#include <Arduino.h>
#include <nrf_gpio.h>

// Piezo buzzer configuration (matching src/real/testing/buzzer.cpp)
#define BUZZER_PIN     28    // D2 = P0.28
#define BUZZER_ON_MS   2000
#define BUZZER_OFF_MS  1000

class Buzzer {
private:
    uint32_t pin;
    bool active;

public:
    Buzzer(uint32_t gpioPin = BUZZER_PIN);
    void init();
    void activate();
    void deactivate();
    bool isActive() const;
};

#endif
