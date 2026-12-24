#include "Web.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "config.h"
#include "Console.h"
#include "Lift.h"
#include "Log.h"
#include "Net.h"
#include "RobotApi.h"
#include "Scripts.h"
#include "WebUi.h"
#include "Trip.h"
#include "esp_http_server.h"

namespace
{
    // ---------------- JSON ----------------
    struct Out
    {
        char *buf;
        int n, len = 0;
        void add(const char *fmt, ...)
        {
            if (len >= n - 1)
                return;
            va_list ap;
            va_start(ap, fmt);
            int k = std::vsnprintf(buf + len, n - len, fmt, ap);
            va_end(ap);
            len = k < 0 ? len : (len + k < n ? len + k : n - 1);
        }
        void str(const char *s) // chuỗi JSON có escape
        {
            add("\"");
            for (; *s && len < n - 8; s++)
            {
                unsigned char c = *s;
                if (c == '"' || c == '\\')
                    add("\\%c", c);
                else if (c < 0x20)
                    add("\\u%04x", c);
                else
                    buf[len++] = c;
            }
            buf[len] = 0;
            add("\"");
        }
    };

    esp_err_t sendJson(httpd_req_t *req, const char *s, int len)
    {
        httpd_resp_set_type(req, "application/json");
        httpd_resp_set_hdr(req, "Cache-Control", "no-store");
        return httpd_resp_send(req, s, len);
    }

    // "/" và "/blocks" cùng 1 trang (trang tự mở mục Kịch bản khi đường dẫn là /blocks)
    esp_err_t onPage(httpd_req_t *req)
    {
        httpd_resp_set_type(req, "text/html; charset=utf-8");
        return httpd_resp_send(req, UI_PAGE, sizeof(UI_PAGE) - 1);
    }

    esp_err_t onState(httpd_req_t *req)
    {
        static char buf[3072];
        Out o{buf, sizeof(buf)};
        LiftStatus s = Lift::status();
        o.add("{\"net\":%s,\"link\":", Net::isUp() ? "true" : "false");
        o.str(Net::linkName());
        o.add(",\"ip\":");
        o.str(Net::ip());
        o.add(",\"webIp\":");
        o.str(Net::webIp());
        o.add(",\"login\":%s", robot.loggedIn() ? "true" : "false");
        o.add(",\"lift\":{\"radio\":%s,\"valid\":%s,\"alive\":%s,\"floor\":%d,\"rssi\":%d,\"motion\":",
              Lift::radioOk() ? "true" : "false", s.valid ? "true" : "false", Lift::alive() ? "true" : "false",
              s.floor, s.rssi);
        o.str(Lift::motionText(s.motion));
        o.add(",\"door\":");
        o.str(Lift::doorText(s.door));
        o.add(",\"age\":%lld,\"errs\":[", s.valid ? (long long)(nowMs() - s.status_ms) : -1LL);
        {
            LiftError e[4];
            int n = Lift::errorsSince(0, e, 4);
            for (int i = 0; i < n; i++)
            {
                o.add("%s{\"code\":", i ? "," : "");
                o.str(e[i].code);
                o.add(",\"text\":");
                o.str(Lift::errorText(e[i].code));
                o.add(",\"ago\":%lld}", (long long)((nowMs() - e[i].at_ms) / 1000));
            }
        }
        o.add("]},\"jobSeq\":%lu,\"lastOk\":%s", (unsigned long)Trip::jobSeq(), Trip::lastOk() ? "true" : "false");
        o.add(",\"hold\":%s,\"active\":%s,\"step\":", Lift::holdingDoor() ? "true" : "false",
              Trip::active() ? "true" : "false");
        o.str(Trip::step());
        o.add(",\"floors\":[");
        for (int i = 0; i < FLOOR_COUNT; i++)
        {
            o.add("%s{\"name\":", i ? "," : "");
            o.str(FLOORS[i].name);
            o.add(",\"lift\":%d}", FLOORS[i].lift_floor);
        }
        o.add("],\"routes\":[");
        for (int i = 0; i < ROUTE_COUNT; i++)
        {
            const RouteCfg &r = ROUTES[i];
            char desc[200];
            bool ok = r.src >= 0 && r.dst >= 0 && r.src < FLOOR_COUNT && r.dst < FLOOR_COUNT;
            std::snprintf(desc, sizeof(desc), "%s%s%s → %s%s%s", r.plan_before[0] ? r.plan_before : "",
                          r.plan_before[0] ? " → " : "", ok ? FLOORS[r.src].name : "?", ok ? FLOORS[r.dst].name : "?",
                          r.plan_after[0] ? " → " : "", r.plan_after);
            o.add("%s{\"name\":", i ? "," : "");
            o.str(r.name);
            o.add(",\"desc\":");
            o.str(desc);
            o.add("}");
        }
        ScriptState ss = Trip::scriptState();
        o.add("],\"script\":{\"active\":%s,\"ran\":%s,\"block\":%d,\"count\":%d,\"waiting\":%s,\"failed\":%d,"
              "\"name\":",
              ss.active ? "true" : "false", ss.ran ? "true" : "false", ss.block, ss.count, ss.waiting ? "true" : "false",
              ss.failed);
        o.str(ss.name);
        {
            char rc[96], lc[96];
            int queued = 0;
            Console::busy(rc, sizeof(rc), lc, sizeof(lc), queued);
            o.add("},\"cmd\":");
            o.str(rc);
            o.add(",\"liftCmd\":");
            o.str(lc);
            o.add(",\"queued\":%d", queued);
        }
        o.add("}");
        return sendJson(req, buf, o.len);
    }

