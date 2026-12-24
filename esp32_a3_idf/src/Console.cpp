#include "Console.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "config.h"
#include "Mode.h"
#include "Lift.h"
#include "Log.h"
#include "Net.h"
#include "RobotApi.h"
#include "Scripts.h"
#include "Trip.h"
#include "driver/uart.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

namespace
{
    constexpr int CMD_LEN = 96;
    QueueHandle_t g_cmds;     // lệnh chung (robot, kịch bản…)
    QueueHandle_t g_lift_cmds; // lệnh thang lẻ: chạy riêng, không phải chờ sau lệnh gọi robot
    char g_running[2][CMD_LEN] = {};
    portMUX_TYPE g_run_mux = portMUX_INITIALIZER_UNLOCKED;

    bool isLiftCmd(const char *line)
    {
        static const char *const L[] = {"ping", "call", "open", "close", "clear"};
        for (const char *w : L)
        {
            size_t n = std::strlen(w);
            if (!std::strncmp(line, w, n) && (line[n] == 0 || line[n] == ' '))
                return true;
        }
        return false;
    }

    void help()
    {
        std::printf(
            "\n---------------- Lệnh ----------------\n"
            " status              trạng thái mạng, robot, thang, chuyến\n"
            " chithang [on|off]   chế độ Chỉ thang: robot do neofleet điều khiển, ESP32 không gọi robot\n"
            " floors              kiểm tra bản đồ/plan trong Cấu hình có trên robot (chỉ số dùng cho 'trip')\n"
            " kichban             danh sách kịch bản ghép khối (tạo trên web /blocks)\n"
            " kichban <tên>       chạy kịch bản   |  tungkhoi <tên>  chạy từng khối  |  tiep  khối tiếp theo\n"
            " routes              danh sách lộ trình trong Cấu hình\n"
            " route <tên>         chạy cả lộ trình: plan tới thang → đi thang → plan tầng đích (ROBOT DI CHUYỂN)\n"
            " trip <src> <dst>    chạy chuyến thang, vd: trip 0 1\n"
            " stop                dừng chuyến đang chạy (robot quit)\n"
            " release             thôi giữ cửa thang\n"
            " --- thang từng bước (chỉ LoRa, robot không chạy; 'stop' để dừng) ---\n"
            " goithang <tầng>     ping → gọi thang → chờ tới tầng, mở cửa → GIỮ CỬA\n"
            " nhathang            thôi giữ cửa → đóng cửa\n"
            " --- thang (LoRa, gửi 1 lệnh lẻ) ---\n"
            " ping | call <tầng> | open | close | clear | hold\n"
            " --- robot (API) ---\n"
            " maps                danh sách bản đồ (▶ = đang dùng)\n"
            " plans [bản đồ]      danh sách plan (mặc định: bản đồ đang dùng)\n"
            " switch <bản đồ>     đổi bản đồ, chờ robot tự định vị        – PUT /robot/robotMap\n"
            " locate              định vị tại vị trí cabin trong Cấu hình – POST /robot/initPoint\n"
            " locate <x> <y> <°>  định vị tại toạ độ tự chọn\n"
            " run <plan>          chạy plan trên bản đồ hiện tại, chặn về sạc (ROBOT DI CHUYỂN)\n"
            " quit | charge | login | log on|off\n"
            " reboot\n"
            "--------------------------------------\n");
    }

    void floors()
    {
        if (!Net::isUp() || !robot.loggedIn())
        {
            logf("Chưa có mạng / chưa đăng nhập robot – chưa tra được bản đồ, plan");
            return;
        }
        Trip::checkFloors();
    }

