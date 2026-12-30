#include "RobotApi.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>

#include "config.h"
#include "Log.h"
#include "Mode.h"
#include "Text.h"
#include "esp_http_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

RobotApi robot;

namespace
{
    // Một bộ đệm phản hồi dùng chung, bảo vệ bằng khoá → không cấp phát lại liên tục.
    constexpr int BUF_SIZE = 32 * 1024; // /map/plans kèm toạ độ các điểm, vài KB mỗi plan
    char g_buf[BUF_SIZE];
    std::recursive_mutex g_lock;
    volatile bool g_cancel = false;
    TaskHandle_t g_quick[3] = {};

    bool quickTask()
    {
        TaskHandle_t me = xTaskGetCurrentTaskHandle();
        for (TaskHandle_t t : g_quick)
            if (t == me)
                return true;
        return false;
    }

    // Chờ ms, thoát sớm khi bị huỷ. Trả true nếu bị huỷ.
    bool waitOrCancel(int ms)
    {
        for (int t = 0; t < ms; t += 100)
        {
            if (g_cancel)
                return true;
            vTaskDelay(pdMS_TO_TICKS(100));
        }
        return g_cancel;
    }

    struct HttpCtx
    {
        int len = 0;
        bool overflow = false;
        char token[512] = "";
    };

    void copyCookieToken(const char *cookie, char *out, size_t n)
    {
        const char *key = "ally-fleet-tool-token=";
        const char *p = std::strstr(cookie, key);
        if (!p)
            return;
        p += std::strlen(key);
        size_t i = 0;
        while (p[i] && p[i] != ';' && i + 1 < n)
        {
            out[i] = p[i];
            i++;
        }
        out[i] = 0;
    }

    esp_err_t onHttp(esp_http_client_event_t *e)
    {
        auto *ctx = static_cast<HttpCtx *>(e->user_data);
        switch (e->event_id)
        {
        case HTTP_EVENT_ON_HEADER:
            if (strcasecmp(e->header_key, "x-token") == 0)
            {
                std::snprintf(ctx->token, sizeof(ctx->token), "%s", e->header_value);
            }
            else if (strcasecmp(e->header_key, "set-cookie") == 0 && !ctx->token[0])
            {
                copyCookieToken(e->header_value, ctx->token, sizeof(ctx->token));
            }
            break;
        case HTTP_EVENT_ON_DATA:
            if (ctx->len + e->data_len < BUF_SIZE)
            {
                std::memcpy(g_buf + ctx->len, e->data, e->data_len);
                ctx->len += e->data_len;
            }
            else
            {
                ctx->overflow = true;
            }
            break;
        default:
            break;
        }
        return ESP_OK;
    }

    bool tokenExpired(JsonDocument &doc)
    {
        int code = doc["code"] | 0;
        // 503 TOKEN EXPIRED, 504 BAD TOKEN,
        // 505: tài khoản vừa đăng nhập ở nơi khác (web, laptop…) → token của ESP32 bị huỷ
        if (code == 503 || code == 504 || code == 505)
            return true;
        const char *msg = doc["message"] | "";
        char low[64];
        lowerCopy(low, sizeof(low), msg);
        return std::strstr(low, "token") != nullptr;
    }

    const char *methodName(int m)
    {
        return m == HTTP_METHOD_POST ? "POST" : m == HTTP_METHOD_PUT ? "PUT"
                                                                     : "GET";
    }

    // Khoá nhận diện 1 dòng log robot: messageId, không có thì thời điểm + mã
    void messageKey(JsonObject m, char *key, size_t n)
    {
        const char *id = m["messageId"] | "";
        if (id[0])
            std::snprintf(key, n, "%s", id);
        else
            std::snprintf(key, n, "%s|%d", (const char *)(m["occurTime"] | ""), int(m["code"] | 0));
    }
} // namespace

JsonDocument RobotApi::baseFilter()
{
    JsonDocument f;
    f["code"] = true;
    f["message"] = true;
    f["generalMessage"] = true;
    return f;
}

void RobotApi::cancel(bool on) { g_cancel = on; }

void RobotApi::markQuickTask()
{
    TaskHandle_t me = xTaskGetCurrentTaskHandle();
    for (TaskHandle_t &t : g_quick)
        if (t == me)
            return;
    for (TaskHandle_t &t : g_quick)
        if (!t)
        {
            t = me;
            return;
        }
}

