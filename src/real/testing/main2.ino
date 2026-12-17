#include <Wire.h>
#include "LSM6DS3.h"
#include "MAX30105.h"
#include "spo2_algorithm.h"
#include <Adafruit_LPS35HW.h>

// --- Sensor Objects ---
LSM6DS3 myIMU(I2C_MODE, 0x6A);           // Onboard IMU
MAX30105 particleSensor;                 // External Oximeter (0x57)
Adafruit_LPS35HW lps33hw;                // External Barometer (0x5D)

// --- Sensor Status Flags ---
bool imuOK = false;
bool oxiOK = false;
bool baroOK = false;

// --- IMU Calibration Offsets ---
float gyroOffsetX = 0, gyroOffsetY = 0, gyroOffsetZ = 0;

// --- Oximeter Buffers & Variables ---
#define BUFFER_LENGTH 100                // 4 seconds at 25 samples/sec
uint32_t irBuffer[BUFFER_LENGTH];
uint32_t redBuffer[BUFFER_LENGTH];
int32_t spo2 = 0, heartRate = 0;
int8_t validSPO2 = 0, validHeartRate = 0;

void setup() {
  Serial.begin(115200);
  while (!Serial);

  Wire.begin();
  Wire.setClock(100000); // 100kHz standard I2C for stability with jumper wires

  // 1. Initialize & Calibrate IMU
  myIMU.settings.accelRange = 2;   // ±2g
  myIMU.settings.gyroRange  = 245; // ±245 dps
  if (myIMU.begin() == 0) {
    imuOK = true;
    Serial.println("IMU: OK. Calibrating... Keep board still for 2s.");
    delay(1000);
    int calSamples = 200;
    for (int i = 0; i < calSamples; i++) {
      gyroOffsetX += myIMU.readFloatGyroX();
      gyroOffsetY += myIMU.readFloatGyroY();
      gyroOffsetZ += myIMU.readFloatGyroZ();
      delay(5);
    }
    gyroOffsetX /= calSamples;
    gyroOffsetY /= calSamples;
    gyroOffsetZ /= calSamples;
    Serial.println("IMU: Calibration complete!");
  } else {
    Serial.println("IMU: Not found!");
  }

  // 2. Initialize Barometer (LPS33HW)
  if (lps33hw.begin_I2C(0x5D)) {
    baroOK = true;
    Serial.println("Barometer (LPS33HW): OK");
  } else {
    Serial.println("Barometer (LPS33HW): Not found! Check wiring & CS/SDO pins.");
  }

  // 3. Initialize Oximeter (MAX30102)
  if (particleSensor.begin(Wire, I2C_SPEED_STANDARD)) {
    oxiOK = true;
    // ledBrightness=60, sampleAvg=4, ledMode=2 (Red+IR), sampleRate=100Hz -> 25 sps
    particleSensor.setup(60, 4, 2, 100, 411, 4096);
    Serial.println("Oximeter (MAX30102): OK. Filling initial buffer (4s)...");

    // Fill the first 100 samples
    for (byte i = 0; i < BUFFER_LENGTH; i++) {
      while (!particleSensor.available()) {
        particleSensor.check();
      }
      redBuffer[i] = particleSensor.getRed();
      irBuffer[i] = particleSensor.getIR();
      particleSensor.nextSample();
    }
    maxim_heart_rate_and_oxygen_saturation(irBuffer, BUFFER_LENGTH, redBuffer, &spo2, &validSPO2, &heartRate, &validHeartRate);
  } else {
    Serial.println("Oximeter (MAX30102): Not found! Check wiring & 3V3 power.");
  }

  Serial.println("====================================");
}

void loop() {
  float ax = 0, ay = 0, az = 0;
  float gx = 0, gy = 0, gz = 0;
  int imuSamples = 25;

  // --- Read Oximeter (25 new samples = ~1 second) & Average IMU simultaneously ---
  if (oxiOK) {
    // Shift last 75 samples to the front
    for (byte i = 25; i < BUFFER_LENGTH; i++) {
      redBuffer[i - 25] = redBuffer[i];
      irBuffer[i - 25] = irBuffer[i];
    }

    // Collect 25 new samples
    for (byte i = 75; i < BUFFER_LENGTH; i++) {
      while (!particleSensor.available()) {
        particleSensor.check();
      }
      redBuffer[i] = particleSensor.getRed();
      irBuffer[i] = particleSensor.getIR();
      particleSensor.nextSample();

      // Sample IMU once per oximeter sample for smooth averaging
      if (imuOK) {
        ax += myIMU.readFloatAccelX();
        ay += myIMU.readFloatAccelY();
        az += myIMU.readFloatAccelZ();
        gx += (myIMU.readFloatGyroX() - gyroOffsetX);
        gy += (myIMU.readFloatGyroY() - gyroOffsetY);
        gz += (myIMU.readFloatGyroZ() - gyroOffsetZ);
      }
    }
  } else {
    // Fallback timing if Oximeter is disconnected
    for (int i = 0; i < imuSamples; i++) {
      if (imuOK) {
        ax += myIMU.readFloatAccelX();
        ay += myIMU.readFloatAccelY();
        az += myIMU.readFloatAccelZ();
        gx += (myIMU.readFloatGyroX() - gyroOffsetX);
        gy += (myIMU.readFloatGyroY() - gyroOffsetY);
        gz += (myIMU.readFloatGyroZ() - gyroOffsetZ);
      }
      delay(40); // 25 x 40ms = 1 second
    }
  }

  // --- Print IMU Data ---
  if (imuOK) {
    ax /= imuSamples; ay /= imuSamples; az /= imuSamples;
    gx /= imuSamples; gy /= imuSamples; gz /= imuSamples;

    Serial.print("Accel (g)  | X: "); Serial.print(ax, 3);
    Serial.print(" | Y: ");           Serial.print(ay, 3);
    Serial.print(" | Z: ");           Serial.println(az, 3);

    Serial.print("Gyro (dps) | X: "); Serial.print(gx, 3);
    Serial.print(" | Y: ");           Serial.print(gy, 3);
    Serial.print(" | Z: ");           Serial.println(gz, 3);
  }

  // --- Print Barometer Data ---
  if (baroOK) {
    float tempC = lps33hw.readTemperature();
    float pressureHpa = lps33hw.readPressure();
    Serial.print("Baro       | Temp: "); Serial.print(tempC, 2);
    Serial.print(" C | Pressure: ");     Serial.print(pressureHpa, 2);
    Serial.println(" hPa");
  }

  // --- Print Oximeter Data ---
  if (oxiOK) {
    if (irBuffer[99] < 50000) {
      Serial.println("Oximeter   | No finger detected");
    } else {
      maxim_heart_rate_and_oxygen_saturation(irBuffer, BUFFER_LENGTH, redBuffer, &spo2, &validSPO2, &heartRate, &validHeartRate);
      Serial.print("Oximeter   | HR: ");
      if (validHeartRate) { Serial.print(heartRate); Serial.print(" BPM"); }
      else                { Serial.print("Calc..."); }

      Serial.print(" | SpO2: ");
      if (validSPO2)      { Serial.print(spo2); Serial.println(" %"); }
      else                { Serial.println("Calc..."); }
    }
  }

  Serial.println("------------------------------------");
}