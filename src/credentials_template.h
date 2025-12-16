#ifndef CREDENTIALS_H
#define CREDENTIALS_H

#include <stdint.h>

/**********************************************************************
 * 1. Rename this template to "credentials.h"
 * 2. Fill in your LoRaWAN credentials
 * 3. DO NOT COMMIT THIS CREDENTIALS FILE TO YOUR GIT REPOSITORY !!!
 **********************************************************************/

 // Device EUI (8 bytes)
constexpr uint8_t DEV_EUI[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

// Join EUI (8 bytes)
constexpr uint8_t JOIN_EUI[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

// Application Key (AppKey, LoRaWAN L2 1.0.4) or Network Key (NwkKey, LoRaWAN 1.1) (16 bytes)
constexpr uint8_t NWK_KEY[16] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

#endif // CREDENTIALS_H