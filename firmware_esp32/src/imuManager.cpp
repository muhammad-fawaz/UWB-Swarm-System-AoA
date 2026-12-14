#include "imuManager.h"
#include <math.h>

// Reset pin set to -1 (not used over I2C)
Adafruit_BNO08x bno08x(-1);
Adafruit_BNO055 bno055(55, BNO055_I2C_ADDR);

static sh2_SensorValue_t sensorValue;

static ActiveImu currentImu = ActiveImu::NONE;


void setReports() {
    // Use SH2_GAME_ROTATION_VECTOR to avoid magnetic interference from metal/motors,
    // or switch to SH2_ROTATION_VECTOR if you need true magnetic north.
    if (!bno08x.enableReport(SH2_GAME_ROTATION_VECTOR, 10000)) { // 10,000 us = 100 Hz
        Serial.println("Could not enable rotation vector report");
    }
}


// Initializes BNO085
void initializeBno085() {
    while (!bno08x.begin_I2C(BNO085_I2C_ADDR, &Wire)) {
        Serial.println("No BNO085 Detected... Retrying.");
        delay(1000);
    }
    Serial.println("BNO085 Initialized!");
    setReports();
    currentImu = ActiveImu::BNO085;
}


// Initialize BNO055
void initializeBno055() {
    while (!bno055.begin()) {
        Serial.println("No BNO055 Detected... Retrying.");
        delay(1000);
    }
    Serial.println("BNO055 Initialized!");
    bno055.setExtCrystalUse(true);
    currentImu = ActiveImu::BNO055;
}


// getHeading function for BNO055
static uint16_t getHeadingBno085() {
    static uint16_t lastHeading = 0;

    if (bno08x.wasReset()) {
        Serial.println("BNO085 was reset, re-enabling reports...");
        setReports();
    }

    while (bno08x.getSensorEvent(&sensorValue)) {
        if (sensorValue.sensorId == SH2_GAME_ROTATION_VECTOR) {
            float qr = sensorValue.un.gameRotationVector.real;
            float qi = sensorValue.un.gameRotationVector.i;
            float qj = sensorValue.un.gameRotationVector.j;
            float qk = sensorValue.un.gameRotationVector.k;

            float siny_cosp = 2.0f * (qr * qk + qi * qj);
            float cosy_cosp = 1.0f - 2.0f * (qj * qj + qk * qk);
            float yawRad = atan2f(siny_cosp, cosy_cosp);

            float yawDeg = yawRad * (180.0f / M_PI);
            if (yawDeg < 0.0f) {
                yawDeg += 360.0f;
            }

            lastHeading = (uint16_t)(yawDeg * 10.0f);
        }
    }

    return lastHeading;
}


// getHeading function for BNO055
static uint16_t getHeadingBno055() {
    sensors_event_t orientationData;
    bno055.getEvent(&orientationData, Adafruit_BNO055::VECTOR_EULER);
    return (uint16_t)(orientationData.orientation.x * 10.0f);
}


// Returns ths heading of the forklift relative to the Earth
// Checks which IMU is connected and uses it's defined function to get the heading automatically
uint16_t getHeading() {
    if (currentImu == ActiveImu::BNO085) {
        return getHeadingBno085();
    }
    if (currentImu == ActiveImu::BNO055) {
        return getHeadingBno055();
    }
    return 0;
}