    void status()
    {
        logf("Mạng (%s): %s %s", Net::linkName(), Net::isUp() ? "OK, IP" : "CHƯA CÓ", Net::ip());
        if (Net::isUp())
        {
            char map[40] = "", name[64] = "";
            if (robot.currentMap(map, sizeof(map), name, sizeof(name)))
            {
                int run = robot.running();
                logf("Robot %s: bản đồ '%s', %s", ROBOT_HOST, name,
                     run > 0 ? "đang chạy plan" : run == 0 ? "không chạy plan"
                                                           : "không rõ trạng thái plan");
            }
            else
            {
                logf("Robot %s: không đọc được", ROBOT_HOST);
            }
        }
        Lift::printStatus();
        LiftError e[4];
        int n = Lift::errorsSince(0, e, 4);
        for (int i = 0; i < n; i++)
            logf("  lỗi thang %lld s trước: %s %s", (nowMs() - e[i].at_ms) / 1000, e[i].code, Lift::errorText(e[i].code));
        logf("Giữ cửa: %s. Chuyến: %s", Lift::holdingDoor() ? "CÓ" : "không", Trip::step());
    }

    void liftCmd(int8_t p)
    {
        char pb[24];
        LiftResult r = Lift::command(p);
        logf("Thang: %s → %s", Lift::paramText(p, pb, sizeof(pb)), Lift::resultText(r));
    }

    void plans(const char *map_name)
    {
        char id[40], name[64];
        if (map_name[0])
        {
            if (robot.findMapId(map_name, id, sizeof(id)) <= 0)
                return;
            std::snprintf(name, sizeof(name), "%s", map_name);
        }
        else if (!robot.currentMap(id, sizeof(id), name, sizeof(name)))
        {
            logf("Không đọc được bản đồ hiện tại");
            return;
        }
        logf("Plan trên bản đồ '%s':", name);
        robot.listPlans(id);
    }

