#pragma once
// =====================================================================
//  CẤU HÌNH – sửa ở đây rồi nạp lại firmware
//  Board: Robot_H2_Camera_AI_V2.0 (ESP32-WROOM + LoRa RA-02 + Ethernet DP83848)
// =====================================================================
#include <cstdint>

#include "secrets.h" // WIFI_SSID, WIFI_PASS, ROBOT_PASSWORD (mẫu: secrets.example.h)

// ---------------- WiFi phát của ESP32 + web điều khiển ----------------
// Laptop/điện thoại bắt WiFi WEB_AP_SSID rồi mở http://192.168.4.1 để gọi lệnh (robot vẫn điều khiển qua Ethernet).
// 0 = tắt WiFi phát. Lưu ý: board lắp R1 (ESP32 phát xung Ethernet ra IO17) – bật WiFi có thể làm Ethernet
// chập chờn (errata ESP32): nếu thấy "Ethernet: mất link" lặp lại thì báo lại / đặt 0.
#define WEB_AP_ENABLE 1
#define WEB_AP_SSID "A3-ESP32"
#ifndef WEB_AP_PASS
#define WEB_AP_PASS "a3robot2026" // ít nhất 8 ký tự; muốn đổi thì #define WEB_AP_PASS trong secrets.h
#endif
#define WEB_AP_CHANNEL 6 // khi ESP32 cũng bắt WiFi robot (WEB_STA_ENABLE), kênh tự theo WiFi robot

// ---------------- ESP32 bắt WiFi phát của robot (web điều khiển chung mạng với robot) ----------------
// 1 = khi điều khiển robot qua Ethernet, ESP32 vẫn kết nối thêm WiFi phát của robot (WIFI_SSID / WIFI_PASS
// trong secrets.h). Laptop bắt WiFi robot là mở được cả web của hãng lẫn web ESP32 (IP xem trong log Serial
// "Web điều khiển trên WiFi robot: http://…" hoặc ở sidebar web). Robot vẫn được điều khiển qua Ethernet.
// WiFi robot phải là 2.4 GHz (ESP32 không bắt được 5 GHz).
#define WEB_STA_ENABLE 1
// "" = robot tự cấp IP (có thể đổi sau mỗi lần khởi động). Muốn địa chỉ cố định thì điền IP cùng dải WiFi robot,
// ngoài dải robot tự cấp, vd "10.42.0.5" (WEB_STA_GW = IP robot trên WiFi đó, vd "10.42.0.1").
#define WEB_STA_IP ""
#define WEB_STA_MASK "255.255.255.0"
#define WEB_STA_GW ""

// ---------------- Đường mạng tới robot ----------------
// 1 = Ethernet (cổng RJ45 trên module, dùng khi lắp trên robot)
// 0 = WiFi phát của robot (để thử trên bàn khi chưa cắm Ethernet)
#define ROBOT_LINK_ETHERNET 1

// WiFi phát của robot (chỉ dùng khi ROBOT_LINK_ETHERNET = 0): WIFI_SSID, WIFI_PASS trong secrets.h

// Ethernet: 1 = xin IP tự động (DHCP), 0 = IP tĩnh bên dưới
#define ETH_USE_DHCP 0
#define ETH_STATIC_IP "192.168.1.50"
#define ETH_STATIC_MASK "255.255.255.0"
#define ETH_STATIC_GW "192.168.1.1"

// Nguồn xung 50 MHz cho Ethernet (xem tài liệu module, mục "Chân Ethernet"):
// 1 = bộ dao động OSC1 (board lắp R2) → xung vào IO0, IO2 bật bộ dao động
// 0 = ESP32 tự phát trên IO17 (board lắp R1) – KHÔNG ổn định khi bật WiFi cùng lúc (errata ESP32)
#define ETH_CLOCK_FROM_OSC 0
// Mức IO2 để BẬT bộ dao động (chỉ dùng khi ETH_CLOCK_FROM_OSC = 1). Thử 1 trước, không được thì 0.
#define ETH_OSC_EN_LEVEL 1
// 21/12/2026: board chạy với ETH_CLOCK_FROM_OSC 0 (ESP32 phát xung IO17, board lắp R1).
//             ETH_CLOCK_FROM_OSC 1 → "emac reset timeout". Bật WiFi cùng lúc có thể làm Ethernet chập chờn (errata).
#define ETH_PHY_ADDR -1 // -1 = tự dò địa chỉ PHY DP83848

// ---------------- Ai điều khiển robot ----------------
// Chế độ Chỉ thang mặc định (đổi được trên web, mục Cấu hình): 1 = robot do ESP32 neofleet điều khiển,
// ESP32 này chỉ điều khiển thang và KHÔNG đăng nhập robot (tránh đá phiên).
#define LIFT_ONLY_DEFAULT 0

