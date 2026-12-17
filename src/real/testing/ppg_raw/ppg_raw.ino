// !claude : streams the raw MAX30102 samples (no HR/SpO2 algorithm) to look at the PPG curves.
// Output, one line per sample:  red:<value>,ir:<value>
//  - Arduino IDE: Tools > Serial Plotter (115200)
//  - Python: src/simulation/capture_ppg.py (saves a CSV + plots)
#include <Wire.h>
#include "MAX30105.h"

// Same settings as src/real/sensorsParameters.h (copy them here if you change them there)
#define OXI_LED_BRIGHTNESS    60    // LED current, 0..255 (60 ~ 12 mA)
#define OXI_SAMPLE_AVERAGING  4     // 4 -> 100 Hz / 4 = 25 sps (set 1 for 100 sps, nicer curves)
#define OXI_LED_MODE          2     // Red + IR
#define OXI_SAMPLE_RATE       100
#define OXI_PULSE_WIDTH       411   // 18 bits
#define OXI_ADC_RANGE         4096  // nA full scale. Values stuck at 262143 = saturation -> raise it

// 1 = remove the DC part so the pulse is visible in the Serial Plotter
// 0 = raw ADC values (use this for the Python capture)
#define PLOT_AC 0

MAX30105 particleSensor;
float dcRed = 0, dcIr = 0;

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000);
  Wire.begin();
  Wire.setClock(400000);
  if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) {
    Serial.println("Oximeter not found");
    while (true);
  }
  particleSensor.setup(OXI_LED_BRIGHTNESS, OXI_SAMPLE_AVERAGING, OXI_LED_MODE,
                       OXI_SAMPLE_RATE, OXI_PULSE_WIDTH, OXI_ADC_RANGE);
}

void loop() {
  // check() pulls the FIFO into a 4-sample buffer: call it often so no sample is lost
  particleSensor.check();
  while (particleSensor.available()) {
    float red = particleSensor.getFIFORed();
    float ir  = particleSensor.getFIFOIR();
    particleSensor.nextSample();
#if PLOT_AC
    if (dcRed == 0) { dcRed = red; dcIr = ir; }
    dcRed += 0.05f * (red - dcRed);   // slow moving average = DC
    dcIr  += 0.05f * (ir - dcIr);
    red = dcRed - red;                // inverted: blood absorbs light, so the pulse goes up
    ir  = dcIr - ir;
#endif
    Serial.print("red:"); Serial.print(red, 0);
    Serial.print(",ir:"); Serial.println(ir, 0);
  }
}
