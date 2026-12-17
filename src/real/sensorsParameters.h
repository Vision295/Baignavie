#ifndef SENSORSPARAMETERS_H
#define SENSORSPARAMETERS_H

// --- MAX30102 Oximeter ---
#define OXI_SAMPLE_RATE       100
#define OXI_EFFECTIVE_RATE    25
#define OXI_BUFFER_LENGTH     100
#define OXI_WINDOW_DURATION   4
#define OXI_LED_BRIGHTNESS    60
#define OXI_SAMPLE_AVERAGING  4
#define OXI_LED_MODE          2
#define OXI_PULSE_WIDTH       411
#define OXI_ADC_RANGE         4096
#define OXI_FINGER_THRESHOLD  50000
#define OXI_NEW_SAMPLES       25     // !claude : samples refreshed per reading (= 1 s at 25 sps)

// --- LSM6DS3 Accelerometer ---
#define IMU_I2C_ADDRESS       0x6A   // !claude
#define ACCEL_RANGE           2
#define ACCEL_SAMPLE_RATE     25
#define ACCEL_AVERAGE_SAMPLES 25

// --- LSM6DS3 Gyroscope ---
#define GYRO_RANGE            245
#define GYRO_SAMPLE_RATE      25
#define GYRO_CALIB_SAMPLES    200
#define GYRO_CALIB_DURATION   1
#define GYRO_CALIB_DELAY_MS   5      // !claude : delay between two calibration samples

// --- LPS35HW Barometer ---
#define BARO_I2C_ADDRESS      0x5D
#define BARO_SAMPLE_RATE      1

// --- I2C ---
#define I2C_CLOCK             100000

// --- Serial ---
#define SERIAL_BAUD_RATE      115200

#endif
