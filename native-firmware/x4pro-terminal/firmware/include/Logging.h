#pragma once
// The FreeInk SDK libraries log through the host firmware's Logging.h.
// Errors go to the serial monitor; info lines are dropped to keep it quiet.
#include <Arduino.h>
#define LOG_ERR(tag, fmt, ...) Serial.printf("[%s] " fmt "\n", tag, ##__VA_ARGS__)
#define LOG_WRN(tag, fmt, ...) Serial.printf("[%s] " fmt "\n", tag, ##__VA_ARGS__)
#define LOG_INF(tag, fmt, ...) ((void)0)
#define LOG_DBG(tag, fmt, ...) ((void)0)
