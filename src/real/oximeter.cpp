#include "Oximeter.h"

bool Oximeter::initSensor(TwoWire &wire) {
    if (!sensor.begin(wire, I2C_SPEED_STANDARD)) {
        return false;
    }

    sensor.setup(60, 4, 2, 100, 411, 4096);

    return true;
}

void Oximeter::readSample(uint32_t &red, uint32_t &ir) {
    while (!sensor.available()) {
        sensor.check();
    }

    red = sensor.getRed();
    ir = sensor.getIR();

    sensor.nextSample();
}

void Oximeter::initBuffer() {
    for (int i = 0; i < BUFFER_SIZE; i++) {
        readSample(redBuffer[i], irBuffer[i]);
    }

    calculate();
}

void Oximeter::calculate() {
    int8_t validSPO2;
    int8_t validHeartRate;

    maxim_heart_rate_and_oxygen_saturation(
        irBuffer,
        BUFFER_SIZE,
        redBuffer,
        &data.spo2,
        &validSPO2,
        &data.heartRate,
        &validHeartRate
    );

    data.validSPO2 = validSPO2;
    data.validHeartRate = validHeartRate;
}

OximeterData Oximeter::readMeasurement() {
    // Shift the buffer, keeping the latest 75 samples
    for (int i = NEW_SAMPLES; i < BUFFER_SIZE; i++) {
        redBuffer[i - NEW_SAMPLES] = redBuffer[i];
        irBuffer[i - NEW_SAMPLES] = irBuffer[i];
    }

    // Collect 25 new samples
    for (int i = BUFFER_SIZE - NEW_SAMPLES; i < BUFFER_SIZE; i++) {
        readSample(redBuffer[i], irBuffer[i]);
    }

    calculate();

    return data;
}