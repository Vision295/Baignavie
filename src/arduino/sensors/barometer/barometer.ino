#include "driver.h"

Barometer barometer;

void setup() {
    Serial.begin(115200);
    while (!Serial);

    Serial.println("Initializing Barometer (LPS33HW/LPS35HW)...");
    while (!barometer.initSensor()) {
        Serial.println("Barometer (LPS33HW): Not found! Check wiring & CS/SDO pins.");
        delay(2000);
    }

    Serial.println("Barometer (LPS33HW): OK.");
    Serial.println("====================================");
}

void loop() {
    BarometerData baro = barometer.readMeasurement();

    if (!baro.valid) {
        Serial.println("Baro       | Read failed (NaN)");
    } else {
        Serial.print("Baro       | Temp: ");
        Serial.print(baro.temperatureC, 2);
        Serial.print(" C | Pressure: ");
        Serial.print(baro.pressureHpa, 2);
        Serial.println(" hPa");
    }

    delay(BARO_SAMPLE_DELAY);
}
