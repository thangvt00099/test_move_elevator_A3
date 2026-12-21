#pragma once
// Web điều khiển mini: http://192.168.4.1 khi bắt WiFi phát của ESP32 (WEB_AP_SSID trong config.h).
// Nút bấm gửi đúng lệnh như gõ Serial; trang hiện trạng thái thang/chuyến và log.
namespace Web
{
    bool begin();
}
