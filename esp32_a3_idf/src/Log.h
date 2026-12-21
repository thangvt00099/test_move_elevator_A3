#pragma once
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Log ra Serial kèm thời gian từ lúc khởi động (mm:ss.s), đồng thời lưu vào bộ đệm vòng để web đọc.
void logf(const char *fmt, ...);

namespace LogBuf
{
    // Số thứ tự của dòng log tiếp theo sẽ ghi
    uint32_t next();
    // Đọc dòng số `seq` vào out. false nếu dòng đó chưa có hoặc đã bị ghi đè (cũ quá).
    bool read(uint32_t seq, char *out, int n);
    // Số thứ tự dòng cũ nhất còn trong bộ đệm
    uint32_t oldest();
} // namespace LogBuf

inline int64_t nowMs() { return esp_timer_get_time() / 1000; }
inline void sleepMs(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms ? ms : 1)); }
