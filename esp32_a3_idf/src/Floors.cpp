#include "Floors.h"

#include <ArduinoJson.h>

#include <cmath>
#include <cstdio>
#include <cstring>

#include "Log.h"
#include "esp_err.h"
#include "nvs.h"

namespace Floors
{
    FloorCfg list[MAX_FLOORS];
    RouteCfg routes[MAX_ROUTES];
} // namespace Floors

namespace
{
    constexpr const char *NS = "a3";
    constexpr const char *KEY = "floors";
    constexpr size_t NAME_LEN = 48;

    struct FloorText
    {
        char name[NAME_LEN], in[NAME_LEN], out[NAME_LEN], turn[NAME_LEN];
    };
    struct RouteText
    {
        char name[32], before[NAME_LEN], after[NAME_LEN];
    };

    FloorText g_ft[Floors::MAX_FLOORS];
    RouteText g_rt[Floors::MAX_ROUTES];
    int g_nf = 0, g_nr = 0;
    bool g_store = false;
    char g_buf[Floors::STORE_MAX + 1];

    // Bản nháp khi kiểm tra – chỉ chép sang bảng đang dùng khi mọi thứ hợp lệ
    struct Draft
    {
        FloorText ft[Floors::MAX_FLOORS];
        FloorCfg f[Floors::MAX_FLOORS];
        RouteText rt[Floors::MAX_ROUTES];
        int src[Floors::MAX_ROUTES], dst[Floors::MAX_ROUTES];
        int nf, nr;
    };
    Draft g_draft;

    bool copyName(char *dst, size_t n, const char *src, const char *what, int i, char *err, size_t en)
    {
        if (std::strlen(src) >= n)
            return std::snprintf(err, en, "%s %d: tên '%s' dài quá %d ký tự", what, i, src, int(n - 1)), false;
        std::snprintf(dst, n, "%s", src);
        return true;
    }

    int findFloor(const Draft &d, const char *name)
    {
        for (int i = 0; i < d.nf; i++)
            if (std::strcmp(d.ft[i].name, name) == 0)
                return i;
        return -1;
    }

    bool isNum(JsonVariantConst v) { return v.is<float>() || v.is<int>(); }

