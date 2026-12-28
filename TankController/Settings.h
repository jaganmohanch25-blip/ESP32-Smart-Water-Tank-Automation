#pragma once
// Keep private values in a local Secrets.h, never in this file.
#if __has_include("Secrets.h")
#include "Secrets.h"
#else
constexpr char SSID[]="", WIFI_PASS[]="", HOST[]="", USER[]="", PASS[]="", CA[]="";
#endif
constexpr bool DRIVE_RELAY=false; // bench simulation by default
constexpr bool INVERT_TOP=true;
constexpr char PUB[]="esp32/pub", SUB[]="esp32/sub";
