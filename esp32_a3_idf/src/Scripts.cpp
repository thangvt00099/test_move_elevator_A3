#include <memory>
#include <new>

#include "Scripts.h"

#include <cstdio>
#include <cstring>

#include "Log.h"
#include "nvs.h"

namespace
{
    struct TypeInfo
    {
        const char *key;
        BlockType t;
        char need; // 'a' chuỗi, 'n' số, 'x' toạ độ, 0 không có tham số
        const char *label;
    };

    const TypeInfo TYPES[] = {
        {"plan", B_PLAN, 'a', "Chạy plan"},
        {"charge", B_CHARGE, 0, "Về sạc"},
        {"quit", B_QUIT, 0, "Dừng nhiệm vụ robot"},
        {"switch", B_SWITCH, 'a', "Đổi bản đồ"},
        {"loccab", B_LOC_CABIN, 0, "Định vị tại cabin"},
        {"locxy", B_LOC_XY, 'x', "Định vị tại"},
        {"ping", B_PING, 0, "Ping thang"},
        {"call", B_CALL, 'n', "Gọi thang tới tầng"},
        {"free", B_FREE, 0, "Nhả thang (thôi giữ + đóng cửa)"},
        {"hold", B_HOLD, 0, "Giữ cửa"},
        {"release", B_RELEASE, 0, "Thôi giữ cửa"},
        {"open", B_OPEN, 0, "Mở cửa"},
        {"close", B_CLOSE, 0, "Đóng cửa"},
        {"wait", B_WAIT, 'n', "Chờ (giây)"},
        {"pause", B_PAUSE, 0, "Chờ bấm Tiếp tục"},
        {"log", B_LOG, 'a', "Ghi log"},
    };

    const TypeInfo *byKey(const char *k)
    {
        for (const auto &t : TYPES)
            if (std::strcmp(t.key, k) == 0)
                return &t;
        return nullptr;
    }

    const TypeInfo *byType(BlockType bt)
    {
        for (const auto &t : TYPES)
            if (t.t == bt)
                return &t;
        return nullptr;
    }

    constexpr const char *NS = "a3";
    constexpr const char *KEY = "scripts";
    char g_buf[SCRIPT_STORE_MAX + 1];
} // namespace

namespace Scripts
{
    int load(char *out, size_t n)
    {
        nvs_handle_t h;
        size_t len = n;
        if (nvs_open(NS, NVS_READONLY, &h) == ESP_OK)
        {
            esp_err_t e = nvs_get_blob(h, KEY, out, &len);
            nvs_close(h);
            if (e == ESP_OK && len > 0 && len < n)
            {
                out[len] = 0;
                return int(len);
            }
        }
        return std::snprintf(out, n, "{\"scripts\":[]}");
    }