// Gửi 1 request, phản hồi nằm trong g_buf (kết thúc bằng 0). Trả độ dài, hoặc mã lỗi âm.
// retry_all = true (GET): thử lại với mọi lỗi mạng.
// retry_all = false (POST/PUT): chỉ thử lại khi KHÔNG kết nối được – request chắc chắn chưa tới robot,
// tránh gửi trùng lệnh như planIssued.
int RobotApi::perform(int method, const char *path, const char *body, bool retry_all, bool once)
{
    if (Mode::liftOnly())
    { // robot do neofleet điều khiển: không gửi gì cho robot, kể cả đăng nhập
        static int64_t last = -100000;
        if (!once && nowMs() - last > 10000)
        {
            last = nowMs();
            logf("  Chế độ CHỈ THANG: bỏ qua %s %s (ESP32 không gọi robot)", methodName(method), path);
        }
        token_[0] = 0;
        return API_NET_ERR;
    }
    const int budget_s = quickTask() ? QUICK_RETRY_SECONDS : NET_RETRY_SECONDS;
    char url[192];
    std::snprintf(url, sizeof(url), "http://%s:%d%s", ROBOT_HOST, ROBOT_PORT, path);
    int64_t t0 = nowMs();
    for (int attempt = 1;; attempt++)
    {
        HttpCtx ctx;
        esp_http_client_config_t cfg{};
        cfg.url = url;
        cfg.method = esp_http_client_method_t(method);
        cfg.timeout_ms = once ? 2500 : ROBOT_HTTP_TIMEOUT;
        cfg.event_handler = onHttp;
        cfg.user_data = &ctx;
        cfg.buffer_size = 2048;
        cfg.buffer_size_tx = 1024;
        cfg.disable_auto_redirect = true;
        esp_http_client_handle_t c = esp_http_client_init(&cfg);
        if (!c)
            return API_NET_ERR;
        if (token_[0])
            esp_http_client_set_header(c, "x-token", token_);
        if (body)
        {
            esp_http_client_set_header(c, "Content-Type", "application/json");
            esp_http_client_set_post_field(c, body, int(std::strlen(body)));
        }
        esp_err_t err = esp_http_client_perform(c);
        int status = esp_http_client_get_status_code(c);
        esp_http_client_cleanup(c);

        if (err == ESP_OK)
        {
            if (ctx.token[0] && std::strcmp(ctx.token, token_) != 0)
            { // server cấp token mới
                std::snprintf(token_, sizeof(token_), "%s", ctx.token);
                login_at_ = nowMs();
            }
            if (ctx.overflow)
            {
                logf("  %s %s: phản hồi lớn hơn %d byte", methodName(method), path, BUF_SIZE);
                return API_TOO_BIG;
            }
            g_buf[ctx.len] = 0;
            if (status >= 400 && ctx.len == 0)
                logf("  %s %s: HTTP %d", methodName(method), path, status);
            return ctx.len;
        }
        if (once)
            return API_NET_ERR; // việc nền: lần sau thử lại, không giữ khoá API
        bool not_sent = err == ESP_ERR_HTTP_CONNECT;
        bool retry = retry_all || not_sent;
        if (g_cancel)
        {
            logf("  %s %s: đã huỷ (DỪNG)", methodName(method), path);
            return API_NET_ERR;
        }
        if (!retry || nowMs() - t0 + 2000 > budget_s * 1000LL)
        {
            logf("  Lỗi mạng %s %s: %s", methodName(method), path, esp_err_to_name(err));
            return API_NET_ERR;
        }
        logf("  Lỗi mạng %s %s (lần %d): %s → thử lại sau 2s", methodName(method), path, attempt,
             esp_err_to_name(err));
        if (waitOrCancel(2000))
        {
            logf("  %s %s: đã huỷ (DỪNG)", methodName(method), path);
            return API_NET_ERR;
        }
    }
}

