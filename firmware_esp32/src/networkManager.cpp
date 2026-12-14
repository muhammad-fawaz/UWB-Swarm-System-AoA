#include "networkManager.h"

// Gets the MAC Address of the ESP and prints it on serial
String getMACAddress() {
    uint8_t mac[6];
    // Reads base station MAC address directly from eFuse hardware
    esp_read_mac(mac, ESP_MAC_WIFI_STA); 

    char macStr[18];
    snprintf(macStr, sizeof(macStr), "%02X:%02X:%02X:%02X:%02X:%02X", 
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
             
    return String(macStr);
}


// We make a unique ID for each forklift by getting the 2nd half of it's MAC Address
String makeIDFromMacAddress() {

    String macAddr = getMACAddress();
    String id = macAddr.substring(9);

    return id;
}