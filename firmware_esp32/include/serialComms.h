#ifndef SERIAL_COMMS_H
#define SERIAL_COMMS_H

#include "config.h"

// Initializes the UART serial lines
void initializeSerialLines();

// Gets data string via from the selected port via serial
String getSerialData(Stream &port);

// Send data packet to the selected port via serial
void sendSerialData(Stream &port, String data);

#endif