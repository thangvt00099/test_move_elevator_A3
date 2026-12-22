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
#include "WebBlocks.h"
#include "Trip.h"
#include "esp_http_server.h"

namespace
{
    // ---------------- Trang HTML ----------------
    const char PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="vi"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Robot A3 – ESP32</title>
<style>
:root{--bg:#f4f5f7;--card:#fff;--ink:#1d2330;--mut:#667085;--line:#d9dde3;--acc:#1f6feb;--red:#d1242f;--ok:#1a7f37;--warn:#9a6700}
*{box-sizing:border-box}body{margin:0;font:15px/1.4 system-ui,sans-serif;background:var(--bg);color:var(--ink)}
header{position:sticky;top:0;z-index:2;background:var(--ink);color:#fff;padding:10px 14px;display:flex;gap:10px;align-items:center;flex-wrap:wrap}
header h1{font-size:16px;margin:0;flex:1}
#stop{background:var(--red);color:#fff;border:0;border-radius:8px;padding:10px 18px;font-weight:700;font-size:16px}
main{max-width:980px;margin:0 auto;padding:12px;display:grid;gap:12px;grid-template-columns:repeat(auto-fit,minmax(300px,1fr))}
section{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:12px}
section h2{font-size:13px;text-transform:uppercase;letter-spacing:.04em;color:var(--mut);margin:0 0 8px}
.kv{display:grid;grid-template-columns:auto 1fr;gap:4px 10px}.kv b{font-weight:600}
.row{display:flex;gap:6px;flex-wrap:wrap;margin:6px 0}
button{border:1px solid var(--line);background:#fff;border-radius:7px;padding:8px 12px;font-size:14px;cursor:pointer}
button.pri{background:var(--acc);border-color:var(--acc);color:#fff}button.go{background:var(--ok);border-color:var(--ok);color:#fff}
button:active{transform:translateY(1px)}
input{border:1px solid var(--line);border-radius:7px;padding:8px;font-size:14px;min-width:0;flex:1}
.ok{color:var(--ok)}.bad{color:var(--red)}.warn{color:var(--warn)}
#log{grid-column:1/-1}#logbox{height:340px;overflow:auto;background:#0d1117;color:#d6dde6;border-radius:8px;padding:8px;font:12.5px/1.45 ui-monospace,monospace;white-space:pre-wrap}
.hint{color:var(--mut);font-size:13px}
</style></head><body>
<header><h1>Robot A3 – ESP32 thang máy</h1><a href="/blocks" style="color:#fff;font-weight:600">🧩 Ghép khối</a><span id="conn" class="hint">…</span><button id="stop" onclick="cmd('stop')">■ DỪNG</button></header>
<main>
<section><h2>Trạng thái</h2><div class="kv">
<span>Mạng robot</span><b id="net">–</b>
<span>Thang</span><b id="lift">–</b>
<span>Giữ cửa</span><b id="hold">–</b>
<span>Việc</span><b id="step">–</b>
</div><div class="row"><button onclick="cmd('status')">Đọc trạng thái robot</button><button onclick="cmd('floors')">Kiểm tra map/plan</button></div></section>

<section><h2>Lộ trình (robot di chuyển)</h2><div id="routes" class="row"></div>
<p class="hint">Robot phải đang ở bản đồ tầng xuất phát. Bấm ■ DỪNG để dừng giữa chừng.</p></section>

<section><h2>Thang máy (chỉ LoRa)</h2>
<div class="row" id="floors"></div>
<div class="row"><input id="fl" type="number" placeholder="tầng"><button class="pri" onclick="v('fl')&&ask('Gọi thang THẬT tới tầng '+v('fl')+' và giữ cửa?')&&cmd('goithang '+v('fl'))">Gọi thang + giữ cửa</button></div>
<div class="row"><button class="pri" onclick="cmd('nhathang')">Nhả thang</button><button onclick="cmd('ping')">Ping</button><button onclick="cmd('open')">Mở cửa</button><button onclick="cmd('close')">Đóng cửa</button><button onclick="cmd('hold')">Giữ cửa</button><button onclick="cmd('release')">Thôi giữ</button></div></section>

<section><h2>Robot (API)</h2>
<div class="row"><button onclick="cmd('maps')">Danh sách map</button><button onclick="cmd('plans')">Plan map hiện tại</button></div>
<div class="row"><input id="plan" placeholder="tên plan, vd EL_WAIT"><button class="pri" onclick="ask('Robot sẽ chạy plan '+v('plan')+'?')&&cmd('run '+v('plan'))">Chạy plan</button></div>
<div class="row"><input id="map" placeholder="tên bản đồ"><button onclick="v('map')&&cmd('switch '+v('map'))">Đổi map</button></div>
<div class="row"><button onclick="cmd('locate')">Định vị ở cabin</button><button onclick="cmd('quit')">Dừng nhiệm vụ (quit)</button><button onclick="ask('Robot về sạc?')&&cmd('charge')">Về sạc</button></div></section>

<section id="log"><h2>Log</h2><div id="logbox"></div>
<div class="row"><input id="raw" placeholder="gõ lệnh như Serial, vd: help" onkeydown="if(event.key=='Enter'){cmd(this.value);this.value=''}"><button onclick="cmd(v('raw'));q('raw').value=''">Gửi</button></div></section>
</main>
<script>
const q=id=>document.getElementById(id),v=id=>q(id).value.trim(),ask=m=>confirm(m);
let since=0,built=false;
async function cmd(c){if(!c)return;try{const r=await fetch('/api/cmd',{method:'POST',body:c});if(!r.ok)alert(await r.text())}catch(e){alert('Mất kết nối tới ESP32')}poll()}
function esc(s){return s.replace(/[&<>]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;'}[c]))}
function build(s){
 q('routes').innerHTML=s.routes.map(r=>`<button class="go" data-r="${r.name}">▶ ${r.name}</button><span class="hint">${esc(r.desc)}</span>`).join('<br>')||'<span class="hint">Chưa có lộ trình trong config.h</span>';
 q('routes').querySelectorAll('button').forEach(b=>b.onclick=()=>ask('Chạy lộ trình '+b.dataset.r+'? Robot sẽ di chuyển và gọi thang thật.')&&cmd('route '+b.dataset.r));
 q('floors').innerHTML=s.floors.map(f=>f.lift>-128?`<button data-f="${f.lift}">${esc(f.name)} (tầng ${f.lift})</button>`:'').join('');
 q('floors').querySelectorAll('button').forEach(b=>b.onclick=()=>ask('Gọi thang THẬT tới tầng '+b.dataset.f+' và giữ cửa?')&&cmd('goithang '+b.dataset.f));
 built=true}
async function poll(){
 try{
  const s=await (await fetch('/api/state')).json();
  if(!built)build(s);
  q('net').innerHTML=s.net?`<span class="ok">${s.link} ${s.ip}</span>${s.login?'':' <span class="warn">(chưa đăng nhập)</span>'}`:`<span class="bad">${s.link}: chưa có</span>`;
  q('lift').innerHTML=!s.lift.radio?'<span class="bad">LoRa lỗi</span>':!s.lift.valid?'<span class="warn">chưa nghe được thang</span>':
   `tầng ${s.lift.floor}, ${s.lift.motion}, cửa ${s.lift.door}, RSSI ${s.lift.rssi}`+(s.lift.alive?'':' <span class="bad">(MẤT TÍN HIỆU)</span>');
  q('hold').innerHTML=s.hold?'<span class="warn">ĐANG GIỮ</span>':'không';
  q('step').innerHTML=s.active?`<span class="warn">${esc(s.step)}</span>`:esc(s.step);
  const l=await (await fetch('/api/log?since='+since)).json();
  if(l.lines.length){const b=q('logbox'),end=b.scrollTop+b.clientHeight>=b.scrollHeight-20;
   b.insertAdjacentHTML('beforeend',l.lines.map(x=>esc(x)).join('\n')+'\n');
   if(b.childNodes.length>800)b.textContent=b.textContent.slice(-60000);
   if(end)b.scrollTop=b.scrollHeight}
  since=l.next;q('conn').textContent='● đã kết nối';q('conn').className='ok'
 }catch(e){q('conn').textContent='● mất kết nối';q('conn').className='bad'}
}
poll();setInterval(poll,1000);
</script></body></html>)HTML";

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

    esp_err_t onPage(httpd_req_t *req)
    {
        httpd_resp_set_type(req, "text/html; charset=utf-8");
        return httpd_resp_send(req, PAGE, sizeof(PAGE) - 1);
    }

    esp_err_t onState(httpd_req_t *req)
    {
        static char buf[2048];
        Out o{buf, sizeof(buf)};
        LiftStatus s = Lift::status();
        o.add("{\"net\":%s,\"link\":", Net::isUp() ? "true" : "false");
        o.str(Net::linkName());
        o.add(",\"ip\":");
        o.str(Net::ip());
        o.add(",\"login\":%s", robot.loggedIn() ? "true" : "false");
        o.add(",\"lift\":{\"radio\":%s,\"valid\":%s,\"alive\":%s,\"floor\":%d,\"rssi\":%d,\"motion\":",
              Lift::radioOk() ? "true" : "false", s.valid ? "true" : "false", Lift::alive() ? "true" : "false",
              s.floor, s.rssi);
        o.str(Lift::motionText(s.motion));
        o.add(",\"door\":");
        o.str(Lift::doorText(s.door));
        o.add("},\"hold\":%s,\"active\":%s,\"step\":", Lift::holdingDoor() ? "true" : "false",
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
        o.add("}}");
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

    esp_err_t onBlocksPage(httpd_req_t *req)
    {
        httpd_resp_set_type(req, "text/html; charset=utf-8");
        return httpd_resp_send(req, BLOCKS_PAGE, sizeof(BLOCKS_PAGE) - 1);
    }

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
            return httpd_resp_sendstr(req, "ESP32 đang bận lệnh trước, thử lại sau");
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
            {"/blocks", HTTP_GET, onBlocksPage, nullptr},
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
