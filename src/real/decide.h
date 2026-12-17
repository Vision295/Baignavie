#ifndef DECIDE_H
#define DECIDE_H

typedef struct decideThresholds {
    float accelerationThresohold;
    float gyroscopeThresohold;
    float spo2Thresohold;
    float fcThresohold;
    float temperatureThresohold;
} decideThresholds;

decideThresholds computeThresholds();

#endif