// ---------------- API robot ----------------
#define ROBOT_HOST "192.168.1.102" // IP robot trên cổng LAN (WiFi robot: "10.42.0.1")
#define ROBOT_PORT 29876
// Robot chỉ có 1 tài khoản và chỉ giữ 1 phiên: đăng nhập ở đâu thì nơi kia bị đăng xuất (mã 505).
// ESP32 chỉ đăng nhập lại khi cần (lệnh, chuyến); lúc rảnh thì nhường phiên cho web.
// KHÔNG đăng nhập web trong lúc robot đang chạy chuyến thang máy.
#define ROBOT_ACCOUNT "admin"

#define ROBOT_POLL_MS 300       // chu kỳ đọc log robot khi đang chạy chuyến
#define ROBOT_HTTP_TIMEOUT 8000 // ms cho mỗi request
#define NET_RETRY_SECONDS 60    // lỗi mạng → thử lại tối đa N giây (khi đang chạy chuyến / lộ trình)
#define QUICK_RETRY_SECONDS 6   // lệnh lẻ từ web / Serial: robot không trả lời thì bỏ sớm, không làm dồn lệnh
#define TOKEN_REFRESH_MIN 20    // chủ động đăng nhập lại sau N phút (0 = tắt)
#define TASK_MODE 1             // 1 = Walk (chỉ di chuyển)
#define CLEAN_INTENSITY 1

#define PLAN_TIMEOUT_S 300     // tối đa cho mỗi plan
#define RUNNING_IDLE_CONFIRM 2 // số lần liên tiếp đọc "không chạy" mới coi là dừng
// Plan chỉ đi (TASK_MODE): xong mà robot cách điểm cuối quá PLAN_END_TOL_M → chạy lại plan, tối đa PLAN_END_RETRIES lần
#define PLAN_END_TOL_M 0.5f
#define PLAN_END_RETRIES 2
#define ROBOT_WS_PORT 29997 // WebSocket robot (vị trí ROBOT_GESTURE, không cần đăng nhập)
#define CANCEL_RETURN_TIMEOUT_S 20
#define SWITCH_MAP_TIMEOUT_S 15
#define LOCALIZE_TIMEOUT_S 45

#define CANCEL_RETURN_GRACE_MS 2000 // xong plan mà N ms chưa thấy robot lên lộ trình về sạc → coi như không về
#define SETTLE_BEFORE_LOCALIZE_S 1  // trước: 3
#define AFTER_LOCALIZE_WAIT_S 2     // trước: 5

// ---------------- LoRa / thang máy ----------------
#define LIFT_ID 1       // lift_id của module A trong cabin – HỎI LẠI bên thang máy
#define LORA_ROBOT_ID 0 // 0 = lấy 2 byte cuối MAC (giống firmware caller), hoặc điền vd 0x4008

#define LIFT_ARRIVE_TIMEOUT_S 180 // chờ thang tới tầng và mở cửa (gồm cả các lần gọi lại)
#define LIFT_RECALL_S 30          // thang đã nhận lệnh mà quá N giây chưa mở cửa ở tầng gọi → gọi lại
#define LIFT_CALL_RETRY_S 5       // thang không nhận lệnh / báo lỗi → N giây sau gọi lại
#define LIFT_LOST_S 10            // không nghe gói nào của thang quá N giây → coi là mất tín hiệu
#define DOOR_HOLD_PERIOD_S 5      // đang giữ cửa: cứ N giây gửi lại lệnh mở cửa
#define LIFT_CLOSE_AFTER_CALL 1  // 1 = gửi lệnh đóng cửa ngay sau khi thang nhận lệnh gọi tầng đích

// ---------------- Chân GPIO (theo tài liệu "1.6 Robot A3") ----------------
#define PIN_LORA_NSS 14
#define PIN_LORA_SCK 15
#define PIN_LORA_MOSI 16
#define PIN_LORA_MISO 4
#define PIN_LORA_DIO0 23
#define PIN_LED_RX 13 // L5: nháy khi nhận gói LoRa
#define PIN_LED_TX 12 // L6: sáng khi chờ phản hồi, nháy khi phát

#define PIN_ETH_MDC 5
#define PIN_ETH_MDIO 18
#define PIN_ETH_EN_OSC 2   // bật bộ dao động 50 MHz (R2)
#define PIN_ETH_CLK_IN 0   // xung 50 MHz vào (R2) – chung với nút BOOT
#define PIN_ETH_CLK_OUT 17 // ESP32 tự phát xung (R1)

