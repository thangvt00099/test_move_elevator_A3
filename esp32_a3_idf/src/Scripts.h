#pragma once
// Kịch bản ghép khối (trang web /blocks): mỗi kịch bản = danh sách khối chạy lần lượt.
// Lưu trong NVS dạng JSON: {"scripts":[{"name":"12A_A10","blocks":[{"t":"plan","a":"EL_WAIT"},{"t":"call","n":13},…]}]}
// Khối plan dọn: {"t":"plan","a":"DON_SANH","m":"Sanh A10","mode":3,"pw":1,"to":1800} (thiếu mode = chỉ đi)
#include <ArduinoJson.h>

#include <cstddef>
#include <cstdint>

enum BlockType : uint8_t
{
    B_PLAN,      // chạy plan a trên bản đồ m ("" = bản đồ hiện tại), chặn về sạc
    B_CHARGE,    // về sạc
    B_QUIT,      // dừng nhiệm vụ robot
    B_SWITCH,    // đổi bản đồ a
    B_LOC_CABIN, // định vị tại vị trí cabin trong config.h
    B_LOC_XY,    // định vị tại x, y, yaw
    B_PING,      // ping thang
    B_CALL,      // gọi thang tới tầng n, chờ mở cửa, giữ cửa
    B_FREE,      // thôi giữ cửa + đóng cửa
    B_HOLD,      // giữ cửa
    B_RELEASE,   // thôi giữ cửa
    B_OPEN,      // mở cửa (1 lệnh)
    B_CLOSE,     // đóng cửa (1 lệnh)
    B_WAIT,      // chờ n giây
    B_PAUSE,     // dừng chờ người bấm "Tiếp tục"
    B_LOG,       // ghi log a
};

struct Block
{
    BlockType t;
    int n;
    float x, y, yaw;
    char a[48];
    char m[48]; // B_PLAN: bản đồ chứa plan ("" = không ghi)
    // B_PLAN: chế độ chạy. mode = taskMode robot (1 chỉ đi, 2 hút bụi, 3 lau sàn, 4 đẩy bụi, 5 lau + hút),
    // power = cường độ (1 tiêu chuẩn, 2 mạnh), to = thời gian tối đa (giây, 0 = mặc định PLAN_TIMEOUT_S)
    uint8_t mode, power;
    uint16_t to;
};

constexpr int SCRIPT_MAX_BLOCKS = 64;
constexpr int SCRIPT_MAX_COUNT = 8;
constexpr int SCRIPT_STORE_MAX = 8000; // byte JSON tối đa lưu trong NVS

struct Script
{
    char name[32];
    int count;
    Block b[SCRIPT_MAX_BLOCKS];
};

namespace Scripts
{
    // JSON đã lưu (hoặc {"scripts":[]}) vào out. Trả độ dài.
    int load(char *out, size_t n);
    // Kiểm tra + lưu JSON. false và err nếu sai.
    bool save(const char *json, size_t len, char *err, size_t en);
    // Phân tích mảng khối JSON
    bool parse(JsonArrayConst blocks, Script &s, char *err, size_t en);
    // Tìm kịch bản đã lưu theo tên
    bool find(const char *name, Script &s, char *err, size_t en);
    // In tên các kịch bản đã lưu ra log
    void list();
    // Mô tả 1 khối (cho log)
    void describe(const Block &b, char *out, size_t n);
} // namespace Scripts
