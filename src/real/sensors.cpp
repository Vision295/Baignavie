#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include "LSM6DS3.h"
#include "MAX30105.h"
#include <Adafruit_LPS35HW.h>
#include "sensors.h"
#include "sensorsParameters.h"
// !claude : HR/SpO2 algorithm by Robert Fraczkiewicz (github.com/aromring/MAX30102_by_RF).
// Included last: it defines the macros FS and ST. Replaces SparkFun's spo2_algorithm.h (BUFFER_SIZE clash).
#include "algorithm_by_RF.h"
static_assert(BUFFER_SIZE == OXI_BUFFER_LENGTH && FS == OXI_EFFECTIVE_RATE, "algorithm_by_RF.h FS/ST must match sensorsParameters.h"); // !claude

/*
 * Sensors module (code taken from testing/main2.ino).
 * readSensors() takes ~1 s: it refreshes OXI_NEW_SAMPLES oximeter samples
 * and reads the IMU once per oximeter sample to average it.
 * The get*() functions return the values of the last readSensors() call.
 */

// --- Sensor Objects ---
LSM6DS3 myIMU(I2C_MODE, IMU_I2C_ADDRESS); // Onboard IMU
MAX30105 particleSensor;                  // External Oximeter (0x57)
Adafruit_LPS35HW lps33hw;                 // External Barometer (0x5D)

// --- Sensor Status Flags ---
bool imuOK = false;
bool oxiOK = false;
bool baroOK = false;

// --- IMU Calibration Offsets ---
float gyroOffsetX = 0, gyroOffsetY = 0, gyroOffsetZ = 0;

// --- Oximeter Buffers & Variables ---
uint32_t irBuffer[OXI_BUFFER_LENGTH];
uint32_t redBuffer[OXI_BUFFER_LENGTH];
float spo2 = 0;            // !claude : float with the RF algorithm
int32_t heartRate = 0;
float oxiRatio = 0, oxiCorrel = 0; // !claude : RF signal quality (autocorrelation ratio, red/IR Pearson correlation)
int8_t validSPO2 = 0, validHeartRate = 0;

// !claude : IMU sums accumulated during one reading
static float accelSum[3], gyroSum[3], accelSqSum, gyroSqSum;
static int imuSamples = 0;

// !claude : one IMU sample added to the sums
static void sampleIMU() {
  if (!imuOK) return;
  float ax = myIMU.readFloatAccelX();
  float ay = myIMU.readFloatAccelY();
  float az = myIMU.readFloatAccelZ();
  float gx = (myIMU.readFloatGyroX() - gyroOffsetX);
  float gy = (myIMU.readFloatGyroY() - gyroOffsetY);
  float gz = (myIMU.readFloatGyroZ() - gyroOffsetZ);
  accelSum[0] += ax; accelSum[1] += ay; accelSum[2] += az;
  gyroSum[0] += gx;  gyroSum[1] += gy;  gyroSum[2] += gz;
  accelSqSum += ax * ax + ay * ay + az * az;
  gyroSqSum += gx * gx + gy * gy + gz * gz;
  imuSamples++;
}

// !claude : one oximeter sample stored at index i
static void readOxiSample(int i) {
  while (!particleSensor.available()) {
    particleSensor.check();
  }
  redBuffer[i] = particleSensor.getFIFORed(); // !claude : oldest buffered sample (getRed() returns the newest one)
  irBuffer[i] = particleSensor.getFIFOIR();   // !claude
  particleSensor.nextSample();
}

// Sensor initialization and readings
void initSensors() {
  Wire.begin();
  Wire.setClock(I2C_CLOCK); // 100kHz standard I2C for stability with jumper wires

  // 1. Initialize & Calibrate IMU
  myIMU.settings.accelRange = ACCEL_RANGE; // ±2g
  myIMU.settings.gyroRange  = GYRO_RANGE;  // ±245 dps
  if (myIMU.begin() == 0) {
    imuOK = true;
    Serial.println("IMU: OK. Calibrating... Keep board still for 2s.");
    delay(GYRO_CALIB_DURATION * 1000);
    for (int i = 0; i < GYRO_CALIB_SAMPLES; i++) {
      gyroOffsetX += myIMU.readFloatGyroX();
      gyroOffsetY += myIMU.readFloatGyroY();
      gyroOffsetZ += myIMU.readFloatGyroZ();
      delay(GYRO_CALIB_DELAY_MS);
    }
    gyroOffsetX /= GYRO_CALIB_SAMPLES;
    gyroOffsetY /= GYRO_CALIB_SAMPLES;
    gyroOffsetZ /= GYRO_CALIB_SAMPLES;
    Serial.println("IMU: Calibration complete!");
  } else {
    Serial.println("IMU: Not found!");
  }

  // 2. Initialize Barometer (LPS33HW)
  if (lps33hw.begin_I2C(BARO_I2C_ADDRESS)) {
    baroOK = true;
    Serial.println("Barometer (LPS33HW): OK");
  } else {
    Serial.println("Barometer (LPS33HW): Not found! Check wiring & CS/SDO pins.");
  }

  // 3. Initialize Oximeter (MAX30102)
  if (particleSensor.begin(Wire, I2C_SPEED_STANDARD)) {
    oxiOK = true;
    // ledBrightness=60, sampleAvg=4, ledMode=2 (Red+IR), sampleRate=100Hz -> 25 sps
    particleSensor.setup(OXI_LED_BRIGHTNESS, OXI_SAMPLE_AVERAGING, OXI_LED_MODE, OXI_SAMPLE_RATE, OXI_PULSE_WIDTH, OXI_ADC_RANGE);
    Serial.println("Oximeter (MAX30102): OK. Filling initial buffer (4s)...");

    // Fill the first 100 samples
    for (int i = 0; i < OXI_BUFFER_LENGTH; i++) readOxiSample(i); // !claude
  } else {
    Serial.println("Oximeter (MAX30102): Not found! Check wiring & 3V3 power.");
  }
}

