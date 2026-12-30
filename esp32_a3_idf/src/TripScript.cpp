// Chạy kịch bản ghép khối
#include "TripInternal.h"

#include <cstdio>
#include <cstring>

#include "Lift.h"
#include "Log.h"
#include "Mode.h"
#include "Net.h"
#include "RobotApi.h"

namespace TripImpl
{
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
        {
            bool was_holding = Lift::holdingDoor(); // đang giữ cửa = robot vừa vào cabin
            if (was_holding) {
                logf("  Đang giữ cửa → thôi giữ, gọi tầng mới rồi đóng cửa");
                Lift::holdDoor(false);
            }
            return jobLiftCall(b.n, was_holding && LIFT_CLOSE_AFTER_CALL);
        }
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
} // namespace TripImpl
