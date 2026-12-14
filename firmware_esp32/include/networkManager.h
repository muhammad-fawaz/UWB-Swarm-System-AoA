#ifndef NETWORK_MANAGER_H
#define NETWORK_MANAGER_H

#include "esp_mac.h" // Native ESP32 MAC API
#include "config.h"


// Prints the ESP32's Bluetooth MAC Address
String getMACAddress();

// Gets unique ID for each forklift
String makeIDFromMacAddress();

#endif