    void handle(char *line)
    {
        // rest = phần sau tên lệnh, giữ nguyên dấu cách (cho tên bản đồ / plan có dấu cách)
        char rest[96] = "";
        {
            const char *p = line;
            while (*p == ' ' || *p == '\t')
                p++;
            while (*p && *p != ' ' && *p != '\t')
                p++;
            while (*p == ' ' || *p == '\t')
                p++;
            std::snprintf(rest, sizeof(rest), "%s", p);
            for (int i = int(std::strlen(rest)) - 1; i >= 0 && (rest[i] == ' ' || rest[i] == '\t'); i--)
                rest[i] = 0;
        }
        char *cmd = std::strtok(line, " \t");
        if (!cmd)
            return;
        char *a1 = std::strtok(nullptr, " \t");
        char *a2 = std::strtok(nullptr, " \t");
        char *a3 = std::strtok(nullptr, " \t");

        if (!std::strcmp(cmd, "help") || !std::strcmp(cmd, "h"))
            help();
        else if (!std::strcmp(cmd, "status") || !std::strcmp(cmd, "s"))
            status();
        else if (!std::strcmp(cmd, "floors"))
            floors();
        else if (!std::strcmp(cmd, "trip"))
        {
            if (!a1 || !a2)
                logf("Cú pháp: trip <src> <dst>  (xem 'floors')");
            else
                Trip::start(std::atoi(a1), std::atoi(a2));
        }
        else if (!std::strcmp(cmd, "kichban") || !std::strcmp(cmd, "tungkhoi"))
        {
            if (!rest[0])
                Scripts::list();
            else
                Trip::runScriptByName(rest, cmd[0] == 't');
        }
        else if (!std::strcmp(cmd, "tiep"))
            Trip::scriptContinue();
        else if (!std::strcmp(cmd, "routes"))
            Trip::listRoutes();
        else if (!std::strcmp(cmd, "route"))
        {
            if (!rest[0])
                logf("Cú pháp: route <tên>   (xem 'routes')");
            else
                Trip::route(rest);
        }
        else if (!std::strcmp(cmd, "stop"))
            Trip::stop();
        else if (!std::strcmp(cmd, "goithang"))
        {
            int f = a1 ? std::atoi(a1) : 0;
            if (!a1 || f < -20 || f > 100)
                logf("Cú pháp: goithang <tầng>   (số tầng thật của thang, vd: goithang 3)");
            else
                Trip::liftCall(f);
        }
        else if (!std::strcmp(cmd, "nhathang"))
            Trip::liftFree();
        else if (!std::strcmp(cmd, "release"))
            Lift::holdDoor(false);
        else if (!std::strcmp(cmd, "hold"))
            Lift::holdDoor(true);
        else if (Trip::active() && (!std::strcmp(cmd, "ping") || !std::strcmp(cmd, "call") || !std::strcmp(cmd, "open") ||
                                    !std::strcmp(cmd, "close") || !std::strcmp(cmd, "clear") || !std::strcmp(cmd, "quit") ||
                                    !std::strcmp(cmd, "charge")))
            logf("Đang chạy chuyến – gõ 'stop' trước khi điều khiển tay");
        else if (!std::strcmp(cmd, "ping"))
            liftCmd(LIFT_CMD_PING);
        else if (!std::strcmp(cmd, "call"))
        {
            if (!a1)
                logf("Cú pháp: call <tầng>");
            else
                liftCmd(int8_t(std::atoi(a1)));
        }
        else if (!std::strcmp(cmd, "open"))
            liftCmd(LIFT_CMD_OPEN);
        else if (!std::strcmp(cmd, "close"))
            liftCmd(LIFT_CMD_CLOSE);
        else if (!std::strcmp(cmd, "clear"))
            liftCmd(LIFT_CMD_CLEAR);
        else if (!std::strcmp(cmd, "map"))
            status();
        else if (!std::strcmp(cmd, "maps"))
            robot.listMaps();
        else if (!std::strcmp(cmd, "plans"))
            plans(rest);
        else if (!std::strcmp(cmd, "switch"))
        {
            if (!rest[0])
                logf("Cú pháp: switch <tên bản đồ>   (xem 'maps')");
            else
                Trip::switchMapByName(rest);
        }
        else if (!std::strcmp(cmd, "run"))
        {
            if (!rest[0])
                logf("Cú pháp: run <tên plan>   (plan trên bản đồ hiện tại, xem 'plans')");
            else
                Trip::runPlanByName(rest);
        }
        else if (!std::strcmp(cmd, "locate"))
        {
            if (!a1)
                Trip::locate(true, 0, 0, 0);
            else if (!a2 || !a3)
                logf("Cú pháp: locate   hoặc   locate <x> <y> <hướng°>");
            else
                Trip::locate(false, std::strtof(a1, nullptr), std::strtof(a2, nullptr), std::strtof(a3, nullptr));
        }
        else if (!std::strcmp(cmd, "chithang"))
        {
            if (!a1)
                logf("Chế độ Chỉ thang: %s", Mode::liftOnly() ? "BẬT" : "TẮT");
            else if (Trip::active())
                logf("Đang chạy việc – đổi chế độ sau khi xong");
            else if (!Mode::setLiftOnly(std::strcmp(a1, "off") != 0))
                logf("Không lưu được chế độ vào NVS");
        }
        else if (!std::strcmp(cmd, "login"))
            robot.login();
        else if (!std::strcmp(cmd, "quit"))
            logf("quit(autoReturn=false) → code %d", robot.quitNoReturn());
        else if (!std::strcmp(cmd, "charge"))
            logf("task/action type=3 (về sạc) → code %d", robot.action(3));
        else if (!std::strcmp(cmd, "log"))
        {
            bool on = !a1 || std::strcmp(a1, "off") != 0;
            Trip::setRobotLog(on);
            logf("In log robot khi rảnh: %s", on ? "BẬT" : "TẮT");
        }
        else if (!std::strcmp(cmd, "reboot"))
            esp_restart();
        else
            logf("Không hiểu lệnh '%s' – gõ 'help'", cmd);
    }

    // Chạy lần lượt lệnh từ Serial và web
    // arg: 0 = hàng lệnh chung, 1 = hàng lệnh thang
    void execTask(void *arg)
    {
        int k = int(intptr_t(arg));
        QueueHandle_t qh = k ? g_lift_cmds : g_cmds;
        char line[CMD_LEN];
        RobotApi::markQuickTask(); // lệnh lẻ: robot không trả lời thì bỏ sau vài giây
        for (;;)
        {
            if (xQueueReceive(qh, line, portMAX_DELAY) != pdTRUE)
                continue;
            if (!k)
                RobotApi::cancel(false);
            logf("> %s", line);
            portENTER_CRITICAL(&g_run_mux);
            std::memcpy(g_running[k], line, CMD_LEN);
            portEXIT_CRITICAL(&g_run_mux);
            handle(line);
            portENTER_CRITICAL(&g_run_mux);
            g_running[k][0] = 0;
            portEXIT_CRITICAL(&g_run_mux);
        }
    }

