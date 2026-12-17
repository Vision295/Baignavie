# CODE 
our code architecture is like this : 
```
.
├── actioners.cpp / .h        buzzer (+ LED functions, not used yet)
├── algorithm_by_RF.cpp / .h  HR/SpO2 algorithm by R. Fraczkiewicz (github.com/aromring/MAX30102_by_RF, MIT-style license)
├── decide.cpp / .h           minimal scoring -> alert
├── decideThreshold.h         decision thresholds (to tune)
├── main.cpp                  setup() / loop()
├── real.ino                  empty, required by the Arduino IDE
├── sensors.cpp / .h          IMU + barometer + oximeter (from testing/main2.ino)
├── sensorsParameters.h       sensor settings
├── README.md
└── testing                   individual working tests (open each sketch separately)
    ├── buzzer.cpp
    ├── imu.cpp / imu.h
    ├── main.ino
    ├── main2.ino
    ├── oximeter.cpp / oximeter.h
    ├── ppg_raw/ppg_raw.ino   raw PPG stream (Serial Plotter or src/simulation/capture_ppg.py)
    └── README.md
```
Libraries: Seeed nRF52 boards, Seeed Arduino LSM6DS3, SparkFun MAX3010x, Adafruit LPS35HW.

The testing contain the actual codes that work
The rest is supposed to be the final architecture cleaner version of this same code + a decider added to it

Our stack is as follows : 
 - Carte XIAO BLE nRF52840 Sense 102010469  
 - Buzzer piézo RS PRO, 12V c.c. max, 3 V c.c. 85 dB, Panneau 13.5 mm Continu 44 mm, pilotage int.
 - Baromètre de précision Grove 101020068 
 - Capteur de pouls et d'oxygène Gravity SEN0518  
 - HackSpark Basic Lite pack kit pour Arduino et MCUs (breadboard, cables, leds, moteur, etc.) 

c: check all the files and edit the code to make a minimal version of the architecture i have given. Your goal is to write a code that works and can be upgraded. 
For this purpose add as few lines as possible and mainly use already written code that you must output on the different files to form the architecture i impose to you.
When you write a new line or some new code comment the block with `// !claude` and when you just copy paste a line from already written code don’t add these comments to it. 