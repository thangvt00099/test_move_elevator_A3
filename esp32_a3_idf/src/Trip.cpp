#include <memory>
#include <new>

#include "Trip.h"
#include "TripInternal.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "config.h"
#include "Floors.h"
#include "Mode.h"
#include "Lift.h"
#include "Log.h"
#include "Net.h"
#include "RobotApi.h"
#include "Scripts.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

namespace TripImpl
{
    volatile bool g_stop = false;
    char g_step[64] = "rảnh";
    char g_err[160] = "";
    bool g_door_zone = false; // robot có thể đang đứng giữa cửa thang (đang chạy plan vào/ra)

    // Kịch bản ghép khối
    Script g_script;
    volatile int g_sblock = -1;  // khối đang chạy (= count khi xong)
    volatile int g_sfailed = -1; // khối lỗi
    volatile bool g_swaiting = false, g_scont = false, g_sactive = false, g_sran = false;

    void setStep(const char *fmt, ...)
    {
        va_list ap;
        va_start(ap, fmt);
        std::vsnprintf(g_step, sizeof(g_step), fmt, ap);
        va_end(ap);
        logf("=== %s ===", g_step);
    }

    bool fail(const char *fmt, ...)
    {
        va_list ap;
        va_start(ap, fmt);
        std::vsnprintf(g_err, sizeof(g_err), fmt, ap);
        va_end(ap);
        return false;
    }

    bool stopped()
    {
        if (g_stop)
            fail("dừng theo lệnh 'stop'");
        return g_stop;
    }

    // Ngủ nhưng vẫn kiểm tra lệnh dừng
    bool waitS(int seconds)
    {
        for (int i = 0; i < seconds * 10; i++)
        {
            if (stopped())
                return false;
            sleepMs(100);
        }
        return true;
    }
} // namespace TripImpl

using namespace TripImpl;

namespace
{
    QueueHandle_t g_q;
    volatile bool g_active = false;
    volatile uint32_t g_jobseq = 0; // tăng mỗi việc (web phân biệt kết quả mới / cũ)
    volatile bool g_lastok = true;
    volatile bool g_robot_log = true;

    void onFailure(bool robot_job)
    {
        logf("✘ DỪNG ở bước '%s': %s", g_step, g_err);
        if (!robot_job)
        {
            // việc chỉ với thang: không gửi gì cho robot, thôi giữ cửa
            Lift::holdDoor(false);
            return;
        }
        RobotApi::cancel(false); // DỪNG đã huỷ lần thử lại đang kẹt; lệnh quit này vẫn phải tới robot
        int code = robot.quitNoReturn();
        logf("  quit(autoReturn=false) → code %d", code);
        if (g_door_zone)
        {
            Lift::holdDoor(true);
            logf("  ⚠ Robot có thể đang ở giữa cửa thang → VẪN GIỮ CỬA. Kiểm tra robot rồi gõ 'release' để thả cửa.");
        }
        else
        {
            Lift::holdDoor(false);
        }
    }

    void tripTask(void *)
    {
        Request req;
        RobotMsg msgs[20];
        for (;;)
        {
            if (xQueueReceive(g_q, &req, pdMS_TO_TICKS(1000)) == pdTRUE)
            {
                g_stop = false;
                RobotApi::cancel(false);
                g_err[0] = 0;
                g_door_zone = false;
                g_jobseq = g_jobseq + 1;
                robot.clearPlanCache(); // mỗi lần chạy tra lại từ đầu (bản đồ có thể vừa sửa)
                g_active = true;
                int64_t t0 = nowMs();
                bool ok = false;
                switch (req.type)
                {
                case JOB_TRIP:
                    ok = runTrip(Floors::list[req.src], Floors::list[req.dst]);
                    if (ok)
                        logf("✔ CHUYẾN XONG sau %lld s: robot đã tới '%s'", (nowMs() - t0) / 1000, Floors::list[req.dst].name);
                    break;
                case JOB_SWITCH_MAP:
                    ok = jobSwitchMap(req.name);
                    break;
                case JOB_RUN_PLAN:
                    ok = jobRunPlan(req.name);
                    break;
                case JOB_LOCATE:
                    ok = jobLocate(req);
                    break;
                case JOB_LIFT_CALL:
                    ok = jobLiftCall(req.dst);
                    break;
                case JOB_LIFT_FREE:
                    ok = jobLiftFree();
                    break;
                case JOB_SCRIPT:
                    g_sactive = true;
                    g_sran = true;
                    ok = runScript(req.use_cfg);
                    g_sactive = false;
                    if (ok)
                        logf("✔ KỊCH BẢN '%s' XONG sau %lld s", g_script.name, (nowMs() - t0) / 1000);
                    break;
                case JOB_ROUTE:
                {
                    const RouteCfg *r = routeByName(req.name);
                    ok = r && runRoute(*r);
                    if (ok)
                        logf("✔ LỘ TRÌNH '%s' XONG sau %lld s", r->name, (nowMs() - t0) / 1000);
                    break;
                }
                }
                if (!ok)
                    onFailure(req.type != JOB_LIFT_CALL && req.type != JOB_LIFT_FREE);
                std::snprintf(g_step, sizeof(g_step), ok ? "rảnh (việc trước: xong)" : "rảnh (việc trước: lỗi)");
                g_lastok = ok;
                g_active = false;
                continue;
            }
            // rảnh: in log robot mới (nếu bật)
            if (g_robot_log && Net::isUp() && robot.loggedIn())
                robot.newMessages(msgs, 20, true); // nền: không giành phiên với web
        }
    }
} // namespace

