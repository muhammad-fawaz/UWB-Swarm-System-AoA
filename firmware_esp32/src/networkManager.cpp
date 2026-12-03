#include "networkManager.h"

void getMACAddress() {
    uint8_t mac[6];
    // Reads base station MAC address directly from eFuse hardware
    esp_read_mac(mac, ESP_MAC_WIFI_STA); 

    char macStr[18];
    snprintf(macStr, sizeof(macStr), "%02X:%02X:%02X:%02X:%02X:%02X", 
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
             
    Serial.print("ESP32 MAC Address: ");
    Serial.println(macStr);
}