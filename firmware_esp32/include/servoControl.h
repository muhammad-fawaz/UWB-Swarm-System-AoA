#ifndef SERVO_CONTROL_H
#define SERVO_CONTROL_H

#include "config.h"
#include <ESP32Servo.h>

extern Servo myServo;

// Moves the Servo from startAngle to the endAngle
void moveSmooth(int startAngle, int endAngle);

// Test code to check servo movement
void servoTest();

#endif