#pragma once
#include <cstdarg>
#include <cstdio>
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Log ra Serial kèm thời gian từ lúc khởi động (mm:ss.s)
inline void logf(const char *fmt, ...)
{
    int64_t ms = esp_timer_get_time() / 1000;
    std::printf("[%02d:%02d.%d] ", int(ms / 60000 % 100), int(ms / 1000 % 60), int(ms / 100 % 10));
    va_list ap;
    va_start(ap, fmt);
    std::vprintf(fmt, ap);
    va_end(ap);
    std::printf("\n");
}

inline int64_t nowMs() { return esp_timer_get_time() / 1000; }
inline void sleepMs(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms ? ms : 1)); }
