#ifndef SERIAL_COMMS_H
#define SERIAL_COMMS_H

#include "config.h"


// Initializes the serial lines
void initializeSerialLines();

// Gets data string via serial
String getSerialData();

// Send data packet to the RPI via UART
void sendSerialData(Packet data);

#endif