bool RobotApi::login()
{
    std::lock_guard<std::recursive_mutex> g(g_lock);
    JsonDocument b;
    b["account"] = ROBOT_ACCOUNT;
    b["password"] = ROBOT_PASSWORD;
    char body[160];
    serializeJson(b, body, sizeof(body));

    token_[0] = 0;
    const int tries = quickTask() ? 1 : 3; // lệnh lẻ: robot không trả lời thì báo luôn
    for (int attempt = 1; attempt <= tries; attempt++)
    {
        int n = perform(HTTP_METHOD_POST, "/user/login", body, false);
        if (n < 0)
        {
            if (g_cancel || waitOrCancel(2000))
                break;
            continue;
        }
        JsonDocument f = baseFilter();
        JsonDocument doc;
        if (deserializeJson(doc, g_buf, n, DeserializationOption::Filter(f)))
        {
            logf("Đăng nhập: phản hồi không phải JSON");
            return false;
        }
        if ((doc["code"] | 0) != 200)
        {
            logf("Đăng nhập thất bại (sai tài khoản/mật khẩu?): %s",
                 (const char *)(doc["generalMessage"] | (doc["message"] | "?")));
            return false;
        }
        if (!token_[0])
        { // perform() đã chép token từ header x-token / cookie
            logf("Đăng nhập OK nhưng không thấy token trong header");
            return false;
        }
        login_at_ = nowMs();
        logf("Đăng nhập robot OK");
        return true;
    }
    logf("Không đăng nhập được robot (%d lần)", tries);
    return false;
}

int RobotApi::request(int method, const char *path, const char *body, JsonDocument &out,
                      const JsonDocument *filter, bool passive)
{
    std::lock_guard<std::recursive_mutex> g(g_lock);
    if (passive && !token_[0])
        return API_NET_ERR; // đang nhường phiên cho web – không tự đăng nhập
    if (!token_[0] || (TOKEN_REFRESH_MIN && nowMs() - login_at_ > TOKEN_REFRESH_MIN * 60000LL))
    {
        if (token_[0])
            logf("  Token đã dùng %d phút → đăng nhập lại", TOKEN_REFRESH_MIN);
        login();
    }
    for (int attempt = 1; attempt <= 2; attempt++)
    {
        int n = perform(method, path, body, method == HTTP_METHOD_GET, passive);
        if (n < 0)
            return n;
        out.clear();
        DeserializationError e = filter ? deserializeJson(out, g_buf, n, DeserializationOption::Filter(*filter))
                                        : deserializeJson(out, g_buf, n);
        if (e)
        {
            logf("  %s %s: lỗi đọc JSON (%s)", methodName(method), path, e.c_str());
            return API_JSON_ERR;
        }
        if (tokenExpired(out) && passive)
        {
            // Việc nền (in log lúc rảnh) không giành lại phiên: robot chỉ có 1 tài khoản, giành lại thì
            // người đang dùng web bị đăng xuất. ESP32 sẽ đăng nhập lại khi có lệnh / chuyến cần đến robot.
            token_[0] = 0;
            logf("  Tài khoản '%s' đang được dùng ở nơi khác (web?) → ESP32 nhường phiên, tạm ngừng đọc log. "
                 "Sẽ tự đăng nhập lại khi có lệnh.", ROBOT_ACCOUNT);
            return out["code"] | 0;
        }
        if (tokenExpired(out) && attempt == 1)
        {
            if ((out["code"] | 0) == 505)
                logf("  ⚠ Tài khoản '%s' vừa đăng nhập ở nơi khác (web?) → ESP32 đăng nhập lại và gửi lại %s %s. "
                     "Nên dùng tài khoản riêng cho ESP32.", ROBOT_ACCOUNT, methodName(method), path);
            else
                logf("  Token hết hạn (%s) → đăng nhập lại và gửi lại %s %s", (const char *)(out["message"] | ""),
                     methodName(method), path);
            if (!login())
                return out["code"] | API_NET_ERR;
            continue;
        }
        int code = out["code"] | 0;
        if (code != 200)   // in nguyên văn phản hồi để biết robot từ chối vì sao
            logf("  %s %s → code %d: %.200s", methodName(method), path, code, g_buf);
        return code;
    }
    return out["code"] | 0;
}

int RobotApi::get(const char *path, JsonDocument &out, const JsonDocument *filter)
{
    return request(HTTP_METHOD_GET, path, nullptr, out, filter);
}
int RobotApi::post(const char *path, const char *body, JsonDocument &out, const JsonDocument *filter)
{
    return request(HTTP_METHOD_POST, path, body, out, filter);
}
int RobotApi::put(const char *path, const char *body, JsonDocument &out, const JsonDocument *filter)
{
    return request(HTTP_METHOD_PUT, path, body, out, filter);
}

