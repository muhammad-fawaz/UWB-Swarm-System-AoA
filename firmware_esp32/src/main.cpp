#include "config.h"
#include "espnow.h"
#include "imuManager.h"
#include "serialComms.h"
#include "servoControl.h"

void setup() {
    Serial.begin(115200);
    Wire.begin(SDA_PIN, SCL_PIN);
    initializeEspNow();

    // initializeBno055();
}

void loop() {
    // Example: 450 cm distance, 182.5° heading (1825 tenths of a degree)
    sendEspNowPacket(450, 1825);
    delay(100);
}