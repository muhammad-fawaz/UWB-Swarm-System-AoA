#include <Arduino.h>
#include <ESP32Servo.h>

Servo myServo;

const int SERVO_PIN = 13;
const int PAUSE_MS  = 3000;
const int STEP_DELAY = 0;

void moveSmooth(int startAngle, int endAngle) {
  if (startAngle < endAngle) {
    for (int pos = startAngle; pos <= endAngle; pos++) {
      myServo.write(pos);
      delay(STEP_DELAY);
    }
  } else {
    for (int pos = startAngle; pos >= endAngle; pos--) {
      myServo.write(pos);
      delay(STEP_DELAY);
    }
  }
}

void setup() {
  // 500us to 2400us pulse range gives full 0-180 degree travel on an SG90
  myServo.attach(SERVO_PIN, 500, 2400);
  
  myServo.write(0);
  delay(PAUSE_MS);
}

void loop() {
  moveSmooth(0, 90);
  delay(PAUSE_MS);

  moveSmooth(90, 180);
  delay(PAUSE_MS);

  moveSmooth(180, 90);
  delay(PAUSE_MS);

  moveSmooth(90, 0);
  delay(PAUSE_MS);
}