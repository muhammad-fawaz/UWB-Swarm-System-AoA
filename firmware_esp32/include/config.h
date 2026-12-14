#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// Servo
const int SERVO_PIN = 13;
const int PAUSE_MS  = 3000;
const int STEP_DELAY = 0;

// IMU
constexpr int SDA_PIN = 4;
constexpr int SCL_PIN = 5;

// Anchor 1
constexpr int TX_PIN_1 = 1;
constexpr int RX_PIN_1 = 2;

// Anchor 2
constexpr int TX_PIN_2 = 17;
constexpr int RX_PIN_2 = 18;

extern HardwareSerial Serial_1;
extern HardwareSerial Serial_2;

const uint8_t RECEIVER_MAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}; // FF:FF:FF:FF:FF:FF = Broadcast

typedef struct Packet {
    char forklift_id[9];        // MAC Address of the ESP distinguishing different forklifts
    uint16_t distance_cm;       // Measured distance in centimeters (0 - 15,000 cm)
    uint16_t heading_deg;       // Heading in tenths of a degree (0 to 3599 -> 0.0° to 359.9°)
    uint32_t timestamp_ms;      // ESP32 uptime in milliseconds
} Packet;

#endif