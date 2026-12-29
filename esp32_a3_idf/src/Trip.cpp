#include <memory>
#include <new>

#include "Trip.h"

#include <cctype>
#include <cstdarg>
#include <cmath>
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

namespace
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

    QueueHandle_t g_q;
    volatile bool g_active = false;
    volatile uint32_t g_jobseq = 0; // tăng mỗi việc (web phân biệt kết quả mới / cũ)
    volatile bool g_lastok = true;
    volatile bool g_stop = false;
    volatile bool g_robot_log = true;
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

    bool isReturnMsg(const RobotMsg &m)
    {
        char t[96];
        size_t i = 0;
        for (; m.text[i] && i + 1 < sizeof(t); i++)
            t[i] = char(std::tolower(static_cast<unsigned char>(m.text[i])));
        t[i] = 0;
        if (m.code == 5004 || m.code == 5020 || std::strstr(t, "cancel") || std::strstr(t, "fail"))
            return false;
        return m.code == 5001 || m.code == 5012 || std::strncmp(t, "return", 6) == 0 || std::strstr(t, "start to return");
    }

    // ---------------- Robot: chặn về sạc sau khi xong plan ----------------
    // Robot báo 4040 TRƯỚC, ~1 s sau mới 5012 (lên lộ trình về sạc). quit gửi trước 5012 không có tác dụng
    // → gửi quit mỗi khi thấy 5012/5001, chỉ coi là xong khi nhận 5004.
    bool cancelReturn(bool already_returning, bool allow_5006)
    {
        int64_t last_quit = 0, t0 = nowMs();
        if (already_returning)
        {
            robot.quitNoReturn();
            last_quit = nowMs();
        }
        bool returning = already_returning;
        RobotMsg msgs[20];
        while (nowMs() - t0 < CANCEL_RETURN_TIMEOUT_S * 1000LL)
        {
            int n = robot.newMessages(msgs, 20);
            for (int i = 0; i < n; i++)
            {
                const RobotMsg &m = msgs[i];
                if (m.code == 5004)
                {
                    logf("  ✔ Đã hủy về sạc (5004) – robot dừng tại chỗ");
                    return true;
                }
                if (m.code == 5006 && !allow_5006)
                    return fail("robot đã tự 'về' Starting point (trong cabin) trước khi kịp hủy – kiểm tra vị trí robot");
                if (m.code == 5006)
                {
                    logf("  ⚠ Robot báo đã về xong (5006) – kiểm tra robot vẫn ở đúng chỗ");
                    return true;
                }
                if (isReturnMsg(m))
                {
                    returning = true;
                    if (nowMs() - last_quit > 1000)
                    {
                        logf("  Robot lên lộ trình về sạc → gửi quit(autoReturn=false)");
                        robot.quitNoReturn();
                        last_quit = nowMs();
                    }
                }
            }
            if (returning && nowMs() - last_quit > 3000)
            {
                logf("  Chưa thấy 5004 → gửi lại quit(autoReturn=false)");
                robot.quitNoReturn();
                last_quit = nowMs();
            }
            if (!returning && nowMs() - t0 > 6000)
                return true; // không có chuyến về sạc nào
            sleepMs(ROBOT_POLL_MS);
        }
        return fail("không hủy được chuyến về sạc sau %d s – bấm EMG / hủy trên web", CANCEL_RETURN_TIMEOUT_S);
    }

    // Chạy plan 1 lần, tới khi robot báo xong (4040 / muốn về sạc / hết chạy) và đã chặn về sạc
    bool runPlanOnce(const char *plan_id, const char *name, bool allow_5006, int mode, int power, int timeout_s)
    {
        int data = 0;
        int code = robot.planIssued(plan_id, data, mode, power);
        if (code != 200 || data == 0)
            return fail("robot không nhận plan %s (code %d)", name, code);
        if (data == 1146 || data == 1147)
            return fail("robot đòi xác nhận khi chạy %s (mã %d – liên quan trạm sạc)", name, data);
        logf("  Robot đã nhận plan %s", name);

        int64_t t0 = nowMs();
        bool was_running = false, returning_seen = false, unknown_logged = false;
        int idle = 0;
        const char *reason = nullptr;
        RobotMsg msgs[20];
        while (!reason)
        {
            if (nowMs() - t0 > timeout_s * 1000LL)
            {
                robot.quitNoReturn();
                return fail("%s chạy quá %d s", name, timeout_s);
            }
            if (stopped())
                return false;
            int run = robot.running();
            if (run < 0)
            {
                if (!unknown_logged)
                    logf("  ⚠ Không đọc được trạng thái chạy plan – tiếp tục theo dõi log robot");
                unknown_logged = true;
            }
            else
            {
                unknown_logged = false;
                idle = run ? 0 : idle + 1;
            }
            if (run == 1 && !was_running)
                logf("  Robot đang chạy %s…", name);
            was_running = was_running || run == 1;
            int n = robot.newMessages(msgs, 20);
            for (int i = 0; i < n; i++)
            {
                const RobotMsg &m = msgs[i];
                if (isReturnMsg(m))
                {
                    returning_seen = true;
                    reason = "robot muốn về sạc";
                }
                else if (m.code == 4040 && !returning_seen)
                {
                    reason = "nhiệm vụ hoàn thành (4040)";
                }
                else if (m.code == 6001 || m.code == 3003 || m.code == 5020)
                {
                    return fail("sự cố khi chạy %s: [%d] %s", name, m.code, m.text);
                }
            }
            if (!reason && was_running && idle >= RUNNING_IDLE_CONFIRM)
                reason = "plan kết thúc";
            if (!reason)
                sleepMs(ROBOT_POLL_MS);
        }
        logf("  %s: %s → chặn về sạc", name, reason);
        if (!cancelReturn(returning_seen, allow_5006))
            return false;
        logf("  ✔ %s xong", name);
        return true;
    }

    // mode / power / timeout_s: chế độ dọn của plan (mặc định chỉ đi, PLAN_TIMEOUT_S)
    // Plan chỉ đi: robot có thể báo xong (4040) khi bỏ qua điểm bị chặn → so vị trí với điểm cuối,
    // còn xa thì chạy lại plan (tối đa PLAN_END_RETRIES lần). Plan dọn không chạy lại (tránh dọn 2 lần).
    bool runPlan(const char *plan_id, const char *name, bool allow_5006, int mode = TASK_MODE,
                 int power = CLEAN_INTENSITY, int timeout_s = PLAN_TIMEOUT_S)
    {
        float ex = 0, ey = 0;
        bool check = false;
        if (mode == TASK_MODE)
        {
            int r = robot.planEnd(plan_id, ex, ey);
            check = r == 1;
            if (r < 0)
                logf("  ⚠ Không đọc được điểm cuối plan %s – không kiểm tra robot đã tới chưa", name);
        }
        for (int attempt = 0;; attempt++)
        {
            if (!runPlanOnce(plan_id, name, allow_5006, mode, power, timeout_s))
                return false;
            if (!check)
                return true;
            float x, y, yaw;
            bool got = false;
            for (int i = 0; i < 3 && !got && !stopped(); i++)
                got = RobotApi::pose(x, y, yaw);
            if (!got)
            {
                logf("  ⚠ Không đọc được vị trí robot (cổng %d) – không kiểm tra điểm cuối %s", ROBOT_WS_PORT, name);
                return true;
            }
            float dist = std::sqrt((x - ex) * (x - ex) + (y - ey) * (y - ey));
            if (dist <= PLAN_END_TOL_M)
            {
                logf("  Robot tại (%.2f, %.2f), cách điểm cuối %.2f m ✔", x, y, dist);
                return true;
            }
            if (attempt >= PLAN_END_RETRIES)
                return fail("%s: robot báo xong nhưng còn cách điểm cuối (%.2f, %.2f) %.2f m sau %d lần chạy lại",
                            name, ex, ey, dist, PLAN_END_RETRIES);
            if (stopped())
                return false;
            logf("  ⚠ Robot tại (%.2f, %.2f), còn cách điểm cuối (%.2f, %.2f) %.2f m → chạy lại %s (lần %d/%d)",
                 x, y, ex, ey, dist, name, attempt + 1, PLAN_END_RETRIES);
            sleepMs(1000);
            robot.markOldMessages();
        }
    }

    // ---------------- Robot: đổi bản đồ + định vị ----------------
    // Kết quả định vị trong 1 loạt log: 1 = 3001, 0 = 3003, -1 = chưa có, -2 = robot từ chối
    int localizeResult(const RobotMsg *msgs, int n)
    {
        int res = -1;
        for (int i = 0; i < n; i++)
        {
            int c = msgs[i].code;
            if (c == 3009 || c == 3012)
            {
                fail("robot từ chối định vị: %s", msgs[i].text);
                return -2;
            }
            if (c == 3005)
                res = -1;
            else if (c == 3001)
                res = 1;
            else if (c == 3003)
                res = 0;
        }
        return res;
    }

    // Trả: 1 = robot đã tự định vị OK, 0 = cần initPoint, -1 = lỗi
    int switchMap(const char *map_id)
    {
        char msg[96];
        int code = robot.switchMap(map_id, msg, sizeof(msg));
        if (code != 200)
        {
            char low[96];
            size_t i = 0;
            for (; msg[i] && i + 1 < sizeof(low); i++)
                low[i] = char(std::tolower(static_cast<unsigned char>(msg[i])));
            low[i] = 0;
            if (std::strstr(low, "return"))
            {
                logf("  Robot đang trên đường về sạc → hủy rồi đổi bản đồ lại");
                if (!cancelReturn(true, true))
                    return -1;
                sleepMs(1000);
                code = robot.switchMap(map_id, msg, sizeof(msg));
            }
        }
        if (code != 200)
            return fail("không đổi được bản đồ: %s (code %d)", msg, code), -1;

        RobotMsg msgs[20];
        int64_t end = nowMs() + SWITCH_MAP_TIMEOUT_S * 1000LL;
        bool switched = false, auto_started = false;
        int result = -1;
        char cur[40];
        while (nowMs() < end && !switched)
        {
            int n = robot.newMessages(msgs, 20);
            for (int i = 0; i < n; i++)
            {
                if (msgs[i].code == 3005)
                    auto_started = true, result = -1;
                else if (msgs[i].code == 3001)
                    result = 1;
                else if (msgs[i].code == 3003)
                    result = 0;
            }
            switched = robot.currentMap(cur, sizeof(cur)) && std::strcmp(cur, map_id) == 0;
            if (!switched)
                sleepMs(500);
        }
        if (!switched)
            return fail("hết %d s mà robot chưa chuyển sang bản đồ mới", SWITCH_MAP_TIMEOUT_S), -1;
        logf("  ✔ Robot đã dùng bản đồ mới");
        if (result == 1)
            return logf("  ✔ Robot tự định vị thành công sau khi đổi bản đồ"), 1;
        if (result == 0)
            return logf("  Lượt tự định vị thất bại → ESP32 sẽ đặt vị trí"), 0;

        // Robot TỰ chạy 1 lượt định vị (~30 s) ngay khi đổi bản đồ → chờ xong, kẻo initPoint bị bỏ qua
        logf("  Chờ lượt tự định vị sau khi đổi bản đồ kết thúc…");
        end = nowMs() + (auto_started ? LOCALIZE_TIMEOUT_S * 1000LL : 6000);
        while (nowMs() < end)
        {
            int n = robot.newMessages(msgs, 20);
            for (int i = 0; i < n; i++)
            {
                int c = msgs[i].code;
                if (c == 3005 && !auto_started)
                {
                    auto_started = true;
                    end = nowMs() + LOCALIZE_TIMEOUT_S * 1000LL;
                }
                else if (c == 3001)
                {
                    return logf("  ✔ Robot tự định vị thành công sau khi đổi bản đồ"), 1;
                }
                else if (c == 3003)
                {
                    return logf("  Lượt tự định vị thất bại → ESP32 sẽ đặt vị trí"), 0;
                }
            }
            if (stopped())
                return -1;
            sleepMs(ROBOT_POLL_MS);
        }
        return 0;
    }

    // Trả 1 = OK, 0 = thất bại, 2 = 3001 tới muộn của lượt trước (robot đã định vị), -1 = lỗi nặng
    int tryLocalize(float x, float y, float yaw_deg, const char *label)
    {
        RobotMsg msgs[20];
        int stale = localizeResult(msgs, robot.newMessages(msgs, 20));
        if (stale == -2)
            return -1;
        if (stale == 1)
        {
            logf("  ⚠ 3001 của lượt định vị trước tới muộn → robot ĐÃ định vị, không gửi initPoint %s", label);
            return 2;
        }
        float h = yaw_deg * float(M_PI) / 360.0f;
        bool accepted = false;
        int code = robot.initPoint(x, y, std::sin(h), std::cos(h), accepted);
        logf("  initPoint %s (x=%.2f, y=%.2f, hướng=%.0f°) → code %d%s", label, x, y, yaw_deg, code,
             accepted ? "" : " (robot không nhận)");
        if (!accepted)
            return localizeResult(msgs, robot.newMessages(msgs, 20)) == -2 ? -1 : 0;
        int64_t end = nowMs() + LOCALIZE_TIMEOUT_S * 1000LL;
        while (nowMs() < end)
        {
            int r = localizeResult(msgs, robot.newMessages(msgs, 20));
            if (r == -2)
                return -1;
            if (r >= 0)
                return r;
            if (stopped())
                return -1;
            sleepMs(ROBOT_POLL_MS);
        }
        logf("  hết %d s chưa có kết quả định vị", LOCALIZE_TIMEOUT_S);
        return 0;
    }

    bool localize(const FloorCfg &f)
    {
        // Thử vị trí chính rồi các vị trí lệch (dx m, dy m, dyaw độ) – giống test_elevator.py
        static const float CAND[][3] = {{0, 0, 0}, {0, 0, 180}, {0, 0, 15}, {0, 0, -15}, {0.15f, 0, 0}, {-0.15f, 0, 0}, {0, 0.15f, 0}, {0, -0.15f, 0}};
        constexpr int N = sizeof(CAND) / sizeof(CAND[0]);
        logf("  Chờ robot đứng yên %d s", SETTLE_BEFORE_LOCALIZE_S);
        if (!waitS(SETTLE_BEFORE_LOCALIZE_S))
            return false;
        for (int i = 0; i < N; i++)
        {
            float yaw = std::fmod(f.yaw_deg + CAND[i][2] + 540.0f, 360.0f) - 180.0f;
            char label[48];
            std::snprintf(label, sizeof(label), "lần %d/%d", i + 1, N);
            int r = tryLocalize(f.x + CAND[i][0], f.y + CAND[i][1], yaw, label);
            if (r < 0)
                return false;
            if (r >= 1)
            {
                logf("  ✔ Định vị thành công (%s)", label);
                if (i)
                    logf("  ⚠ Vị trí đúng lệch so với cấu hình – nên chỉnh x, y, hướng cabin ở mục Cấu hình trên web");
                return true;
            }
            if (!waitS(2))
                return false;
        }
        sleepMs(2000);
        RobotMsg msgs[20];
        if (localizeResult(msgs, robot.newMessages(msgs, 20)) == 1)
            return logf("  ✔ Định vị thành công (tới muộn)"), true;
        return fail("định vị thất bại sau %d vị trí thử", N);
    }

    // ---------------- Thang máy ----------------
    bool liftCommand(int8_t param)
    {
        char pb[24];
        LiftResult r = Lift::command(param);
        if (r == LiftResult::OK)
            return true;
        return fail("thang không nhận lệnh %s: %s", Lift::paramText(param, pb, sizeof(pb)), Lift::resultText(r));
    }

    // Gọi thang tới tầng `floor` rồi chờ thang đứng ở tầng đó, cửa mở.
    // Gọi không được thì GỌI LẠI, tối đa LIFT_ARRIVE_TIMEOUT_S:
    //  - thang không nhận lệnh (không phản hồi / từ chối) → gọi lại sau LIFT_CALL_RETRY_S;
    //  - thang báo lỗi (quá tải, camera thấy đầy, cửa không mở…) → gọi lại sau LIFT_CALL_RETRY_S;
    //  - đã nhận lệnh mà quá LIFT_RECALL_S chưa thấy mở cửa ở tầng đó → gọi lại.
    bool callLift(int floor)
    {
        char pb[24];
        const char *what = Lift::paramText(int8_t(floor), pb, sizeof(pb));
        int64_t t0 = nowMs(), err_since = t0 - 1, next_call = t0, lost_logged = 0;
        int calls = 0;
        char last[96] = "thang chưa nhận lệnh gọi";
        while (nowMs() - t0 < LIFT_ARRIVE_TIMEOUT_S * 1000LL)
        {
            if (stopped())
                return false;
            LiftStatus s = Lift::status();
            if (s.valid && s.floor == floor && s.motion == MOTION_STOPPED && s.door == DOOR_OPENED)
            {
                logf("  ✔ Thang ở tầng %d, cửa mở%s", floor, calls > 1 ? " (sau khi gọi lại)" : "");
                return true;
            }
            LiftError e[4];
            int n = Lift::errorsSince(err_since, e, 4);
            for (int i = 0; i < n; i++)
            {
                std::snprintf(last, sizeof(last), "thang báo %s: %s", e[i].code, Lift::errorText(e[i].code));
                logf("  ⚠ %s → gọi lại sau %d s", last, LIFT_CALL_RETRY_S);
                if (e[i].at_ms > err_since)
                    err_since = e[i].at_ms;
                next_call = nowMs() + LIFT_CALL_RETRY_S * 1000LL;
            }
            if (!Lift::alive() && nowMs() - lost_logged > 15000)
            {
                lost_logged = nowMs();
                std::snprintf(last, sizeof(last), "mất tín hiệu thang quá %d s", LIFT_LOST_S);
                logf("  ⚠ %s – vẫn tiếp tục gọi", last);
            }
            if (nowMs() >= next_call)
            {
                calls++;
                if (calls > 1)
                    logf("  Gọi lại thang %s (lần %d, đã chờ %lld s)", what, calls, (long long)((nowMs() - t0) / 1000));
                LiftResult r = Lift::command(int8_t(floor));
                if (stopped())
                    return false;
                if (r == LiftResult::OK)
                {
                    if (calls == 1)
                        logf("  ✔ Thang nhận lệnh gọi, chờ tới tầng %d mở cửa (gọi lại mỗi %d s nếu chưa tới, tối đa %d s)",
                             floor, LIFT_RECALL_S, LIFT_ARRIVE_TIMEOUT_S);
                    next_call = nowMs() + LIFT_RECALL_S * 1000LL;
                    std::snprintf(last, sizeof(last), "chưa thấy thang ở tầng %d mở cửa", floor);
                }
                else
                {
                    std::snprintf(last, sizeof(last), "thang không nhận lệnh %s: %s", what, Lift::resultText(r));
                    logf("  ⚠ %s → gọi lại sau %d s", last, LIFT_CALL_RETRY_S);
                    next_call = nowMs() + LIFT_CALL_RETRY_S * 1000LL;
                }
            }
            sleepMs(200);
        }
        return fail("hết %d s, đã gọi %d lần mà thang chưa tới tầng %d mở cửa (%s)", LIFT_ARRIVE_TIMEOUT_S, calls, floor,
                    last);
    }

    // ---------------- Thử thang từng bước (không đụng robot) ----------------
    bool jobLiftCall(int floor)
    {
        setStep("Gọi thang tới tầng %d", floor);
        if (!Lift::radioOk())
            return fail("LoRa chưa sẵn sàng");
        LiftResult pr = Lift::command(LIFT_CMD_PING);
        if (pr == LiftResult::OK)
            logf("  ✔ Thang trả lời ping");
        else
            logf("  ⚠ Thang không trả lời ping (%s) – vẫn gọi, gọi lại nếu chưa được", Lift::resultText(pr));
        if (!callLift(floor))
            return false;
        Lift::holdDoor(true);
        logf("✔ Thang ĐANG GIỮ CỬA ở tầng %d (gửi mở cửa mỗi %d s). Gõ 'nhathang' để nhả.", floor, DOOR_HOLD_PERIOD_S);
        return true;
    }

    bool jobLiftFree()
    {
        setStep("Nhả thang");
        Lift::holdDoor(false);
        logf("  ✔ Thôi giữ cửa");
        if (!liftCommand(LIFT_CMD_CLOSE))
            return false;
        logf("✔ Thang nhận lệnh đóng cửa – đã nhả thang");
        return true;
    }

    // ---------------- Chuyến đi ----------------
    bool precheck()
    {
        if (!Net::isUp())
            return fail("chưa có mạng tới robot (%s)", Net::linkName());
        if (!robot.loggedIn() && !robot.login())
            return fail("không đăng nhập được robot");
        int run = robot.running();
        if (run != 0)
            return fail(run > 0 ? "robot đang chạy plan khác" : "không đọc được trạng thái robot");
        if (!Lift::radioOk())
            return fail("LoRa chưa sẵn sàng");
        if (!liftCommand(LIFT_CMD_PING))
            return false;
        logf("  ✔ Robot rảnh, thang trả lời ping");
        return true;
    }

    // ---------------- Tra ID theo tên trong Cấu hình ----------------
    struct FloorIds
    {
        char map_id[40] = "";
        char plan_in[40] = "";
        char plan_out[40] = "";
        char plan_turn[40] = "";
    };

    bool resolveFloor(const FloorCfg &f, FloorIds &ids, bool need_in, bool need_out)
    {
        int r = robot.findMapId(f.name, ids.map_id, sizeof(ids.map_id));
        if (r <= 0)
            return fail(r == 0 ? "robot không có bản đồ '%s'" : "không đọc được danh sách bản đồ (%s)", f.name);
        if (need_in)
        {
            r = robot.findPlanId(ids.map_id, f.plan_in, ids.plan_in, sizeof(ids.plan_in));
            if (r <= 0)
                return fail("bản đồ '%s' %s plan '%s'", f.name, r == 0 ? "không có" : "không đọc được", f.plan_in);
        }
        if (need_out)
        {
            r = robot.findPlanId(ids.map_id, f.plan_out, ids.plan_out, sizeof(ids.plan_out));
            if (r <= 0)
                return fail("bản đồ '%s' %s plan '%s'", f.name, r == 0 ? "không có" : "không đọc được", f.plan_out);
        }
        return true;
    }

    // Robot phải đang dùng bản đồ map_id
    bool onMap(const char *map_id, const char *map_name)
    {
        char cur[40], cur_name[64];
        if (!robot.currentMap(cur, sizeof(cur), cur_name, sizeof(cur_name)))
            return fail("không đọc được bản đồ hiện tại");
        if (std::strcmp(cur, map_id) != 0)
            return fail("robot đang ở bản đồ '%s', cần '%s' – gõ 'switch %s' rồi 'locate'", cur_name, map_name, map_name);
        return true;
    }

    bool runTrip(const FloorCfg &src, const FloorCfg &dst)
    {
        logf("Chuyến '%s' (tầng %d) → '%s' (tầng %d)", src.name, src.lift_floor, dst.name, dst.lift_floor);
        robot.markOldMessages();

        setStep("0. Kiểm tra robot và thang");
        FloorIds a, b;
        if (!resolveFloor(src, a, true, false) || !resolveFloor(dst, b, false, true))
            return false;
        logf("  '%s' %s = %s, '%s' %s = %s", src.name, src.plan_in, a.plan_in, dst.name, dst.plan_out, b.plan_out);
        if (src.plan_turn[0])
        {
            int r = robot.findPlanId(a.map_id, src.plan_turn, a.plan_turn, sizeof(a.plan_turn));
            if (r <= 0)
                return fail("bản đồ '%s' %s plan xoay '%s'", src.name, r == 0 ? "không có" : "không đọc được",
                            src.plan_turn);
        }
        if (!onMap(a.map_id, src.name))
            return false;
        if (!precheck())
            return false;

        setStep("1. Gọi thang tới tầng %d", src.lift_floor);
        if (!callLift(src.lift_floor))
            return false;
        Lift::holdDoor(true);

        setStep("2. Robot vào thang ('%s')", src.name);
        g_door_zone = true;
        if (!runPlan(a.plan_in, src.plan_in, true))
            return false;
        if (src.plan_turn[0])
        {
            setStep("2b. Robot xoay mặt ra cửa ('%s')", src.plan_turn);
            if (!runPlan(a.plan_turn, src.plan_turn, true))
                return false;
        }
        g_door_zone = false;

        setStep("3. Thang chở robot tới tầng %d", dst.lift_floor);
        Lift::holdDoor(false);
        if (LIFT_CLOSE_BEFORE_CALL && Lift::command(LIFT_CMD_CLOSE) != LiftResult::OK)
            logf("  ⚠ Thang không nhận lệnh đóng cửa – vẫn gọi tầng đích");
        if (!callLift(dst.lift_floor))
            return false;
        Lift::holdDoor(true);

        setStep("4. Đổi bản đồ '%s' và định vị", dst.name);
        int sw = switchMap(b.map_id);
        if (sw < 0)
            return false;
        if (sw == 0 && !localize(dst))
            return false;
        logf("  Chờ %d s cho định vị ổn định", AFTER_LOCALIZE_WAIT_S);
        if (!waitS(AFTER_LOCALIZE_WAIT_S))
            return false;

        setStep("5. Robot ra khỏi thang ('%s')", dst.name);
        g_door_zone = true;
        if (!runPlan(b.plan_out, dst.plan_out, false))
            return false;
        g_door_zone = false;

        setStep("6. Thả thang");
        Lift::holdDoor(false);
        if (Lift::command(LIFT_CMD_CLOSE) != LiftResult::OK)
            logf("  ⚠ Thang không nhận lệnh đóng cửa");
        return true;
    }

    // ---------------- Lộ trình đầy đủ ----------------
    const RouteCfg *routeByName(const char *name)
    {
        for (int i = 0; i < Floors::routeCount(); i++)
            if (std::strcmp(Floors::routes[i].name, name) == 0)
                return &Floors::routes[i];
        return nullptr;
    }

    bool runRoute(const RouteCfg &r)
    {
        const FloorCfg &src = Floors::list[r.src];
        const FloorCfg &dst = Floors::list[r.dst];
        logf("Lộ trình '%s': [%s] → thang '%s' → '%s' → [%s]", r.name, r.plan_before[0] ? r.plan_before : "-", src.name,
             dst.name, r.plan_after[0] ? r.plan_after : "-");

        setStep("R. Kiểm tra lộ trình '%s'", r.name);
        FloorIds a, b;
        char before_id[40] = "", after_id[40] = "";
        if (!resolveFloor(src, a, false, false) || !resolveFloor(dst, b, false, false))
            return false;
        if (r.plan_before[0])
        {
            int k = robot.findPlanId(a.map_id, r.plan_before, before_id, sizeof(before_id));
            if (k <= 0)
                return fail("bản đồ '%s' %s plan '%s'", src.name, k == 0 ? "không có" : "không đọc được", r.plan_before);
        }
        if (r.plan_after[0])
        {
            int k = robot.findPlanId(b.map_id, r.plan_after, after_id, sizeof(after_id));
            if (k <= 0)
                return fail("bản đồ '%s' %s plan '%s'", dst.name, k == 0 ? "không có" : "không đọc được", r.plan_after);
        }
        if (!onMap(a.map_id, src.name))
            return false;

        if (r.plan_before[0])
        {
            setStep("R1. Robot tới cửa thang ('%s')", r.plan_before);
            int run = robot.running();
            if (run != 0)
                return fail(run > 0 ? "robot đang chạy plan khác" : "không đọc được trạng thái robot");
            robot.markOldMessages();
            if (!runPlan(before_id, r.plan_before, true))
                return false;
        }

        if (!runTrip(src, dst))
            return false;

        if (r.plan_after[0])
        {
            setStep("R7. Robot đi tiếp trên '%s' ('%s')", dst.name, r.plan_after);
            robot.markOldMessages();
            if (!runPlan(after_id, r.plan_after, true))
                return false;
        }
        return true;
    }

    // ---------------- Việc thủ công (lệnh Serial) ----------------
    const FloorCfg *floorByName(const char *map_name)
    {
        for (int i = 0; i < Floors::count(); i++)
            if (std::strcmp(Floors::list[i].name, map_name) == 0)
                return &Floors::list[i];
        return nullptr;
    }

    bool jobSwitchMap(const char *name)
    {
        setStep("Đổi bản đồ '%s'", name);
        char id[40];
        int r = robot.findMapId(name, id, sizeof(id));
        if (r <= 0)
            return fail(r == 0 ? "robot không có bản đồ '%s'" : "không đọc được danh sách bản đồ", name);
        robot.markOldMessages();
        int sw = switchMap(id);
        if (sw < 0)
            return false;
        if (sw == 1)
            logf("✔ Đã đổi sang '%s' và robot đã định vị", name);
        else if (floorByName(name))
            logf("✔ Đã đổi sang '%s' nhưng robot CHƯA định vị – gõ 'locate' để định vị ở vị trí cabin trong Cấu hình", name);
        else
            logf("✔ Đã đổi sang '%s' nhưng robot CHƯA định vị – gõ 'locate <x> <y> <hướng°>'", name);
        return true;
    }

    bool jobRunPlan(const char *name, int mode = TASK_MODE, int power = CLEAN_INTENSITY, int timeout_s = PLAN_TIMEOUT_S)
    {
        setStep("Chạy plan '%s'", name);
        char map_id[40], map_name[64], plan_id[40];
        if (!robot.currentMap(map_id, sizeof(map_id), map_name, sizeof(map_name)))
            return fail("không đọc được bản đồ hiện tại");
        int r = robot.findPlanId(map_id, name, plan_id, sizeof(plan_id));
        if (r <= 0)
            return fail("bản đồ '%s' %s plan '%s'", map_name, r == 0 ? "không có" : "không đọc được", name);
        int run = robot.running();
        if (run != 0)
            return fail(run > 0 ? "robot đang chạy plan khác" : "không đọc được trạng thái robot");
        robot.markOldMessages();
        if (mode != TASK_MODE || power != CLEAN_INTENSITY)
            logf("  Chế độ chạy: taskMode %d, cường độ %d, tối đa %d s", mode, power, timeout_s);
        if (!runPlan(plan_id, name, true, mode, power, timeout_s))
            return false;
        logf("✔ Plan '%s' xong, robot dừng tại chỗ (không về sạc)", name);
        return true;
    }

    bool jobLocate(const Request &q)
    {
        robot.markOldMessages();
        if (q.use_cfg)
        {
            char map_id[40], map_name[64];
            if (!robot.currentMap(map_id, sizeof(map_id), map_name, sizeof(map_name)))
                return fail("không đọc được bản đồ hiện tại");
            const FloorCfg *f = floorByName(map_name);
            if (!f)
                return fail("bản đồ '%s' không có trong Cấu hình – gõ 'locate <x> <y> <hướng°>'", map_name);
            setStep("Định vị trên '%s' tại vị trí cabin (%.2f, %.2f, %.0f°)", map_name, f->x, f->y, f->yaw_deg);
            if (!localize(*f))
                return false;
        }
        else
        {
            setStep("Định vị tại (%.2f, %.2f, %.0f°)", q.x, q.y, q.yaw);
            int r = tryLocalize(q.x, q.y, q.yaw, "thủ công");
            if (r < 0)
                return false;
            if (r == 0)
                return fail("định vị thất bại tại (%.2f, %.2f, %.0f°)", q.x, q.y, q.yaw);
        }
        logf("✔ Định vị thành công");
        return true;
    }

    // ---------------- Kịch bản ghép khối ----------------
    // Chờ người bấm "Tiếp tục" (web) / gõ 'tiep' (Serial)
    bool waitContinue()
    {
        g_scont = false;
        g_swaiting = true;
        while (!g_scont)
        {
            if (stopped())
            {
                g_swaiting = false;
                return false;
            }
            sleepMs(100);
        }
        g_swaiting = false;
        g_scont = false;
        return true;
    }

    bool robotBlock(BlockType t)
    {
        return t == B_PLAN || t == B_CHARGE || t == B_QUIT || t == B_SWITCH || t == B_LOC_CABIN || t == B_LOC_XY;
    }

    bool liftBlock(BlockType t)
    {
        return t == B_PING || t == B_CALL || t == B_FREE || t == B_OPEN || t == B_CLOSE;
    }

    // Kiểm tra trước cả kịch bản: bản đồ / plan có trên robot không (theo thứ tự đổi bản đồ trong kịch bản)
    bool checkScript(const Script &s)
    {
        setStep("Kiểm tra kịch bản '%s'", s.name);
        bool need_robot = false, need_lift = false;
        for (int i = 0; i < s.count; i++)
        {
            need_robot = need_robot || robotBlock(s.b[i].t);
            need_lift = need_lift || liftBlock(s.b[i].t);
        }
        if (need_lift && !Lift::radioOk())
            return fail("LoRa chưa sẵn sàng");
        if (!need_robot)
            return true;
        if (Mode::liftOnly())
            return fail("kịch bản có khối robot mà đang ở chế độ CHỈ THANG (tắt ở mục Cấu hình)");
        if (!Net::isUp())
            return fail("chưa có mạng tới robot (%s)", Net::linkName());
        if (!robot.loggedIn() && !robot.login())
            return fail("không đăng nhập được robot");
        char map_id[40], map_name[64], id[40];
        if (!robot.currentMap(map_id, sizeof(map_id), map_name, sizeof(map_name)))
            return fail("không đọc được bản đồ hiện tại");
        for (int i = 0; i < s.count; i++)
        {
            const Block &b = s.b[i];
            if (b.t == B_SWITCH)
            {
                int r = robot.findMapId(b.a, map_id, sizeof(map_id));
                if (r <= 0)
                {
                    g_sfailed = i;
                    return fail("khối %d: %s bản đồ '%s'", i + 1, r == 0 ? "robot không có" : "không đọc được", b.a);
                }
                std::snprintf(map_name, sizeof(map_name), "%s", b.a);
            }
            else if (b.t == B_PLAN)
            {
                if (b.m[0] && std::strcmp(b.m, map_name) != 0)
                {
                    g_sfailed = i;
                    return fail("khối %d: plan '%s' ghi bản đồ '%s' nhưng lúc đó robot ở '%s' – thiếu / sai khối Đổi bản đồ?",
                                i + 1, b.a, b.m, map_name);
                }
                int r = robot.findPlanId(map_id, b.a, id, sizeof(id));
                if (r <= 0)
                {
                    g_sfailed = i;
                    return fail("khối %d: bản đồ '%s' %s plan '%s'", i + 1, map_name, r == 0 ? "không có" : "không đọc được",
                                b.a);
                }
            }
            else if (b.t == B_LOC_CABIN && !floorByName(map_name))
            {
                g_sfailed = i;
                return fail("khối %d: bản đồ '%s' chưa có vị trí cabin trong Cấu hình", i + 1, map_name);
            }
        }
        logf("  ✔ Kịch bản hợp lệ (%d khối)", s.count);
        return true;
    }

    bool execBlock(const Block &b)
    {
        Request q{};
        int code;
        switch (b.t)
        {
        case B_PLAN:
        {
            if (b.m[0])
            {
                char cur[40], cur_name[64];
                if (!robot.currentMap(cur, sizeof(cur), cur_name, sizeof(cur_name)))
                    return fail("không đọc được bản đồ hiện tại");
                if (std::strcmp(cur_name, b.m) != 0)
                    return fail("robot đang ở bản đồ '%s', plan '%s' cần bản đồ '%s'", cur_name, b.a, b.m);
            }
            g_door_zone = Lift::holdingDoor(); // đang giữ cửa → robot có thể đi qua cửa thang
            if (b.mode > 1 && g_door_zone)
                return fail("không chạy plan DỌN '%s' khi đang giữ cửa thang – thêm khối Nhả thang trước", b.a);
            bool ok = jobRunPlan(b.a, b.mode ? b.mode : TASK_MODE, b.power ? b.power : CLEAN_INTENSITY,
                                 b.to ? b.to : PLAN_TIMEOUT_S);
            if (ok)
                g_door_zone = false;
            return ok;
        }
        case B_CHARGE:
            code = robot.action(3);
            return code == 200 || fail("robot không nhận lệnh về sạc (code %d)", code);
        case B_QUIT:
            code = robot.quitNoReturn();
            return code == 200 || fail("robot không nhận lệnh dừng (code %d)", code);
        case B_SWITCH:
            return jobSwitchMap(b.a);
        case B_LOC_CABIN:
            q.use_cfg = true;
            return jobLocate(q);
        case B_LOC_XY:
            q.use_cfg = false;
            q.x = b.x;
            q.y = b.y;
            q.yaw = b.yaw;
            return jobLocate(q);
        case B_PING:
            return liftCommand(LIFT_CMD_PING);
        case B_CALL:
            if (Lift::holdingDoor())
            {
                logf("  Đang giữ cửa → thôi giữ trước khi gọi tầng mới");
                Lift::holdDoor(false);
            }
            return jobLiftCall(b.n);
        case B_FREE:
            return jobLiftFree();
        case B_HOLD:
            Lift::holdDoor(true);
            return true;
        case B_RELEASE:
            Lift::holdDoor(false);
            return true;
        case B_OPEN:
            return liftCommand(LIFT_CMD_OPEN);
        case B_CLOSE:
            return liftCommand(LIFT_CMD_CLOSE);
        case B_WAIT:
            logf("  Chờ %d s", b.n);
            return waitS(b.n);
        case B_PAUSE:
            logf("⏸ Chờ bấm 'Tiếp tục' (web) hoặc gõ 'tiep'");
            return waitContinue();
        case B_LOG:
            logf("📝 %s", b.a);
            return true;
        }
        return fail("khối không rõ");
    }

    bool runScript(bool step_mode)
    {
        const Script &s = g_script;
        logf("Kịch bản '%s': %d khối%s", s.name, s.count, step_mode ? " – chạy TỪNG KHỐI" : "");
        if (Net::isUp() && robot.loggedIn())
            robot.markOldMessages();
        if (!checkScript(s))
            return false;
        char desc[96];
        for (int i = 0; i < s.count; i++)
        {
            g_sblock = i;
            Scripts::describe(s.b[i], desc, sizeof(desc));
            setStep("Khối %d/%d: %s", i + 1, s.count, desc);
            if (stopped() || !execBlock(s.b[i]))
            {
                g_sfailed = i;
                return false;
            }
            if (step_mode && i + 1 < s.count)
            {
                logf("⏸ Xong khối %d/%d – bấm 'Tiếp tục' để chạy khối %d", i + 1, s.count, i + 2);
                if (!waitContinue())
                {
                    g_sfailed = i + 1;
                    return false;
                }
            }
        }
        g_sblock = s.count;
        return true;
    }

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
        if (src < 0 || dst < 0 || src >= Floors::count() || dst >= Floors::count() || src == dst)
        {
            logf("Chỉ số tầng không hợp lệ (0..%d, khác nhau)", Floors::count() - 1);
            return false;
        }
        if (Floors::list[src].lift_floor == FLOOR_UNSET || Floors::list[dst].lift_floor == FLOOR_UNSET)
        {
            logf("Chưa điền tầng thang cho '%s' / '%s' trong Cấu hình", Floors::list[src].name, Floors::list[dst].name);
            return false;
        }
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
        if (r->src < 0 || r->dst < 0 || r->src >= Floors::count() || r->dst >= Floors::count() || r->src == r->dst)
        {
            logf("Lộ trình '%s': src/dst sai trong Cấu hình (0..%d, khác nhau)", name, Floors::count() - 1);
            return false;
        }
        if (Floors::list[r->src].lift_floor == FLOOR_UNSET || Floors::list[r->dst].lift_floor == FLOOR_UNSET)
        {
            logf("Chưa điền tầng thang cho '%s' / '%s' trong Cấu hình", Floors::list[r->src].name, Floors::list[r->dst].name);
            return false;
        }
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
