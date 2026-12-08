#include "serialComms.h"

HardwareSerial Serial_1(1);
HardwareSerial Serial_2(2);

void initializeSerialLines() {
    Serial_1.begin(115200, SERIAL_8N1, RX_PIN_1, TX_PIN_1);
    Serial_2.begin(115200, SERIAL_8N1, RX_PIN_2, TX_PIN_2);

    Serial_1.setTimeout(10);
    Serial_2.setTimeout(10);
}

String getSerialData(Stream &port) {

    if (port.available() > 0) {
        String received_str = port.readStringUntil('\n');
        received_str.trim();
        return received_str;

        // Echo back
        port.printf("ACK: %s\n", received_str.c_str());
    }
    return "";
}

void sendSerialData(Stream &port, String data) {
    port.print(data);
}