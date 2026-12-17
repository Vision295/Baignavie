#ifndef DECIDETHRESHOLDS_H
#define DECIDETHRESHOLDS_H


#define ARMS_RATE 20
// to be continued ... for thresholds for all parameters 

// !claude : placeholder values, to be tuned with real measurements
#define GRMS_RATE              20      // G_RMS <= 20% * G_ref
#define ACCEL_RMS_REF          0.3f    // A_ref : movement of a swimmer (g), to measure
#define GYRO_RMS_REF           100.0f  // G_ref : rotation of a swimmer (dps), to measure
#define SPO2_MIN               94.0f   // SpO2 < 94 %
#define SPO2_DROP_MAX          4.0f    // drop >= 4 points vs reference
#define HR_DELTA_MAX           30.0f   // FC - FC_ref >= 30 bpm
#define PRESSURE_DELTA_MAX     2.0f    // P - P0 > 2 hPa (~2 cm under water)
#define TEMP_COLD              20.0f   // colder water adds 1 to the score
#define DECIDE_WINDOW_READINGS 10      // ~10 s (one reading = ~1 s)
#define DECIDE_ALERT_SCORE     3.0f    // buzzer when score >= this

#endif