    bool parse(const char *json, size_t len, Draft &d, char *err, size_t en)
    {
        JsonDocument doc;
        if (deserializeJson(doc, json, len))
            return std::snprintf(err, en, "JSON sai"), false;
        JsonArrayConst fl = doc["floors"].as<JsonArrayConst>();
        JsonArrayConst rl = doc["routes"].as<JsonArrayConst>();
        if (fl.isNull() || fl.size() == 0)
            return std::snprintf(err, en, "chưa có bản đồ / tầng nào"), false;
        if (fl.size() > size_t(Floors::MAX_FLOORS))
            return std::snprintf(err, en, "tối đa %d bản đồ", Floors::MAX_FLOORS), false;
        if (rl.size() > size_t(Floors::MAX_ROUTES))
            return std::snprintf(err, en, "tối đa %d lộ trình", Floors::MAX_ROUTES), false;
        d.nf = d.nr = 0;
        for (JsonObjectConst o : fl)
        {
            int i = d.nf + 1;
            FloorText &t = d.ft[d.nf];
            const char *name = o["name"] | "";
            if (!name[0])
                return std::snprintf(err, en, "dòng bản đồ %d: chưa điền tên bản đồ", i), false;
            if (!copyName(t.name, sizeof(t.name), name, "dòng bản đồ", i, err, en) ||
                !copyName(t.in, sizeof(t.in), o["in"] | "", "dòng bản đồ", i, err, en) ||
                !copyName(t.out, sizeof(t.out), o["out"] | "", "dòng bản đồ", i, err, en) ||
                !copyName(t.turn, sizeof(t.turn), o["turn"] | "", "dòng bản đồ", i, err, en))
                return false;
            if (findFloor(d, t.name) >= 0)
                return std::snprintf(err, en, "bản đồ '%s' bị trùng", t.name), false;
            int lift = FLOOR_UNSET;
            if (!o["lift"].isNull())
            {
                if (!isNum(o["lift"]))
                    return std::snprintf(err, en, "'%s': tầng thang phải là số", t.name), false;
                lift = o["lift"].as<int>();
                if (lift < -20 || lift > 100)
                    return std::snprintf(err, en, "'%s': tầng thang %d không hợp lệ", t.name, lift), false;
            }
            if (!isNum(o["x"]) || !isNum(o["y"]) || !isNum(o["yaw"]))
                return std::snprintf(err, en, "'%s': chưa điền đủ x, y, hướng cabin", t.name), false;
            float yaw = o["yaw"].as<float>();
            if (yaw < -360 || yaw > 360)
                return std::snprintf(err, en, "'%s': hướng phải trong -360..360°", t.name), false;
            d.f[d.nf] = FloorCfg{nullptr, lift, nullptr, nullptr, nullptr, o["x"].as<float>(), o["y"].as<float>(), yaw};
            d.nf++;
        }
        for (JsonObjectConst o : rl)
        {
            int i = d.nr + 1;
            RouteText &t = d.rt[d.nr];
            const char *name = o["name"] | "";
            if (!name[0])
                return std::snprintf(err, en, "lộ trình %d: chưa điền tên", i), false;
            if (std::strchr(name, ' '))
                return std::snprintf(err, en, "lộ trình '%s': tên không được có dấu cách", name), false;
            if (!copyName(t.name, sizeof(t.name), name, "lộ trình", i, err, en) ||
                !copyName(t.before, sizeof(t.before), o["before"] | "", "lộ trình", i, err, en) ||
                !copyName(t.after, sizeof(t.after), o["after"] | "", "lộ trình", i, err, en))
                return false;
            for (int k = 0; k < d.nr; k++)
                if (std::strcmp(d.rt[k].name, t.name) == 0)
                    return std::snprintf(err, en, "lộ trình '%s' bị trùng tên", t.name), false;
            const char *s = o["src"] | "", *e = o["dst"] | "";
            d.src[d.nr] = findFloor(d, s);
            d.dst[d.nr] = findFloor(d, e);
            if (d.src[d.nr] < 0 || d.dst[d.nr] < 0)
                return std::snprintf(err, en, "lộ trình '%s': bản đồ '%s' không có trong bảng", t.name,
                                     d.src[d.nr] < 0 ? s : e),
                       false;
            if (d.src[d.nr] == d.dst[d.nr])
                return std::snprintf(err, en, "lộ trình '%s': bản đồ đi và đến phải khác nhau", t.name), false;
            d.nr++;
        }
        return true;
    }

    // Chép bản nháp sang bảng đang dùng
    void apply(const Draft &d)
    {
        for (int i = 0; i < d.nf; i++)
        {
            g_ft[i] = d.ft[i];
            Floors::list[i] = d.f[i];
            Floors::list[i].name = g_ft[i].name;
            Floors::list[i].plan_in = g_ft[i].in;
            Floors::list[i].plan_out = g_ft[i].out;
            Floors::list[i].plan_turn = g_ft[i].turn;
        }
        for (int i = 0; i < d.nr; i++)
        {
            g_rt[i] = d.rt[i];
            Floors::routes[i] = RouteCfg{g_rt[i].name, d.src[i], g_rt[i].before, d.dst[i], g_rt[i].after};
        }
        g_nf = d.nf;
        g_nr = d.nr;
    }

    void loadDefaults()
    {
        g_nf = DEFAULT_FLOOR_COUNT < Floors::MAX_FLOORS ? DEFAULT_FLOOR_COUNT : Floors::MAX_FLOORS;
        for (int i = 0; i < g_nf; i++)
            Floors::list[i] = DEFAULT_FLOORS[i];
        g_nr = DEFAULT_ROUTE_COUNT < Floors::MAX_ROUTES ? DEFAULT_ROUTE_COUNT : Floors::MAX_ROUTES;
        for (int i = 0; i < g_nr; i++)
            Floors::routes[i] = DEFAULT_ROUTES[i];
        g_store = false;
    }

