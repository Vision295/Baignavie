#include "driver.h"

bool Oximeter::initSensor(TwoWire &wire) {
    wire.begin();
    wire.setClock(100000); // 100kHz standard I2C for stability with jumper wires

    if (!sensor.begin(wire, I2C_SPEED_STANDARD)) {
        return false;
    }

    sensor.setup(
        OXI_LED_BRIGHTNESS,
        OXI_SAMPLE_AVERAGING,
        OXI_LED_MODE,
        OXI_SAMPLE_RATE,
        OXI_PULSE_WIDTH,
        OXI_ADC_RANGE
    );

    data = {0, 0, false, false, false, 0, 0};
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
    for (int i = 0; i < OXI_BUFFER_LENGTH; i++) {
        readSample(redBuffer[i], irBuffer[i]);
    }

    data.red = redBuffer[OXI_BUFFER_LENGTH - 1];
    data.ir = irBuffer[OXI_BUFFER_LENGTH - 1];
    data.fingerDetected = (data.ir >= OXI_FINGER_THRESHOLD);

    if (data.fingerDetected) {
        calculate();
    }
}

void Oximeter::calculate() {
    int8_t validSPO2 = 0;
    int8_t validHeartRate = 0;

    maxim_heart_rate_and_oxygen_saturation(
        irBuffer,
        OXI_BUFFER_LENGTH,
        redBuffer,
        &data.spo2,
        &validSPO2,
        &data.heartRate,
        &validHeartRate
    );

    data.validSPO2 = (validSPO2 == 1);
    data.validHeartRate = (validHeartRate == 1);
}

OximeterData Oximeter::readMeasurement() {
    // Shift the buffer, keeping the latest 75 samples
    for (int i = OXI_NEW_SAMPLES; i < OXI_BUFFER_LENGTH; i++) {
        redBuffer[i - OXI_NEW_SAMPLES] = redBuffer[i];
        irBuffer[i - OXI_NEW_SAMPLES] = irBuffer[i];
    }

    // Collect 25 new samples (~1 second)
    for (int i = OXI_BUFFER_LENGTH - OXI_NEW_SAMPLES; i < OXI_BUFFER_LENGTH; i++) {
        readSample(redBuffer[i], irBuffer[i]);
    }

    data.red = redBuffer[OXI_BUFFER_LENGTH - 1];
    data.ir = irBuffer[OXI_BUFFER_LENGTH - 1];
    data.fingerDetected = (data.ir >= OXI_FINGER_THRESHOLD);

    if (data.fingerDetected) {
        calculate();
    } else {
        data.heartRate = 0;
        data.spo2 = 0;
        data.validHeartRate = false;
        data.validSPO2 = false;
    }

    return data;
}
