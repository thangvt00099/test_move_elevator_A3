#pragma once
// Phần dùng chung giữa các file Trip*.cpp. Bên ngoài chỉ dùng Trip.h.
#include <cstdint>

#include "config.h"
#include "Floors.h"
#include "Scripts.h"

namespace TripImpl
{
    // Việc giao cho task Trip. Mọi việc chờ log robot đều chạy ở đây, để vòng in log lúc rảnh
    // không "đọc mất" log mà việc đang chờ (4040, 5004, 3001…).
    enum JobType
    {
        JOB_TRIP,       // chuyến thang máy src → dst
        JOB_SWITCH_MAP, // đổi bản đồ theo tên
        JOB_RUN_PLAN,   // chạy plan theo tên trên bản đồ hiện tại, chặn về sạc
        JOB_LOCATE,     // định vị
        JOB_LIFT_CALL,  // thử từng bước: gọi thang tới tầng, chờ mở cửa, giữ cửa
        JOB_LIFT_FREE,  // thử từng bước: thôi giữ cửa, đóng cửa (nhả thang)
        JOB_ROUTE,      // lộ trình đầy đủ: plan_before → chuyến thang → plan_after
        JOB_SCRIPT,     // kịch bản ghép khối (g_script), use_cfg = chạy từng khối
    };

    struct Request
    {
        JobType type;
        int src, dst;
        char name[64];
        bool use_cfg; // JOB_LOCATE: dùng vị trí trong Cấu hình (thử nhiều vị trí lệch)
        float x, y, yaw;
    };

    struct FloorIds
    {
        char map_id[40] = "";
        char plan_in[40] = "";
        char plan_out[40] = "";
        char plan_turn[40] = "";
    };

    // ---- Trạng thái chung (Trip.cpp) ----
    extern volatile bool g_stop;
    extern char g_step[64];
    extern char g_err[160];
    extern bool g_door_zone; // robot có thể đang đứng giữa cửa thang (đang chạy plan vào/ra)

    void setStep(const char *fmt, ...); // đặt tên bước hiện tại và ghi log
    bool fail(const char *fmt, ...);    // ghi lý do lỗi, luôn trả false
    bool stopped();                     // true nếu có lệnh 'stop'
    bool waitS(int seconds);            // ngủ, trả false nếu bị dừng

    // ---- Robot (TripRobot.cpp) ----
    bool runPlan(const char *plan_id, const char *name, bool allow_5006, int mode = TASK_MODE,
                 int power = CLEAN_INTENSITY, int timeout_s = PLAN_TIMEOUT_S);
    int switchMap(const char *map_id); // 1 = robot đã tự định vị, 0 = cần initPoint, -1 = lỗi
    bool localize(const FloorCfg &f);
    const FloorCfg *floorByName(const char *map_name);
    bool jobSwitchMap(const char *name);
    bool jobRunPlan(const char *name, int mode = TASK_MODE, int power = CLEAN_INTENSITY, int timeout_s = PLAN_TIMEOUT_S,
                    const char *need_map = "");
    bool jobLocate(const Request &q);

    // ---- Thang (TripLift.cpp) ----
    bool liftCommand(int8_t param);
    bool callLift(int floor, bool close_after_call = false); // gửi đóng cửa ngay sau lần gọi đầu được nhận; 
    bool jobLiftCall(int floor, bool close_after_call = false);
    bool jobLiftFree();

    // ---- Chuyến và lộ trình (TripRun.cpp) ----
    bool resolveFloor(const FloorCfg &f, FloorIds &ids, bool need_in, bool need_out);
    bool validPair(int src, int dst);
    bool liftFloorsSet(int src, int dst);
    bool runTrip(const FloorCfg &src, const FloorCfg &dst, bool checked = false);
    const RouteCfg *routeByName(const char *name);
    bool runRoute(const RouteCfg &r);

    // ---- Kịch bản (TripScript.cpp) ----
    extern Script g_script;
    extern volatile int g_sblock;  // khối đang chạy (= count khi xong)
    extern volatile int g_sfailed; // khối lỗi
    extern volatile bool g_swaiting, g_scont, g_sactive, g_sran;
    bool runScript(bool step_mode);
} // namespace TripImpl
