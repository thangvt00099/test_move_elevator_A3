#include "Log.h"

#include <cstring>

#include "freertos/FreeRTOS.h"

namespace
{
    constexpr int LINES = 120;    // số dòng giữ lại cho web
    constexpr int LINE_LEN = 200; // byte mỗi dòng (UTF-8, dài hơn thì cắt)
    char g_lines[LINES][LINE_LEN];
    uint32_t g_next = 0; // số thứ tự dòng tiếp theo
    portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;
} // namespace

void logf(const char *fmt, ...)
{
    char line[LINE_LEN];
    int64_t ms = esp_timer_get_time() / 1000;
    int k = std::snprintf(line, sizeof(line), "[%02d:%02d.%d] ", int(ms / 60000 % 100), int(ms / 1000 % 60),
                          int(ms / 100 % 10));
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(line + k, sizeof(line) - k, fmt, ap);
    va_end(ap);
    std::printf("%s\n", line);

    portENTER_CRITICAL(&g_mux);
    std::memcpy(g_lines[g_next % LINES], line, sizeof(line));
    g_next++;
    portEXIT_CRITICAL(&g_mux);
}

namespace LogBuf
{
    uint32_t next()
    {
        portENTER_CRITICAL(&g_mux);
        uint32_t n = g_next;
        portEXIT_CRITICAL(&g_mux);
        return n;
    }

    uint32_t oldest()
    {
        uint32_t n = next();
        return n > LINES ? n - LINES : 0;
    }

    bool read(uint32_t seq, char *out, int n)
    {
        bool ok = false;
        portENTER_CRITICAL(&g_mux);
        if (seq < g_next && g_next - seq <= LINES)
        {
            std::strncpy(out, g_lines[seq % LINES], n - 1);
            out[n - 1] = 0;
            ok = true;
        }
        portEXIT_CRITICAL(&g_mux);
        return ok;
    }
} // namespace LogBuf
