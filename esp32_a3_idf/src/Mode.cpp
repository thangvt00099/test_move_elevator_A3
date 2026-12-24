#include "Mode.h"

#include "config.h"
#include "Log.h"
#include "nvs.h"

namespace
{
    constexpr const char *NS = "a3";
    constexpr const char *KEY = "liftonly";
    volatile bool g_lift_only = LIFT_ONLY_DEFAULT;
} // namespace

namespace Mode
{
    void begin()
    {
        nvs_handle_t h;
        uint8_t v;
        if (nvs_open(NS, NVS_READONLY, &h) == ESP_OK)
        {
            if (nvs_get_u8(h, KEY, &v) == ESP_OK)
                g_lift_only = v != 0;
            nvs_close(h);
        }
        if (g_lift_only)
            logf("Chế độ CHỈ THANG: robot do neofleet điều khiển, ESP32 này không gọi API robot");
    }

    bool liftOnly() { return g_lift_only; }

    bool setLiftOnly(bool on)
    {
        nvs_handle_t h;
        if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK)
            return false;
        esp_err_t e = nvs_set_u8(h, KEY, on ? 1 : 0);
        if (e == ESP_OK)
            e = nvs_commit(h);
        nvs_close(h);
        if (e != ESP_OK)
            return false;
        g_lift_only = on;
        logf(on ? "✔ Bật chế độ CHỈ THANG – ESP32 thôi gọi robot (neofleet điều khiển robot)"
                : "✔ Tắt chế độ Chỉ thang – ESP32 điều khiển cả robot (sẽ đăng nhập robot khi cần)");
        return true;
    }

    bool blockRobot()
    {
        if (!g_lift_only)
            return false;
        logf("Chế độ CHỈ THANG: ESP32 không điều khiển robot – tắt ở mục Cấu hình nếu muốn ESP32 tự chạy robot");
        return true;
    }
} // namespace Mode
