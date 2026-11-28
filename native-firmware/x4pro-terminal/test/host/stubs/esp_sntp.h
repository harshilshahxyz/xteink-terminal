#pragma once
#include <sys/time.h>
inline void sntp_set_time_sync_notification_cb(void (*)(struct timeval*)) {}
inline void configTime(long, int, const char*, const char*) {}