namespace Trip
{
    void begin()
    {
        g_q = xQueueCreate(1, sizeof(Request));
        xTaskCreate(tripTask, "trip", 12288, nullptr, 5, nullptr);
    }

    bool start(int src, int dst)
    {
        if (Mode::blockRobot())
            return false;
        if (g_active)
        {
            logf("Đang chạy chuyến khác (%s) – gõ 'stop' trước", g_step);
            return false;
        }
        if (!validPair(src, dst))
        {
            logf("Chỉ số tầng không hợp lệ (0..%d, khác nhau)", Floors::count() - 1);
            return false;
        }
        if (!liftFloorsSet(src, dst))
            return false;
        if (!Floors::list[src].plan_in[0] || !Floors::list[dst].plan_out[0])
        {
            logf("Bản đồ '%s' không dùng để vào thang hoặc '%s' không dùng để ra thang (plan_in / plan_out trống "
                 "trong Cấu hình) – chọn bản đồ khác, xem 'floors'",
                 Floors::list[src].name, Floors::list[dst].name);
            return false;
        }
        Request r{};
        r.type = JOB_TRIP;
        r.src = src;
        r.dst = dst;
        return xQueueSend(g_q, &r, 0) == pdTRUE;
    }

    static bool enqueue(const Request &r)
    {
        bool robot_job = r.type == JOB_SWITCH_MAP || r.type == JOB_RUN_PLAN || r.type == JOB_LOCATE || r.type == JOB_ROUTE;
        if (robot_job && Mode::blockRobot()) // việc thang và kịch bản chỉ có khối thang vẫn chạy
            return false;
        if (g_active)
        {
            logf("Đang bận (%s) – chờ xong hoặc gõ 'stop'", g_step);
            return false;
        }
        return xQueueSend(g_q, &r, 0) == pdTRUE;
    }

    bool switchMapByName(const char *map_name)
    {
        Request r{};
        r.type = JOB_SWITCH_MAP;
        std::snprintf(r.name, sizeof(r.name), "%s", map_name);
        return enqueue(r);
    }

    bool runPlanByName(const char *plan_name)
    {
        Request r{};
        r.type = JOB_RUN_PLAN;
        std::snprintf(r.name, sizeof(r.name), "%s", plan_name);
        return enqueue(r);
    }

    bool locate(bool use_cfg, float x, float y, float yaw_deg)
    {
        Request r{};
        r.type = JOB_LOCATE;
        r.use_cfg = use_cfg;
        r.x = x;
        r.y = y;
        r.yaw = yaw_deg;
        return enqueue(r);
    }

    bool route(const char *name)
    {
        const RouteCfg *r = routeByName(name);
        if (!r)
        {
            logf("Không có lộ trình '%s' – gõ 'routes' để xem danh sách", name);
            return false;
        }
        if (!validPair(r->src, r->dst))
        {
            logf("Lộ trình '%s': src/dst sai trong Cấu hình (0..%d, khác nhau)", name, Floors::count() - 1);
            return false;
        }
        if (!liftFloorsSet(r->src, r->dst))
            return false;
        if (!Floors::list[r->src].plan_in[0] || !Floors::list[r->dst].plan_out[0])
        {
            logf("Lộ trình '%s': '%s' không có plan vào thang hoặc '%s' không có plan ra thang trong Cấu hình", name,
                 Floors::list[r->src].name, Floors::list[r->dst].name);
            return false;
        }
        Request q{};
        q.type = JOB_ROUTE;
        std::snprintf(q.name, sizeof(q.name), "%s", name);
        return enqueue(q);
    }

