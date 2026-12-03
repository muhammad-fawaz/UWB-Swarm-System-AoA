#include "serialComms.h"

HardwareSerial Serial_1(1);
HardwareSerial Serial_2(2);

void initializeSerialLines() {
    Serial_1.begin(115200, SERIAL_8N1, RX_PIN_1, TX_PIN_1);
    Serial_2.begin(115200, SERIAL_8N1, RX_PIN_2, TX_PIN_2);

    Serial_1.setTimeout(10);
    Serial_2.setTimeout(10);
}

String getSerialData() {

    if (Serial.available() > 0) {
        String received_str = Serial.readStringUntil('\n');
        received_str.trim();
        return received_str;

        // Echo back to Pi 3
        // Serial.printf("ACK: %s\n", received_str.c_str());
    }
    return "";
}

void sendSerialData(Packet data) {
    
    Serial.print(data.uwb_module_id);
    Serial.print(",");
    Serial.print(data.distance_cm);
    Serial.print(",");
    Serial.println(data.heading_deg / 10.0f);
}