    void consoleTask(void *)
    {
        char line[96];
        int len = 0;
        for (;;)
        {
            uint8_t c;
            if (uart_read_bytes(UART_NUM_0, &c, 1, portMAX_DELAY) != 1)
                continue;
            if (c == '\r' || c == '\n')
            {
                if (len)
                {
                    line[len] = 0;
                    Console::exec(line);
                    len = 0;
                }
            }
            else if ((c == 8 || c == 127) && len)
            {
                len--;
            }
            else if (c >= 32 && len + 1 < int(sizeof(line)))
            {
                line[len++] = char(c);
            }
        }
    }
} // namespace

namespace Console
{
    void begin()
    {
        g_cmds = xQueueCreate(3, CMD_LEN);
        g_lift_cmds = xQueueCreate(3, CMD_LEN);
        uart_driver_install(UART_NUM_0, 512, 0, 0, nullptr, 0);
        xTaskCreate(execTask, "cmd", 8192, (void *)0, 4, nullptr);
        xTaskCreate(execTask, "cmd_lift", 6144, (void *)1, 4, nullptr);
        xTaskCreate(consoleTask, "console", 3072, nullptr, 4, nullptr);
        help();
    }

    bool exec(const char *line)
    {
        char buf[CMD_LEN];
        std::snprintf(buf, sizeof(buf), "%s", line);
        if (!buf[0])
            return true;
        if (!std::strcmp(buf, "stop"))
        {
            // dừng ngay: xoá lệnh đang chờ, huỷ lần thử lại đang chạy, dừng chuyến
            logf("> stop");
            int dropped = int(uxQueueMessagesWaiting(g_cmds) + uxQueueMessagesWaiting(g_lift_cmds));
            xQueueReset(g_cmds);
            xQueueReset(g_lift_cmds);
            RobotApi::cancel(true);
            if (dropped)
                logf("Đã xoá %d lệnh đang chờ", dropped);
            if (Trip::active())
                Trip::stop();
            else if (!dropped && !g_running[0][0] && !g_running[1][0])
                logf("Không có việc nào đang chạy");
            return true;
        }
        bool lift = isLiftCmd(buf);
        {
            // bấm lại đúng lệnh đang chạy → bỏ qua, không xếp thêm
            bool same;
            portENTER_CRITICAL(&g_run_mux);
            same = !std::strcmp(g_running[lift ? 1 : 0], buf);
            portEXIT_CRITICAL(&g_run_mux);
            if (same)
            {
                logf("'%s' đang chạy – bỏ qua lần bấm trùng", buf);
                return false;
            }
        }
        if (xQueueSend(lift ? g_lift_cmds : g_cmds, buf, 0) != pdTRUE)
        {
            char cur[CMD_LEN];
            portENTER_CRITICAL(&g_run_mux);
            std::memcpy(cur, g_running[lift ? 1 : 0], CMD_LEN);
            portEXIT_CRITICAL(&g_run_mux);
            logf("Đang bận ('%s' chưa xong, còn lệnh chờ) – bỏ qua '%s'", cur, buf);
            return false;
        }
        return true;
    }

    void busy(char *robot_cmd, int n1, char *lift_cmd, int n2, int &queued)
    {
        portENTER_CRITICAL(&g_run_mux);
        std::snprintf(robot_cmd, n1, "%s", g_running[0]);
        std::snprintf(lift_cmd, n2, "%s", g_running[1]);
        portEXIT_CRITICAL(&g_run_mux);
        queued = int(uxQueueMessagesWaiting(g_cmds) + uxQueueMessagesWaiting(g_lift_cmds));
    }
} // namespace Console