// ---------------- API cấp cao ----------------
bool RobotApi::currentMap(char *map_id, size_t n, char *map_name, size_t name_n)
{
    JsonDocument f = baseFilter();
    f["data"]["mapId"] = true;
    f["data"]["mapName"] = true;
    JsonDocument d;
    if (get("/map/robotMap", d, &f) != 200)
        return false;
    std::snprintf(map_id, n, "%s", (const char *)(d["data"]["mapId"] | ""));
    if (map_name)
        std::snprintf(map_name, name_n, "%s", (const char *)(d["data"]["mapName"] | ""));
    return map_id[0] != 0;
}

// Tìm mapId theo tên bản đồ (GET /map/maps). Trả 1 = thấy, 0 = không có, <0 = lỗi API.
int RobotApi::findMapId(const char *map_name, char *map_id, size_t n)
{
    JsonDocument f = baseFilter();
    JsonObject item = f["data"].add<JsonObject>();
    item["mapId"] = true;
    item["mapName"] = true;
    JsonDocument d;
    int code = get("/map/maps", d, &f);
    if (code != 200)
        return code < 0 ? code : -code;
    for (JsonObject m : d["data"].as<JsonArray>())
    {
        if (std::strcmp(m["mapName"] | "", map_name) == 0)
        {
            std::snprintf(map_id, n, "%s", (const char *)(m["mapId"] | ""));
            return 1;
        }
    }
    logf("  Không thấy bản đồ '%s'. Robot có:", map_name);
    for (JsonObject m : d["data"].as<JsonArray>())
        logf("    - '%s'", (const char *)(m["mapName"] | "?"));
    return 0;
}

// In danh sách bản đồ (đánh dấu bản đồ đang dùng)
bool RobotApi::listMaps()
{
    char cur[40] = "";
    currentMap(cur, sizeof(cur));
    JsonDocument f = baseFilter();
    JsonObject item = f["data"].add<JsonObject>();
    item["mapId"] = true;
    item["mapName"] = true;
    item["floorNum"] = true;
    JsonDocument d;
    if (get("/map/maps", d, &f) != 200)
        return false;
    logf("Bản đồ trên robot:");
    for (JsonObject m : d["data"].as<JsonArray>())
    {
        const char *id = m["mapId"] | "";
        logf("  %s '%s' (floorNum %d, mapId %.8s…)", std::strcmp(id, cur) == 0 ? "▶" : " ",
             (const char *)(m["mapName"] | "?"), int(m["floorNum"] | 0), id);
    }
    return true;
}

// In danh sách plan của 1 bản đồ
bool RobotApi::listPlans(const char *map_id)
{
    char path[96];
    std::snprintf(path, sizeof(path), "/map/plans?mapId=%s", map_id);
    JsonDocument f = baseFilter();
    JsonObject item = f["data"].add<JsonObject>();
    item["planId"] = true;
    item["planName"] = true;
    item["planType"] = true;
    JsonDocument d;
    if (get(path, d, &f) != 200)
        return false;
    JsonArray list = d["data"].as<JsonArray>();
    if (list.size() == 0)
        logf("  (không có plan)");
    for (JsonObject pl : list)
        logf("  '%s' (planType %d, planId %.8s…)", (const char *)(pl["planName"] | "?"), int(pl["planType"] | -1),
             (const char *)(pl["planId"] | ""));
    return true;
}

