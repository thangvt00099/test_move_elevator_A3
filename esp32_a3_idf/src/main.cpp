// Firmware robot A3 – ESP32 điều khiển robot đi thang máy
//
//   ESP32 ──Ethernet (hoặc WiFi robot khi thử)──▶ API robot :29876
//   ESP32 ──LoRa 433 MHz──▶ module A trong cabin thang máy
//
// Luồng 1 chuyến (lệnh 'trip <src> <dst>' qua Serial): gọi thang tới tầng src → chờ cửa mở → robot chạy
// plan vào thang → chặn về sạc → thang chở tới tầng dst → đổi bản đồ + định vị → robot chạy plan ra
// → chặn về sạc → thả thang. Chi tiết: README.md.

#include "config.h"
#include "Console.h"
#include "Floors.h"
#include "Mode.h"
#include "Lift.h"
#include "Log.h"
#include "Net.h"
#include "RobotApi.h"
#include "Trip.h"
#include "Web.h"
#include "nvs_flash.h"
#include "esp_heap_caps.h"

static void logHeap(const char *when)
{
    logf("RAM trống %s: %u byte (khối lớn nhất %u)", when, unsigned(heap_caps_get_free_size(MALLOC_CAP_8BIT)),
         unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)));
}

extern "C" void app_main()
{
    logf("=== Robot A3 – ESP32 thang máy ===");
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        nvs_flash_erase();
        nvs_flash_init();
    }
    Floors::begin();
    Mode::begin();

    if (!Lift::begin())
        logf("⚠ LoRa không khởi động được – lệnh thang sẽ báo lỗi");
    if (!Net::start())
        logf("⚠ Không khởi động được %s", Net::linkName());
    Trip::begin();
    Console::begin();
    if (WEB_AP_ENABLE || WEB_STA_ENABLE)
        Web::begin();
    logHeap("sau khi khởi động");

    if (Mode::liftOnly())
    {
        logf("Sẵn sàng (chế độ CHỈ THANG). Gõ 'status' hoặc 'help'.");
        return;
    }
    logf("Chờ mạng %s tới robot %s…", Net::linkName(), ROBOT_HOST);
    while (!Net::waitUp(20000))
        logf("  Chưa có mạng – vẫn chờ (kiểm tra cáp / WiFi)");
    while (!robot.login())
    {
        logf("Thử đăng nhập lại sau 5 s…");
        sleepMs(5000);
    }
    robot.markOldMessages();
    logHeap("sau đăng nhập");
    logf("Kiểm tra bản đồ / plan trong cấu hình (%s):", Floors::fromStore() ? "đã lưu trên web" : "config.h");
    Trip::checkFloors();
    logf("Sẵn sàng. Gõ 'status' hoặc 'help'.");
}
