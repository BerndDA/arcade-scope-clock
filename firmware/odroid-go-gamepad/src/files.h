// The pad as the clock's file server: what is on its SD card, over HTTP in the home network, only when the clock asks
#pragma once
#include <NimBLEDevice.h>

void filesService(NimBLEService *svc);       // its characteristic, before the service starts
bool filesOn();                              // the Wi-Fi is on
