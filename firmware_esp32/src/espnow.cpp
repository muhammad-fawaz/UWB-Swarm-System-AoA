#include "espnow.h"

static esp_now_peer_info_t peerInfo;
static char cachedForkliftID[9] = {0};


// void onDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {  // Depreciated format
//     if (status != ESP_NOW_SEND_SUCCESS) {
//         Serial.println("[ESP-NOW] Packet delivery failed");
//     }
// }


// Optional callback to verify packet delivery status
void onDataSent(const wifi_tx_info_t *tx_info, esp_now_send_status_t status) {
    if (status != ESP_NOW_SEND_SUCCESS) {
        Serial.println("[ESP-NOW] Packet delivery failed");
    }
}


// Initializes the ESP-NOW protocol with the callback function
bool initializeEspNow() {
    // Cache this forklift's ID once at startup
    String id = makeIDFromMacAddress();
    strncpy(cachedForkliftID, id.c_str(), sizeof(cachedForkliftID) - 1);
    cachedForkliftID[sizeof(cachedForkliftID) - 1] = '\0';

    // ESP-NOW requires Wi-Fi in Station mode
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();

    if (esp_now_init() != ESP_OK) {
        Serial.println("[ESP-NOW] Initialization failed");
        return false;
    }

    esp_now_register_send_cb(onDataSent);

    // Configure and add the target peer
    memset(&peerInfo, 0, sizeof(peerInfo));
    memcpy(peerInfo.peer_addr, RECEIVER_MAC, 6);
    peerInfo.channel = 0;  // 0 = use current Wi-Fi channel
    peerInfo.encrypt = false;

    if (esp_now_add_peer(&peerInfo) != ESP_OK) {
        Serial.println("[ESP-NOW] Failed to add peer");
        return false;
    }

    Serial.printf("[ESP-NOW] Initialized. Forklift ID: %s\n", cachedForkliftID);
    return true;
}


// Sends the packet data to other forklifts
bool sendEspNowPacket(uint16_t distance_cm, uint16_t heading_deg) {
    Packet pkt;
    memcpy(pkt.forklift_id, cachedForkliftID, sizeof(pkt.forklift_id));
    pkt.distance_cm  = distance_cm;
    pkt.heading_deg  = heading_deg;
    pkt.timestamp_ms = millis();

    esp_err_t result = esp_now_send(RECEIVER_MAC, (uint8_t *)&pkt, sizeof(Packet));
    return (result == ESP_OK);
}