// Chuyến thang máy và lộ trình đầy đủ
#include "TripInternal.h"

#include <cstring>

#include "config.h"
#include "Floors.h"
#include "Lift.h"
#include "Log.h"
#include "Net.h"
#include "RobotApi.h"

namespace TripImpl
{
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

    // ---------------- Kiểm tra cặp tầng đi / đến ----------------
    bool validPair(int src, int dst)
    {
        return src >= 0 && dst >= 0 && src < Floors::count() && dst < Floors::count() && src != dst;
    }

    bool liftFloorsSet(int src, int dst)
    {
        const FloorCfg &a = Floors::list[src], &b = Floors::list[dst];
        if (a.lift_floor != FLOOR_UNSET && b.lift_floor != FLOOR_UNSET)
            return true;
        logf("Chưa điền tầng thang cho '%s' / '%s' trong Cấu hình", a.name, b.name);
        return false;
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
} // namespace TripImpl