    bool parse(JsonArrayConst blocks, Script &s, char *err, size_t en)
    {
        s.count = 0;
        int i = 0;
        for (JsonObjectConst o : blocks)
        {
            i++;
            if (s.count >= SCRIPT_MAX_BLOCKS)
                return std::snprintf(err, en, "quá %d khối", SCRIPT_MAX_BLOCKS), false;
            const TypeInfo *ti = byKey(o["t"] | "");
            if (!ti)
                return std::snprintf(err, en, "khối %d: loại '%s' không có", i, (const char *)(o["t"] | "?")), false;
            Block &b = s.b[s.count];
            std::memset(&b, 0, sizeof(b));
            b.t = ti->t;
            if (ti->need == 'a')
            {
                const char *a = o["a"] | "";
                if (!a[0] && b.t != B_LOG)
                    return std::snprintf(err, en, "khối %d (%s): chưa điền tên", i, ti->label), false;
                if (std::strlen(a) >= sizeof(b.a))
                    return std::snprintf(err, en, "khối %d: tên dài quá %d ký tự", i, int(sizeof(b.a) - 1)), false;
                std::snprintf(b.a, sizeof(b.a), "%s", a);
                if (b.t == B_PLAN)
                {
                    const char *m = o["m"] | "";
                    if (std::strlen(m) >= sizeof(b.m))
                        return std::snprintf(err, en, "khối %d: tên bản đồ dài quá", i), false;
                    std::snprintf(b.m, sizeof(b.m), "%s", m);
                    b.mode = 1;
                    b.power = 1;
                    if (!o["mode"].isNull())
                    {
                        int md = o["mode"] | 0;
                        if (md < 1 || md > 5)
                            return std::snprintf(err, en, "khối %d: chế độ %d không hợp lệ (1..5)", i, md), false;
                        b.mode = uint8_t(md);
                    }
                    if (!o["pw"].isNull())
                    {
                        int pw = o["pw"] | 0;
                        if (pw < 1 || pw > 2)
                            return std::snprintf(err, en, "khối %d: cường độ phải là 1 hoặc 2", i), false;
                        b.power = uint8_t(pw);
                    }
                    if (b.mode == 4 && b.power != 1)
                        return std::snprintf(err, en, "khối %d: đẩy bụi chỉ chạy cường độ tiêu chuẩn", i), false;
                    if (!o["to"].isNull())
                    {
                        int to = o["to"] | -1;
                        if (to != 0 && (to < 30 || to > 14400))
                            return std::snprintf(err, en, "khối %d: thời gian tối đa 30..14400 giây (0 = mặc định)", i), false;
                        b.to = uint16_t(to);
                    }
                }
            }
            else if (ti->need == 'n')
            {
                if (!o["n"].is<int>() && !o["n"].is<float>())
                    return std::snprintf(err, en, "khối %d (%s): chưa điền số", i, ti->label), false;
                b.n = o["n"].as<int>();
                if (b.t == B_CALL && (b.n < -20 || b.n > 100))
                    return std::snprintf(err, en, "khối %d: tầng %d không hợp lệ", i, b.n), false;
                if (b.t == B_WAIT && (b.n < 1 || b.n > 3600))
                    return std::snprintf(err, en, "khối %d: chờ 1..3600 giây", i), false;
            }
            else if (ti->need == 'x')
            {
                if (!o["x"].is<float>() || !o["y"].is<float>() || !o["yaw"].is<float>())
                    return std::snprintf(err, en, "khối %d (%s): chưa điền x, y, hướng", i, ti->label), false;
                b.x = o["x"].as<float>();
                b.y = o["y"].as<float>();
                b.yaw = o["yaw"].as<float>();
            }
            s.count++;
        }
        if (!s.count)
            return std::snprintf(err, en, "kịch bản chưa có khối nào"), false;
        return true;
    }

