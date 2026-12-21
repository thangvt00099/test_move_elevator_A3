#pragma once
// Gọi thang máy qua LoRa RA-02 (SX1278) theo giao thức module A v3
// (tài liệu "1.6 Robot A3 – Module gọi thang máy").
#include <cstdint>

enum class LiftResult
{
    OK,
    REJECTED,
    TIMEOUT,
    NO_RADIO,
    BUSY
};

// Tham số đặc biệt trong byte 7 của bản tin yêu cầu
constexpr int8_t LIFT_CMD_CLOSE = -128; // 0x80 đóng cửa
constexpr int8_t LIFT_CMD_OPEN = -127;  // 0x81 mở cửa
constexpr int8_t LIFT_CMD_PING = -126;  // 0x82 ping
constexpr int8_t LIFT_CMD_CLEAR = -125; // 0x83 xoá lệnh gọi

enum LiftMotion : uint8_t
{
    MOTION_STOPPED = 0,
    MOTION_UP = 1,
    MOTION_DOWN = 2
};
enum LiftDoor : uint8_t
{
    DOOR_CLOSED = 0,
    DOOR_MOVING = 1,
    DOOR_OPENED = 2
};

struct LiftStatus
{
    bool valid = false; // đã từng nhận gói trạng thái
    int8_t floor = 0;
    uint8_t motion = 0;
    uint8_t door = 0;
    int64_t status_ms = 0; // lần cuối nhận gói trạng thái
    int64_t heard_ms = 0;  // lần cuối nhận bất kỳ gói nào của thang này
    int rssi = 0;
};

struct LiftError
{
    char code[12]; // vd "AE3-06"
    int64_t at_ms;
};

namespace Lift
{
    bool begin(); // khởi tạo SPI + SX1278 + task
    bool radioOk();
    uint16_t robotId();

    // Gửi 1 lệnh, chờ kết quả (gửi lại tối đa 3 lần cùng sid, tổng ~9 s). Gọi từ task khác, không gọi trong ISR.
    LiftResult command(int8_t param);
    const char *resultText(LiftResult r);
    const char *paramText(int8_t param, char *buf, int n);

    LiftStatus status();
    bool alive();           // nghe thấy thang trong LIFT_LOST_S giây gần đây
    void holdDoor(bool on); // giữ cửa: tự gửi lệnh mở cửa mỗi DOOR_HOLD_PERIOD_S giây
    bool holdingDoor();

    // Lấy các lỗi/cảnh báo thang gửi sau thời điểm since_ms (mới nhất trước). Trả số lỗi.
    int errorsSince(int64_t since_ms, LiftError *out, int max);
    const char *errorText(const char *code);
    const char *motionText(uint8_t m);
    const char *doorText(uint8_t d);
    void printStatus();
} // namespace Lift