    esp_err_t onLog(httpd_req_t *req)
    {
        static char buf[12288];
        char qs[32], val[16];
        uint32_t since = 0;
        if (httpd_req_get_url_query_str(req, qs, sizeof(qs)) == ESP_OK &&
            httpd_query_key_value(qs, "since", val, sizeof(val)) == ESP_OK)
            since = std::strtoul(val, nullptr, 10);
        uint32_t next = LogBuf::next(), oldest = LogBuf::oldest();
        if (since > next)
            since = 0; // ESP32 vừa khởi động lại
        if (since < oldest)
            since = oldest;
        Out o{buf, sizeof(buf)};
        o.add("{\"lines\":[");
        char line[200];
        uint32_t seq = since;
        bool first = true;
        for (; seq < next && o.len < int(sizeof(buf)) - 600; seq++)
        {
            if (!LogBuf::read(seq, line, sizeof(line)))
                continue;
            if (!first)
                o.add(",");
            o.str(line);
            first = false;
        }
        o.add("],\"next\":%lu}", (unsigned long)seq);
        return sendJson(req, buf, o.len);
    }

    // Đọc body vào buf (tối đa n-1 byte). Trả độ dài, -1 nếu lỗi / quá lớn.
    int readBody(httpd_req_t *req, char *buf, int n)
    {
        if (req->content_len >= size_t(n))
            return -1;
        int got = 0, len = int(req->content_len);
        while (got < len)
        {
            int r = httpd_req_recv(req, buf + got, len - got);
            if (r <= 0)
                return -1;
            got += r;
        }
        buf[got] = 0;
        return got;
    }

    esp_err_t sendErr(httpd_req_t *req, const char *msg)
    {
        httpd_resp_set_status(req, "400 Bad Request");
        httpd_resp_set_type(req, "text/plain; charset=utf-8");
        return httpd_resp_sendstr(req, msg);
    }

    char g_big[SCRIPT_STORE_MAX + 64]; // body lớn (httpd chỉ có 1 task → dùng chung)

    esp_err_t onScriptsGet(httpd_req_t *req)
    {
        int len = Scripts::load(g_big, sizeof(g_big));
        return sendJson(req, g_big, len);
    }

    esp_err_t onScriptsSave(httpd_req_t *req)
    {
        int len = readBody(req, g_big, sizeof(g_big));
        if (len < 0)
            return sendErr(req, "Kịch bản quá lớn");
        char err[128];
        if (!Scripts::save(g_big, len, err, sizeof(err)))
            return sendErr(req, err);
        return httpd_resp_sendstr(req, "ok");
    }

    // {"name":"…","step":false,"blocks":[…]} – chạy nội dung đang soạn (không cần lưu trước)
    esp_err_t onScriptRun(httpd_req_t *req)
    {
        int len = readBody(req, g_big, sizeof(g_big));
        if (len < 0)
            return sendErr(req, "Kịch bản quá lớn");
        JsonDocument d;
        if (deserializeJson(d, g_big, len))
            return sendErr(req, "JSON sai");
        static Script s;
        char err[128];
        std::snprintf(s.name, sizeof(s.name), "%s", (const char *)(d["name"] | "kịch bản"));
        if (!Scripts::parse(d["blocks"].as<JsonArrayConst>(), s, err, sizeof(err)))
            return sendErr(req, err);
        if (Trip::active())
            return sendErr(req, "ESP32 đang chạy việc khác – bấm DỪNG hoặc chờ xong");
        if (!Trip::runScript(s, d["step"] | false))
            return sendErr(req, "Không bắt đầu được – xem log");
        return httpd_resp_sendstr(req, "ok");
    }

