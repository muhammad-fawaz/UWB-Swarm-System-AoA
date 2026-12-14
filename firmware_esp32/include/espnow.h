#ifndef ESP_NOW_H
#define ESP_NOW_H

#include "config.h"
#include "networkManager.h"
#include <WiFi.h>
#include <esp_now.h>

// void onDataSent(const uint8_t *mac_addr, esp_now_send_status_t status); // Depreciated format

// Optional callback to verify packet delivery status
void onDataSent(const wifi_tx_info_t *tx_info, esp_now_send_status_t status);

// Initializes ESP-Now Protocol
bool initializeEspNow();

bool sendEspNowPacket(uint16_t distance_cm, uint16_t heading_deg);

#endif