#include "servoControl.h"

Servo myServo;


void servoInitPos() {
    myServo.attach(SERVO_PIN);
    myServo.write(0);
}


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


void servoFlip(int angle) {
    moveSmooth(angle, 180 - angle);
}


void servoTest() {
    moveSmooth(0, 90);
    delay(PAUSE_MS);

    moveSmooth(90, 180);
    delay(PAUSE_MS);

    moveSmooth(180, 90);
    delay(PAUSE_MS);

    moveSmooth(90, 0);
    delay(PAUSE_MS);
}