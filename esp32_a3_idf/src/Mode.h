#pragma once
// Chế độ "Chỉ thang": robot do ESP32 neofleet điều khiển, ESP32 này chỉ điều khiển thang.
// Khi bật, ESP32 KHÔNG gọi API robot nào (không đăng nhập) → không đá phiên của neofleet / web Allytool.
// Lệnh thang (goithang, nhathang, open, close, hold, release, ping, clear, stop) vẫn chạy bình thường.
// Lưu trong NVS, bật / tắt ở mục Cấu hình trên web. Mặc định: LIFT_ONLY_DEFAULT trong config.h.
namespace Mode
{
    void begin(); // đọc NVS (gọi sau nvs_flash_init)
    bool liftOnly();
    bool setLiftOnly(bool on); // lưu NVS, false nếu không ghi được
    // true + ghi log nếu đang Chỉ thang (dùng chặn lệnh robot)
    bool blockRobot();
} // namespace Mode
