#ifndef SERVO_CONTROL_H
#define SERVO_CONTROL_H

#include "config.h"
#include <ESP32Servo.h>

extern Servo myServo;

// Initializes the servo to the default position (run once at start)
void servoInitPos();

// Test code to check servo movement
void servoTest();

// Moves the Servo from startAngle to the endAngle
void moveSmooth(int startAngle, int endAngle);

// Flips servo pisition to the other side
void servoFlip(int angle);

#endif