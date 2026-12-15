# CODE 
our code architecture is like this : 
```
.
├── actioners.cpp
├── actioners.h
├── decide.cpp
├── decide.h
├── main.cpp
├── README.md
├── sensors.cpp
├── sensors.h
└── testing
    ├── buzzer.cpp
    ├── imu.cpp
    ├── imu.h
    ├── main2.ino
    ├── main.ino
    ├── oximeter.cpp
    ├── oximeter.h
    └── README.md

2 directories, 16 files
```

The testing contain the actual codes that work
The rest is supposed to be the final architecture cleaner version of this same code + a decider added to it

Our stack is as follows : 
 - Carte XIAO BLE nRF52840 Sense 102010469  
 - Buzzer piézo RS PRO, 12V c.c. max, 3 V c.c. 85 dB, Panneau 13.5 mm Continu 44 mm, pilotage int.
 - Baromètre de précision Grove 101020068 
 - Optical pulse oximetry and heart-rate sensor Oximeter 5 Click
 - HackSpark Basic Lite pack kit pour Arduino et MCUs (breadboard, cables, leds, moteur, etc.) 

c: check all the files and edit the code to make a minimal version of the architecture i have given. Your goal is to write a code that works and can be upgraded. 
For this purpose add as few lines as possible and mainly use already written code that you must output on the different files to form the architecture i impose to you.
When you write a new line or some new code comment the block with `// !claude` and when you just copy paste a line from already written code don’t add these comments to it. 