    void listRoutes()
    {
        for (int i = 0; i < Floors::routeCount(); i++)
        {
            const RouteCfg &r = Floors::routes[i];
            bool ok = r.src >= 0 && r.dst >= 0 && r.src < Floors::count() && r.dst < Floors::count();
            logf("  %-12s [%s] → thang: '%s' (tầng %d) → '%s' (tầng %d) → [%s]", r.name,
                 r.plan_before[0] ? r.plan_before : "-", ok ? Floors::list[r.src].name : "?", ok ? Floors::list[r.src].lift_floor : 0,
                 ok ? Floors::list[r.dst].name : "?", ok ? Floors::list[r.dst].lift_floor : 0, r.plan_after[0] ? r.plan_after : "-");
        }
    }

    bool runScript(const Script &s, bool step)
    {
        if (g_active)
        {
            logf("Đang bận (%s) – chờ xong hoặc gõ 'stop'", g_step);
            return false;
        }
        g_script = s;
        g_sblock = -1;
        g_sfailed = -1;
        g_scont = false;
        Request q{};
        q.type = JOB_SCRIPT;
        q.use_cfg = step;
        return enqueue(q);
    }

    bool runScriptByName(const char *name, bool step)
    {
        std::unique_ptr<Script> s(new (std::nothrow) Script); // runScript chép sang g_script
        if (!s)
        {
            logf("Kịch bản: ESP32 hết RAM");
            return false;
        }
        char err[128];
        if (!Scripts::find(name, *s, err, sizeof(err)))
        {
            logf("Kịch bản: %s", err);
            return false;
        }
        return runScript(*s, step);
    }

    void scriptContinue()
    {
        if (!g_swaiting)
            logf("Không có khối nào đang chờ 'Tiếp tục'");
        g_scont = true;
    }

    ScriptState scriptState()
    {
        ScriptState st{};
        st.active = g_sactive;
        st.ran = g_sran;
        std::snprintf(st.name, sizeof(st.name), "%s", g_script.name);
        st.block = g_sblock;
        st.count = g_script.count;
        st.waiting = g_swaiting;
        st.failed = g_sfailed;
        return st;
    }

    bool liftCall(int floor)
    {
        Request r{};
        r.type = JOB_LIFT_CALL;
        r.dst = floor;
        return enqueue(r);
    }

    bool liftFree()
    {
        Request r{};
        r.type = JOB_LIFT_FREE;
        return enqueue(r);
    }

    void stop()
    {
        if (!g_active)
        {
            logf("Không có chuyến nào đang chạy");
            return;
        }
        logf("Đang dừng chuyến…");
        g_stop = true;
    }

    void checkFloors()
    {
        if (g_active)
        {
            logf("Đang chạy chuyến – kiểm tra sau");
            return;
        }
        for (int i = 0; i < Floors::count(); i++)
        {
            const FloorCfg &f = Floors::list[i];
            FloorIds ids;
            char tang[16];
            if (f.lift_floor == FLOOR_UNSET)
                std::snprintf(tang, sizeof(tang), "CHƯA ĐIỀN");
            else
                std::snprintf(tang, sizeof(tang), "%d", f.lift_floor);
            if (!resolveFloor(f, ids, false, false))
            {
                logf(" %d: '%s' (tầng thang %s) ✘ %s", i, f.name, tang, g_err);
                continue;
            }
            // từng plan riêng: thiếu plan chỉ làm hỏng chiều đi / chiều về tương ứng
            const char *names[3] = {f.plan_in, f.plan_out, f.plan_turn};
            const char *roles[3] = {"vào", "ra", "xoay"};
            char line[200];
            int k = std::snprintf(line, sizeof(line), " %d: '%s' (tầng thang %s, cabin %.2f %.2f %.0f°) map ✔", i, f.name,
                                  tang, f.x, f.y, f.yaw_deg);
            for (int j = 0; j < 3; j++)
            {
                if (!names[j][0] || k >= int(sizeof(line)) - 40)
                    continue;
                char id[40];
                int r = robot.findPlanId(ids.map_id, names[j], id, sizeof(id));
                k += std::snprintf(line + k, sizeof(line) - k, ", %s %s %s", roles[j], names[j], r > 0 ? "✔" : "✘");
            }
            logf("%s", line);
        }
    }

    bool active() { return g_active; }
    uint32_t jobSeq() { return g_jobseq; }
    bool lastOk() { return g_lastok; }
    const char *step() { return g_step; }
    void setRobotLog(bool on) { g_robot_log = on; }
} // namespace Trip