// Tìm planId theo tên plan trên 1 bản đồ (GET /map/plans?mapId=). Trả 1 = thấy, 0 = không có, <0 = lỗi API.
int RobotApi::findPlanId(const char *map_id, const char *plan_name, char *plan_id, size_t n)
{   
    for (int i = 0; i < plan_cache_n_; i++) {
        if (!std::strcmp(plan_cache_[i].map, map_id) && !std::strcmp(plan_cache_[i].name, plan_name)) {
            return std::snprintf(plan_id, n, "%s", plan_cache_[i].id), 1;
        }
    }
    char path[96];
    std::snprintf(path, sizeof(path), "/map/plans?mapId=%s", map_id);
    JsonDocument f = baseFilter();
    JsonObject item = f["data"].add<JsonObject>();
    item["planId"] = true;
    item["planName"] = true;
    JsonDocument d;
    int code = get(path, d, &f);
    if (code != 200)
        return code < 0 ? code : -code;
    int found = 0;
    for (JsonObject p : d["data"].as<JsonArray>())
    {
        if (std::strcmp(p["planName"] | "", plan_name) != 0)
            continue;
        if (found++ == 0)
            std::snprintf(plan_id, n, "%s", (const char *)(p["planId"] | ""));
    }
    if (found > 1)
        logf("  ⚠ Có %d plan cùng tên '%s' → dùng plan đầu tiên", found, plan_name);
    if (found) {
        if (plan_cache_n_ < 16) {
            PlanCache &c = plan_cache_[plan_cache_n_++];
            std::snprintf(c.map, sizeof(c.map), "%s", map_id);
            std::snprintf(c.name, sizeof(c.name), "%s", plan_name);
            std::snprintf(c.id, sizeof(c.id), "%s", plan_id);
        }
        return 1;
    }
        
    logf("  Không thấy plan '%s'. Bản đồ này có:", plan_name);
    for (JsonObject p : d["data"].as<JsonArray>())
        logf("    - '%s'", (const char *)(p["planName"] | "?"));
    return 0;
}

int RobotApi::running()
{
    JsonDocument f = baseFilter();
    f["data"] = true;
    JsonDocument d;
    if (get("/map/plan/path/running", d, &f) != 200)
        return -1;
    JsonVariant v = d["data"];
    if (v.isNull())
        return 0;
    if (v.is<bool>())
        return v.as<bool>() ? 1 : 0;
    if (v.is<JsonArray>())
        return v.as<JsonArray>().size() ? 1 : 0;
    if (v.is<JsonObject>())
        return v.as<JsonObject>().size() ? 1 : 0;
    if (v.is<const char *>())
        return std::strlen(v.as<const char *>()) ? 1 : 0;
    return 1;
}

int RobotApi::quitNoReturn()
{
    JsonDocument f = baseFilter();
    JsonDocument d;
    return get("/task/quit?autoReturn=false", d, &f);
}

int RobotApi::action(int type)
{
    char path[40];
    std::snprintf(path, sizeof(path), "/task/action?type=%d", type);
    JsonDocument f = baseFilter();
    JsonDocument d;
    return get(path, d, &f);
}

int RobotApi::planIssued(const char *plan_id, int &data, int mode, int power)
{
    JsonDocument b;
    b["reachChargePoint"] = false;
    b["planId"] = plan_id;
    b["taskMode"] = mode;
    b["cleanIntensity"] = power;
    char body[192];
    serializeJson(b, body, sizeof(body));
    JsonDocument f = baseFilter();
    f["data"] = true;
    JsonDocument d;
    int code = post("/task/planIssued", body, d, &f);
    JsonVariant v = d["data"];
    if (v.is<bool>())
        data = v.as<bool>() ? 1 : 0;
    else if (v.is<int>())
        data = v.as<int>();
    else
        data = 1;
    if (code != 200 || data == 0 || data == 1146 || data == 1147)
        logf("  planIssued → code %d, data=%d, %s", code, data,
             (const char *)(d["generalMessage"] | (d["message"] | "")));
    return code;
}

int RobotApi::switchMap(const char *map_id, char *msg, size_t n)
{
    JsonDocument b;
    b["mapId"] = map_id;
    char body[96];
    serializeJson(b, body, sizeof(body));
    JsonDocument f = baseFilter();
    JsonDocument d;
    int code = put("/robot/robotMap", body, d, &f);
    std::snprintf(msg, n, "%s", (const char *)(d["generalMessage"] | (d["message"] | "")));
    return code;
}

int RobotApi::initPoint(float x, float y, float qz, float qw, bool &accepted)
{
    char body[192];
    std::snprintf(body, sizeof(body),
                  "{\"position\":{\"x\":%.4f,\"y\":%.4f,\"z\":0},\"orientation\":{\"x\":0,\"y\":0,\"z\":%.6f,\"w\":%.6f}}",
                  x, y, qz, qw);
    JsonDocument f = baseFilter();
    f["data"] = true;
    JsonDocument d;
    int code = post("/robot/initPoint", body, d, &f);
    JsonVariant v = d["data"];
    accepted = code == 200 && !(v.is<bool>() && !v.as<bool>());
    return code;
}

// ---------------- Log robot ----------------
bool RobotApi::isSeen(const char *key) const
{
    for (int i = 0; i < SEEN_N; i++)
        if (std::strcmp(seen_[i], key) == 0)
            return true;
    return false;
}

