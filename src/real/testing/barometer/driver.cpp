#include "driver.h"
#include <math.h>

bool Barometer::initSensor(TwoWire &wire, uint8_t i2cAddr) {
    wire.begin();
    wire.setClock(BARO_I2C_CLOCK); // 100kHz standard I2C for stability with jumper wires

    if (!sensor.begin_I2C(i2cAddr, &wire)) {
        return false;
    }

    return true;
}

BarometerData Barometer::readMeasurement() {
    BarometerData data;
    data.temperatureC = sensor.readTemperature();
    data.pressureHpa = sensor.readPressure();
    data.valid = !isnan(data.temperatureC) && !isnan(data.pressureHpa);
    return data;
}
