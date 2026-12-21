#pragma once
// Mạng tới robot: Ethernet DP83848 (RMII) hoặc WiFi phát của robot (thử trên bàn).
namespace Net
{
    bool start();                // khởi tạo, không chờ có IP
    bool waitUp(int timeout_ms); // chờ có IP
    bool isUp();
    const char *ip();       // IP của ESP32 ("" khi chưa có)
    const char *linkName(); // "Ethernet" / "WiFi"
}
