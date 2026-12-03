#include "config.h"
#include "servoControl.h"


void setup() {
  // 500us to 2400us pulse range gives full 0-180 degree travel on an SG90
  myServo.attach(SERVO_PIN, 500, 2400);
  
  myServo.write(0);
  delay(PAUSE_MS);
}

void loop() {
  servoTest();
}