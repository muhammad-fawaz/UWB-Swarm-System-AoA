#ifndef IMU_MANAGER_H
#define IMU_MANAGER_H

#include "config.h"
#include <Adafruit_BNO08x.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BNO055.h>

// Default I2C address is 0x4A (or 0x4B if DI/ADR pin is pulled high)
constexpr uint8_t BNO085_I2C_ADDR = 0x4A;
constexpr uint8_t BNO055_I2C_ADDR = 0x28;

enum class ActiveImu {
    NONE,
    BNO085,
    BNO055
};

extern Adafruit_BNO08x bno08x;
extern Adafruit_BNO055 bno055;

// Initializes the BNO085 IMU
void initializeBno085();

// Initializes the BNO055 IMU
void initializeBno055();

// Returns forklift heading x10, divide by 10 later to get actual reading (this is done for accuracy)
uint16_t getHeading();

#endif
