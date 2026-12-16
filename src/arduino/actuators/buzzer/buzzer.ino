#include "driver.h"

Buzzer buzzer;

void setup() {
    Serial.begin(115200);
    unsigned long start = millis();
    while (!Serial && millis() - start < 2000);

    buzzer.init();
    Serial.println("Buzzer (D2 / P0.28, active-LOW H0S1): Ready.");
    Serial.println("====================================");
}

void loop() {
    Serial.println("Buzzer     | ON");
    buzzer.activate();
    delay(BUZZER_ON_MS);

    Serial.println("Buzzer     | OFF");
    buzzer.deactivate();
    delay(BUZZER_OFF_MS);
}