SensorData readSensors() {
  // !claude : reset the IMU sums
  for (int i = 0; i < 3; i++) accelSum[i] = gyroSum[i] = 0;
  accelSqSum = gyroSqSum = 0;
  imuSamples = 0;

  // --- Read Oximeter (25 new samples = ~1 second) & Average IMU simultaneously ---
  if (oxiOK) {
    // Shift last 75 samples to the front
    for (int i = OXI_NEW_SAMPLES; i < OXI_BUFFER_LENGTH; i++) {
      redBuffer[i - OXI_NEW_SAMPLES] = redBuffer[i];
      irBuffer[i - OXI_NEW_SAMPLES] = irBuffer[i];
    }
    // Collect 25 new samples
    for (int i = OXI_BUFFER_LENGTH - OXI_NEW_SAMPLES; i < OXI_BUFFER_LENGTH; i++) {
      readOxiSample(i); // !claude
      sampleIMU();      // !claude
    }
    // !claude : no finger -> values not valid
    validSPO2 = validHeartRate = 0;
    if (irBuffer[OXI_BUFFER_LENGTH - 1] >= OXI_FINGER_THRESHOLD) {
      rf_heart_rate_and_oxygen_saturation(irBuffer, OXI_BUFFER_LENGTH, redBuffer, &spo2, &validSPO2, &heartRate, &validHeartRate, &oxiRatio, &oxiCorrel); // !claude
    }
  } else {
    // Fallback timing if Oximeter is disconnected
    for (int i = 0; i < ACCEL_AVERAGE_SAMPLES; i++) {
      sampleIMU();                     // !claude
      delay(1000 / ACCEL_SAMPLE_RATE); // 25 x 40ms = 1 second
    }
  }

  SensorData data;
  data.spo2 = getSpO2();
  data.heartRate = getHeartRate();
  data.temperature = getTemperature();
  data.pressure = getPressure();
  getAcceleration(data.acceleration); // !claude
  getGyroscope(data.gyroscope);       // !claude
  // !claude : std dev of the acceleration vector = sqrt(E[|a|^2] - |E[a]|^2)
  float a2 = data.acceleration[0] * data.acceleration[0] + data.acceleration[1] * data.acceleration[1] + data.acceleration[2] * data.acceleration[2];
  data.accelerationRms = imuSamples ? sqrtf(fmaxf(accelSqSum / imuSamples - a2, 0.0f)) : NAN;
  data.gyroscopeRms = imuSamples ? sqrtf(gyroSqSum / imuSamples) : NAN;
  return data;
}

// !claude : getters return NAN when the sensor is missing or the value is not valid
float getSpO2() {
  return (oxiOK && validSPO2) ? spo2 : NAN;
}
float getHeartRate() {
  return (oxiOK && validHeartRate) ? (float)heartRate : NAN;
}
float getTemperature() {
  return baroOK ? lps33hw.readTemperature() : NAN; // water/air temperature from the barometer (C)
}
float getPressure() {
  return baroOK ? lps33hw.readPressure() : NAN; // hPa
}

void getAcceleration(float out[3]) {
  for (int i = 0; i < 3; i++) out[i] = imuSamples ? accelSum[i] / imuSamples : NAN; // !claude : mean over the reading (g)
}

void getGyroscope(float out[3]) {
  for (int i = 0; i < 3; i++) out[i] = imuSamples ? gyroSum[i] / imuSamples : NAN; // !claude : mean over the reading (dps)
}

// !claude : not called yet. MAX3010x die temperature (C), NOT the water temperature
float getOximeterDieTemperature() {
  return oxiOK ? particleSensor.readTemperature() : NAN;
}