    esp_err_t onScriptCont(httpd_req_t *req)
    {
        Trip::scriptContinue();
        return httpd_resp_sendstr(req, "ok");
    }

    // Tên bản đồ + plan trên robot (cho ô gợi ý ở trang ghép khối)
    esp_err_t onRobotNames(httpd_req_t *req)
    {
        static char buf[4096];
        Out o{buf, sizeof(buf)};
        if (!Net::isUp())
            return sendErr(req, "Chưa có mạng tới robot");
        if (Trip::active())
            return sendErr(req, "Đang chạy chuyến / lộ trình – tải tên sau khi xong");
        RobotApi::markQuickTask(); // robot không trả lời → báo lỗi sau vài giây, không treo web
        char cur[40] = "", cur_name[64] = "";
        robot.currentMap(cur, sizeof(cur), cur_name, sizeof(cur_name));
        JsonDocument f = RobotApi::baseFilter();
        JsonObject it = f["data"].add<JsonObject>();
        it["mapId"] = true;
        it["mapName"] = true;
        JsonDocument maps;
        int code = robot.get("/map/maps", maps, &f);
        if (code != 200)
            return sendErr(req, "Không đọc được danh sách bản đồ");
        o.add("{\"current\":");
        o.str(cur_name);
        o.add(",\"maps\":[");
        bool first = true;
        for (JsonObject m : maps["data"].as<JsonArray>())
        {
            o.add("%s{\"name\":", first ? "" : ",");
            first = false;
            o.str(m["mapName"] | "");
            o.add(",\"plans\":[");
            char path[96];
            std::snprintf(path, sizeof(path), "/map/plans?mapId=%s", (const char *)(m["mapId"] | ""));
            JsonDocument pf = RobotApi::baseFilter();
            pf["data"].add<JsonObject>()["planName"] = true;
            JsonDocument pl;
            if (robot.get(path, pl, &pf) == 200)
            {
                bool f2 = true;
                for (JsonObject p : pl["data"].as<JsonArray>())
                {
                    if (!f2)
                        o.add(",");
                    f2 = false;
                    o.str(p["planName"] | "");
                }
            }
            o.add("]}");
        }
        o.add("]}");
        return sendJson(req, buf, o.len);
    }

    esp_err_t onCmd(httpd_req_t *req)
    {
        char line[96];
        int n = req->content_len < int(sizeof(line)) - 1 ? req->content_len : int(sizeof(line)) - 1;
        int got = 0;
        while (got < n)
        {
            int r = httpd_req_recv(req, line + got, n - got);
            if (r <= 0)
                return ESP_FAIL;
            got += r;
        }
        line[got] = 0;
        for (int i = got - 1; i >= 0 && (line[i] == ' ' || line[i] == '\n' || line[i] == '\r'); i--)
            line[i] = 0;
        if (!Console::exec(line))
        {
            httpd_resp_set_status(req, "503 Service Unavailable");
            httpd_resp_set_type(req, "text/plain; charset=utf-8");
            return httpd_resp_sendstr(req, "ESP32 còn lệnh trước chưa xong – chờ chút rồi bấm lại");
        }
        return httpd_resp_sendstr(req, "ok");
    }
} // namespace

namespace Web
{
    bool begin()
    {
        httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
        cfg.stack_size = 8192;
        cfg.lru_purge_enable = true;
        cfg.max_uri_handlers = 16;
        httpd_handle_t h = nullptr;
        if (httpd_start(&h, &cfg) != ESP_OK)
        {
            logf("Web: không khởi động được server");
            return false;
        }
        const httpd_uri_t uris[] = {
            {"/", HTTP_GET, onPage, nullptr},
            {"/api/state", HTTP_GET, onState, nullptr},
            {"/api/log", HTTP_GET, onLog, nullptr},
            {"/api/cmd", HTTP_POST, onCmd, nullptr},
            {"/blocks", HTTP_GET, onPage, nullptr},
            {"/api/scripts", HTTP_GET, onScriptsGet, nullptr},
            {"/api/scripts", HTTP_POST, onScriptsSave, nullptr},
            {"/api/script/run", HTTP_POST, onScriptRun, nullptr},
            {"/api/script/cont", HTTP_POST, onScriptCont, nullptr},
            {"/api/robot/names", HTTP_GET, onRobotNames, nullptr},
        };
        for (const auto &u : uris)
            httpd_register_uri_handler(h, &u);
        logf("Web: đã chạy (cổng 80)");
        return true;
    }
} // namespace Web
