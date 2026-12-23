#pragma once
#include <cstdint>
// Chuyến đi thang máy: tầng src → tầng dst (chỉ số trong FLOORS[] của config.h).
// Chạy trong task riêng; Console chỉ ra lệnh start/stop.
struct Script;

struct ScriptState
{
    bool active;  // đang chạy kịch bản
    bool ran;     // đã từng chạy kịch bản (từ lúc khởi động)
    char name[32];
    int block;    // khối đang chạy (0..count-1), = count khi xong, -1 chưa bắt đầu
    int count;
    bool waiting; // đang chờ "Tiếp tục"
    int failed;   // khối lỗi, -1 = không
};

namespace Trip
{
    void begin();
    bool start(int src, int dst); // false nếu đang chạy chuyến khác / cấu hình thiếu
    void stop();                  // yêu cầu dừng: robot quit, giữ cửa nếu robot có thể đang ở cửa
    bool active();
    uint32_t jobSeq(); // số thứ tự việc gần nhất (tăng khi bắt đầu việc mới)
    bool lastOk();     // việc gần nhất xong (true) hay lỗi / bị dừng (false)
    const char *step();        // bước hiện tại (để in trạng thái)
    void setRobotLog(bool on); // in log robot khi không chạy chuyến
    void checkFloors(); // tra mapId/planId theo tên trong config.h, in kết quả
    // Việc thủ công (chạy trong task Trip, gõ 'stop' để dừng)
    bool switchMapByName(const char *map_name);  // đổi bản đồ + chờ robot tự định vị
    bool runPlanByName(const char *plan_name);   // chạy plan trên bản đồ hiện tại, chặn về sạc
    bool locate(bool use_cfg, float x, float y, float yaw_deg); // use_cfg: vị trí cabin trong config.h
    // Thử thang từng bước (chỉ LoRa, không gửi lệnh cho robot)
    bool liftCall(int floor); // ping → gọi tầng → chờ thang tới, mở cửa → giữ cửa
    bool liftFree();          // thôi giữ cửa → đóng cửa
    // Lộ trình đầy đủ trong ROUTES[] (config.h): plan_before → chuyến thang → plan_after
    bool route(const char *name);
    void listRoutes();
    // Kịch bản ghép khối (Scripts.h)
    bool runScript(const Script &s, bool step); // step = dừng sau mỗi khối chờ "Tiếp tục"
    bool runScriptByName(const char *name, bool step);
    void scriptContinue();
    ScriptState scriptState();
}