// ---------------- Bản đồ / tầng ----------------
// MẶC ĐỊNH: sửa nhanh trên web (mục Cấu hình) – lưu trong bộ nhớ ESP32, KHÔNG cần nạp lại code.
// Bảng dưới chỉ dùng khi chưa lưu cấu hình trên web, hoặc khi bấm "Về mặc định".
// Mỗi tầng robot đi tới = 1 bản đồ trên robot. Ghi TÊN đúng như trên web robot (phân biệt hoa/thường);
// firmware tự tra mapId / planId từ robot trước mỗi chuyến (lệnh 'floors' để kiểm tra).
//  name       : tên bản đồ trên robot
//  lift_floor : số tầng gửi cho thang qua LoRa. FLOOR_UNSET = chưa điền → không chạy chuyến được.
//  plan_in    : tên plan đi từ cửa thang VÀO cabin trên bản đồ này
//  plan_out   : tên plan đi từ cabin RA ngoài trên bản đồ này
//  plan_turn  : tên plan chạy NGAY SAU plan_in (vẫn giữ cửa) để robot quay MẶT RA CỬA thang. "" = không xoay
//  x, y, yaw  : vị trí robot trong cabin lúc định vị sau khi đổi sang bản đồ này, yaw tính bằng độ.
//               Hướng phải đúng hướng thật của robot lúc đó: đã chạy plan_turn ở tầng đi → MẶT RA CỬA.
//               Gợi ý: = điểm cuối plan_turn của chính bản đồ này (robot đứng sau khi xoay, mặt ra cửa).
constexpr int FLOOR_UNSET = -128;

struct FloorCfg
{
    const char *name;
    int lift_floor;
    const char *plan_in;
    const char *plan_out;
    const char *plan_turn;
    float x, y, yaw_deg;
};

inline constexpr FloorCfg DEFAULT_FLOORS[] = {
    // Đọc từ robot 28/12/2026 (qua ESP32). Mỗi bản đồ đủ EL_IN, XOAY, EL_OUT (tên phân biệt hoa/thường).
    // x, y, yaw = robot trong cabin, MẶT RA CỬA = điểm cuối plan XOAY của chính bản đồ đó.
    //  12A    : EL_IN (3.39,0.02)→(-0.21,-0.02) | XOAY →(0.31,-0.03) | EL_OUT (0.32,-0.04)→(3.35,-0.01)
    //  Tang 14: EL_IN (3.68,0.69)→(-0.18,-0.04) | XOAY →(0.44,0.02)  | EL_OUT (0.40,0.04)→(3.31,0.62)
    // Tầng thang: 12A = tầng 13 (đã chạy thật), Tang 14 = 14 (CHƯA thử – kiểm tra số tầng bên thang).
    //  tên bản đồ  tầng  plan_in  plan_out  plan_turn   x       y       yaw°
    {"12A",         13,   "EL_IN", "EL_OUT", "XOAY",     0.31f, -0.03f,  -1.9f},
    {"Tang 14",     14,   "EL_IN", "EL_OUT", "XOAY",     0.44f,  0.02f,  11.1f},
};
inline constexpr int DEFAULT_FLOOR_COUNT = sizeof(DEFAULT_FLOORS) / sizeof(DEFAULT_FLOORS[0]);

// ---------------- Lộ trình (lệnh 'route <tên>', xem 'routes') ----------------
// 1 lộ trình = [plan_before trên bản đồ src] → chuyến thang src → dst → [plan_after trên bản đồ dst]
//  name        : tên gõ trong lệnh 'route' (không dấu cách)
//  src, dst    : chỉ số tầng trong FLOORS[] ở trên (0 = dòng đầu)
//  plan_before : plan trên bản đồ src, đưa robot từ chỗ đang đứng tới trước cửa thang.
//                "" = bỏ qua (robot phải đứng sẵn trước cửa thang)
//  plan_after  : plan trên bản đồ dst, chạy sau khi robot ra khỏi thang (vd: đi tới khu làm việc).
//                "" = bỏ qua (robot dừng ngay ngoài cửa thang)
// Robot phải đang ở bản đồ src khi bắt đầu.
struct RouteCfg
{
    const char *name;
    int src;
    const char *plan_before;
    int dst;
    const char *plan_after;
};

inline constexpr RouteCfg DEFAULT_ROUTES[] = {
    // Quy trình: [plan_before] → gọi thang → EL_IN → XOAY → thang chạy → đổi map, định vị → EL_OUT → nhả thang → [plan_after]
    // PLAN_WAIT (mỗi bản đồ) đưa robot tới trước cửa thang, điểm cuối ≈ điểm đầu EL_IN.
    {"12A_14",       0, "PLAN_WAIT", 1, "PLAN_1"}, // tới Tang 14 rồi chạy PLAN_1 (2.44,-0.57)→(2.95,-3.00)
    {"14_12A_P1",    1, "PLAN_WAIT", 0, "PLAN_1"}, // về 12A rồi chạy PLAN_1 (2.16,-5.01)→(2.26,-7.37)
    {"14_12A_P2",    1, "PLAN_WAIT", 0, "PLAN_2"}, // về 12A rồi chạy PLAN_2 (2.25,-1.80)→(2.26,-3.30)
};
inline constexpr int DEFAULT_ROUTE_COUNT = sizeof(DEFAULT_ROUTES) / sizeof(DEFAULT_ROUTES[0]);