void RobotApi::markSeen(const char *key)
{
    std::snprintf(seen_[seen_pos_], sizeof(seen_[0]), "%s", key);
    seen_pos_ = (seen_pos_ + 1) % SEEN_N;
}

int RobotApi::newMessages(RobotMsg *out, int max, bool passive)
{
    std::lock_guard<std::recursive_mutex> g(g_lock);
    JsonDocument f = baseFilter();
    JsonObject item = f["data"]["list"].add<JsonObject>();
    item["messageId"] = true;
    item["code"] = true;
    item["message"] = true;
    item["occurTime"] = true;
    JsonDocument d;
    int code = request(HTTP_METHOD_GET, "/robot/operateMessage?period=1&page=1&pageSize=20", nullptr, d, &f, passive);
    if (code != 200)
        return -1;
    JsonArray list = d["data"]["list"].as<JsonArray>();
    int count = 0;
    // danh sách mới nhất ở đầu → duyệt ngược để trả theo thứ tự cũ → mới
    for (int i = int(list.size()) - 1; i >= 0; i--)
    {
        JsonObject m = list[i];
        char key[40];
        messageKey(m, key, sizeof(key));
        if (isSeen(key))
            continue;
        markSeen(key);
        if (count < max)
        {
            out[count].code = m["code"] | 0;
            std::snprintf(out[count].text, sizeof(out[count].text), "%s", (const char *)(m["message"] | ""));
            logf("    robot [%d] %s – %s", out[count].code, codeText(out[count].code), out[count].text);
            count++;
        }
    }
    return count;
}

void RobotApi::markOldMessages()
{
    std::lock_guard<std::recursive_mutex> g(g_lock);
    for (auto &s : seen_)
        s[0] = 0;
    // chỉ ghi nhớ, không in (khác newMessages)
    JsonDocument f = baseFilter();
    JsonObject item = f["data"]["list"].add<JsonObject>();
    item["messageId"] = true;
    item["code"] = true;
    item["occurTime"] = true;
    JsonDocument d;
    if (get("/robot/operateMessage?period=1&page=1&pageSize=20", d, &f) != 200)
        return;
    for (JsonObject m : d["data"]["list"].as<JsonArray>())
    {
        char key[40];
        messageKey(m, key, sizeof(key));
        markSeen(key);
    }
}

const char *RobotApi::codeText(int c)
{
    switch (c)
    {
    case 3001:
        return "Định vị thành công";
    case 3003:
        return "Định vị thất bại";
    case 3005:
        return "Đang khởi tạo định vị";
    case 3009:
        return "Đang sạc – từ chối định vị";
    case 3012:
        return "Đang remote control – cấm định vị";
    case 3014:
        return "Hủy định vị";
    case 4027:
        return "Nhiệm vụ vào hàng đợi";
    case 4040:
        return "Nhiệm vụ hoàn thành";
    case 5001:
        return "Bắt đầu về sạc";
    case 5004:
        return "Đã hủy về sạc";
    case 5006:
        return "Đã về xong";
    case 5012:
        return "Đã lên lộ trình về sạc";
    case 5020:
        return "Định vị lỗi – không về sạc được";
    case 6001:
        return "EMG bấm";
    case 6002:
        return "EMG nhả";
    case 9012:
        return "Đã chuyển bản đồ";
    default:
        return "";
    }
}

int RobotApi::planPoint(const char *plan_id, bool first, float &x, float &y, float *yaw_deg)
{
    char path[96];
    std::snprintf(path, sizeof(path), "/map/planDetail?planId=%s", plan_id);
    JsonDocument f = baseFilter();
    JsonObject pt = f["data"]["points"].add<JsonObject>();
    pt["position"]["x"] = true;
    pt["position"]["y"] = true;
    if (yaw_deg)
        pt["orientation"] = true;
    JsonDocument d;
    if (get(path, d, &f) != 200)
        return -1;
    JsonArray pts = d["data"]["points"].as<JsonArray>();
    if (pts.size() == 0)
        return 0;
    JsonObject p = pts[first ? 0 : pts.size() - 1];
    x = p["position"]["x"] | 0.0f;
    y = p["position"]["y"] | 0.0f;
    if (yaw_deg)
        *yaw_deg = yawDeg(p["orientation"]);
    return int(pts.size());
}