    bool save(const char *json, size_t len, char *err, size_t en)
    {
        if (len > SCRIPT_STORE_MAX)
            return std::snprintf(err, en, "kịch bản quá lớn (%u byte, tối đa %d)", unsigned(len), SCRIPT_STORE_MAX), false;
        JsonDocument d;
        if (deserializeJson(d, json, len))
            return std::snprintf(err, en, "JSON sai"), false;
        JsonArrayConst list = d["scripts"].as<JsonArrayConst>();
        if (list.isNull())
            return std::snprintf(err, en, "thiếu \"scripts\""), false;
        if (list.size() > SCRIPT_MAX_COUNT)
            return std::snprintf(err, en, "tối đa %d kịch bản", SCRIPT_MAX_COUNT), false;
        // ~7 KB: chỉ cấp phát khi lưu (không giữ RAM tĩnh, không để trên stack)
        std::unique_ptr<Script> tmp(new (std::nothrow) Script);
        if (!tmp)
            return std::snprintf(err, en, "ESP32 hết RAM"), false;
        const char *names[SCRIPT_MAX_COUNT] = {};
        int k = 0;
        for (JsonObjectConst sc : list)
        {
            const char *name = sc["name"] | "";
            if (!name[0] || std::strlen(name) >= sizeof(tmp->name))
                return std::snprintf(err, en, "tên kịch bản trống hoặc dài quá %d ký tự", int(sizeof(tmp->name) - 1)),
                       false;
            for (int j = 0; j < k; j++)
                if (std::strcmp(names[j], name) == 0)
                    return std::snprintf(err, en, "trùng tên kịch bản '%s'", name), false;
            names[k++] = name;
            char e2[96];
            if (!parse(sc["blocks"].as<JsonArrayConst>(), *tmp, e2, sizeof(e2)))
                return std::snprintf(err, en, "'%s': %s", name, e2), false;
        }
        nvs_handle_t h;
        if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK)
            return std::snprintf(err, en, "không mở được NVS"), false;
        esp_err_t e = nvs_set_blob(h, KEY, json, len);
        if (e == ESP_OK)
            e = nvs_commit(h);
        nvs_close(h);
        if (e != ESP_OK)
            return std::snprintf(err, en, "lỗi ghi NVS: %s", esp_err_to_name(e)), false;
        logf("Đã lưu %d kịch bản (%u byte)", k, unsigned(len));
        return true;
    }

    bool find(const char *name, Script &s, char *err, size_t en)
    {
        char *buf = g_buf; // chỉ gọi từ task lệnh (Serial/web) → dùng chung
        int len = load(buf, sizeof(g_buf));
        JsonDocument d;
        if (deserializeJson(d, buf, len))
            return std::snprintf(err, en, "dữ liệu kịch bản hỏng"), false;
        for (JsonObjectConst sc : d["scripts"].as<JsonArrayConst>())
        {
            if (std::strcmp(sc["name"] | "", name) != 0)
                continue;
            std::snprintf(s.name, sizeof(s.name), "%s", name);
            return parse(sc["blocks"].as<JsonArrayConst>(), s, err, en);
        }
        return std::snprintf(err, en, "không có kịch bản '%s'", name), false;
    }

    void list()
    {
        char *buf = g_buf; // chỉ gọi từ task lệnh (Serial/web) → dùng chung
        int len = load(buf, sizeof(g_buf));
        JsonDocument d;
        if (deserializeJson(d, buf, len))
        {
            logf("Dữ liệu kịch bản hỏng");
            return;
        }
        JsonArrayConst l = d["scripts"].as<JsonArrayConst>();
        if (l.size() == 0)
            logf("Chưa có kịch bản – tạo trên web http://192.168.4.1/blocks");
        for (JsonObjectConst sc : l)
            logf("  %s (%u khối)", (const char *)(sc["name"] | "?"), unsigned(sc["blocks"].size()));
    }

    void describe(const Block &b, char *out, size_t n)
    {
        const TypeInfo *ti = byType(b.t);
        const char *label = ti ? ti->label : "?";
        if (!ti || !ti->need)
            std::snprintf(out, n, "%s", label);
        else if (b.t == B_PLAN)
        {
            static const char *const MODES[] = {"", "", "hút bụi", "lau sàn", "đẩy bụi", "lau + hút"};
            char extra[64] = "";
            if (b.mode > 1 && b.mode <= 5)
                std::snprintf(extra, sizeof(extra), " – DỌN: %s%s", MODES[b.mode], b.power == 2 ? ", mạnh" : "");
            if (b.m[0])
                std::snprintf(out, n, "%s '%s' (bản đồ '%s')%s", label, b.a, b.m, extra);
            else
                std::snprintf(out, n, "%s '%s'%s", label, b.a, extra);
        }
        else if (ti->need == 'a')
            std::snprintf(out, n, "%s '%s'", label, b.a);
        else if (ti->need == 'n')
            std::snprintf(out, n, "%s %d", label, b.n);
        else
            std::snprintf(out, n, "%s (%.2f, %.2f, %.0f°)", label, b.x, b.y, b.yaw);
    }
} // namespace Scripts
