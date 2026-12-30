// Thao tác robot của task Trip: chạy plan, chặn về sạc, đổi bản đồ, định vị
#include "TripInternal.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "Floors.h"
#include "Log.h"
#include "RobotApi.h"
#include "Text.h"

namespace TripImpl
{
    bool isReturnMsg(const RobotMsg &m)
    {
        char t[96];
        lowerCopy(t, sizeof(t), m.text);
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
            if (!returning && nowMs() - t0 > CANCEL_RETURN_GRACE_MS)
                return true; // không có chuyến về sạc nào
            sleepMs(ROBOT_POLL_MS);
        }
        return fail("không hủy được chuyến về sạc sau %d s – bấm EMG / hủy trên web", CANCEL_RETURN_TIMEOUT_S);
    }

    // Chạy plan 1 lần, tới khi robot báo xong (4040 / muốn về sạc / hết chạy) và đã chặn về sạc
    bool runPlanOnce(const char *plan_id, const char *name, bool allow_5006, int mode, int power, int timeout_s,
                        float &ex, float &ey, int &end_r)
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
            if (end_r == 2 && was_running) {
                end_r = robot.planPoint(plan_id, false, ex, ey); // Đọc điểm cuối trong lúc robot đang đi
            }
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
    bool runPlan(const char *plan_id, const char *name, bool allow_5006, int mode, int power, int timeout_s)
    {
        float ex = 0, ey = 0;
        int end_r = mode == TASK_MODE ? 2 : 0; // 2 = chưa đọc điểm cuối, 1 = có, 0 = không kiểm tra, <0 = lỗi

        for (int attempt = 0;; attempt++)
        {
            if (!runPlanOnce(plan_id, name, allow_5006, mode, power, timeout_s, ex, ey, end_r))
                return false;
            if (end_r == 2) // plan xong trước khi kịp đọc
                end_r = robot.planPoint(plan_id, false, ex, ey);
            if (end_r < 0)
                logf(" ⚠ Không đọc được điểm cuối plan %s – không kiểm tra robot đã tới chưa", name);
            if (end_r <= 0) 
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
            lowerCopy(low, sizeof(low), msg);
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

    bool jobRunPlan(const char *name, int mode, int power, int timeout_s, const char *need_map)
    {
        setStep("Chạy plan '%s'", name);
        char map_id[40], map_name[64], plan_id[40];
        if (!robot.currentMap(map_id, sizeof(map_id), map_name, sizeof(map_name)))
            return fail("không đọc được bản đồ hiện tại");
        if (need_map[0] && std::strcmp(map_name, need_map) != 0) {
            return fail("robot đang ở bản đồ '%s', plan '%s' cần bản đồ  '%s'", map_name, name, need_map);
        }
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
} // namespace TripImpl