    double r3(float v) { return std::round(double(v) * 1000.0) / 1000.0; } // 3 số lẻ cho gọn

    void str(JsonObject o, const char *k, const char *v) { o[k] = v ? v : ""; }
} // namespace

namespace Floors
{
    int count() { return g_nf; }
    int routeCount() { return g_nr; }
    bool fromStore() { return g_store; }

    void begin()
    {
        loadDefaults();
        nvs_handle_t h;
        size_t len = sizeof(g_buf) - 1;
        if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK)
            return;
        esp_err_t e = nvs_get_blob(h, KEY, g_buf, &len);
        nvs_close(h);
        if (e != ESP_OK || len == 0)
            return;
        char err[128];
        if (!parse(g_buf, len, g_draft, err, sizeof(err)))
        {
            logf("Cấu hình bản đồ đã lưu bị lỗi (%s) – dùng mặc định config.h", err);
            return;
        }
        apply(g_draft);
        g_store = true;
        logf("Cấu hình bản đồ: %d bản đồ, %d lộ trình (đã lưu trên web)", g_nf, g_nr);
    }

    int toJson(char *out, size_t n)
    {
        JsonDocument d;
        d["source"] = g_store ? "web" : "config.h";
        JsonArray fl = d["floors"].to<JsonArray>();
        for (int i = 0; i < g_nf; i++)
        {
            const FloorCfg &f = list[i];
            JsonObject o = fl.add<JsonObject>();
            str(o, "name", f.name);
            if (f.lift_floor == FLOOR_UNSET)
                o["lift"] = nullptr;
            else
                o["lift"] = f.lift_floor;
            str(o, "in", f.plan_in);
            str(o, "out", f.plan_out);
            str(o, "turn", f.plan_turn);
            o["x"] = r3(f.x);
            o["y"] = r3(f.y);
            o["yaw"] = r3(f.yaw_deg);
        }
        JsonArray rl = d["routes"].to<JsonArray>();
        for (int i = 0; i < g_nr; i++)
        {
            const RouteCfg &r = routes[i];
            bool ok = r.src >= 0 && r.dst >= 0 && r.src < g_nf && r.dst < g_nf;
            JsonObject o = rl.add<JsonObject>();
            str(o, "name", r.name);
            str(o, "src", ok ? list[r.src].name : "");
            str(o, "before", r.plan_before);
            str(o, "dst", ok ? list[r.dst].name : "");
            str(o, "after", r.plan_after);
        }
        return int(serializeJson(d, out, n));
    }

    bool save(const char *json, size_t len, char *err, size_t en)
    {
        if (len > size_t(STORE_MAX))
            return std::snprintf(err, en, "cấu hình quá lớn (%u byte, tối đa %d)", unsigned(len), STORE_MAX), false;
        if (!parse(json, len, g_draft, err, en))
            return false;
        nvs_handle_t h;
        if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK)
            return std::snprintf(err, en, "không mở được bộ nhớ NVS"), false;
        esp_err_t e = nvs_set_blob(h, KEY, json, len);
        if (e == ESP_OK)
            e = nvs_commit(h);
        nvs_close(h);
        if (e != ESP_OK)
            return std::snprintf(err, en, "không ghi được NVS (%s)", esp_err_to_name(e)), false;
        apply(g_draft);
        g_store = true;
        logf("✔ Đã lưu cấu hình: %d bản đồ, %d lộ trình – dùng ngay, không cần nạp lại", g_nf, g_nr);
        return true;
    }

    void reset()
    {
        nvs_handle_t h;
        if (nvs_open(NS, NVS_READWRITE, &h) == ESP_OK)
        {
            nvs_erase_key(h, KEY);
            nvs_commit(h);
            nvs_close(h);
        }
        loadDefaults();
        logf("Đã về cấu hình bản đồ mặc định trong config.h");
    }
} // namespace Floors
