#pragma once
// Giao diện web điều khiển (1 trang, có sidebar): http://192.168.4.1
//   #home   Tổng quan   – trạng thái, chạy nhanh kịch bản / lộ trình, log gần đây
//   #blocks Kịch bản    – ghép khối kiểu Scratch, lưu vào ESP32, chạy cả bài / từng khối
//   #lift   Thang máy   – trạng thái thang, gọi / nhả / giữ cửa
//   #robot  Robot       – bản đồ, plan, định vị, nhiệm vụ
//   #log    Log         – log đầy đủ, lọc, gõ lệnh như Serial
inline constexpr char UI_PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="vi"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Robot A3 · ESP32</title>
<style>
:root{--side:#111827;--side2:#1f2937;--sideTx:#cbd5e1;--bg:#f3f5f9;--card:#fff;--ink:#0f172a;--mut:#64748b;--line:#e2e8f0;
--acc:#2563eb;--accS:#dbeafe;--ok:#16a34a;--okS:#dcfce7;--warn:#d97706;--warnS:#fef3c7;--bad:#dc2626;--badS:#fee2e2;
--robot:#4c97ff;--map:#9966ff;--lift:#ff8c1a;--ctl:#59c059;--r:12px}
*{box-sizing:border-box}html,body{height:100%}
body{margin:0;font:14.5px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--ink)}
button,input,select{font:inherit}
/* ---------- khung ---------- */
#side{position:fixed;inset:0 auto 0 0;width:232px;background:var(--side);color:var(--sideTx);display:flex;flex-direction:column;z-index:20;transition:transform .2s}
.brand{display:flex;align-items:center;gap:10px;padding:18px 18px 14px}
.logo{width:36px;height:36px;border-radius:10px;background:linear-gradient(135deg,#3b82f6,#8b5cf6);display:grid;place-items:center;color:#fff;font-weight:800}
.brand b{color:#fff;font-size:15px;display:block}.brand small{color:#94a3b8;font-size:12px}
nav{padding:6px 10px;display:flex;flex-direction:column;gap:2px}
nav a{display:flex;align-items:center;gap:11px;padding:10px 12px;border-radius:9px;color:var(--sideTx);text-decoration:none;font-weight:500}
nav a:hover{background:var(--side2);color:#fff}nav a.on{background:var(--acc);color:#fff}
nav a .ic{width:20px;text-align:center;font-size:16px}
.sfoot{margin-top:auto;padding:14px 16px;border-top:1px solid #273244;font-size:12.5px;display:grid;gap:7px}
.sfoot div{display:flex;justify-content:space-between;gap:8px}.sfoot span:first-child{color:#94a3b8}
.dot{display:inline-block;width:8px;height:8px;border-radius:50%;margin-right:6px;vertical-align:1px;background:#64748b}
.dot.ok{background:#22c55e}.dot.bad{background:#ef4444}.dot.warn{background:#f59e0b}
#main{margin-left:232px;min-height:100%;display:flex;flex-direction:column}
.top{position:sticky;top:0;z-index:10;background:rgba(243,245,249,.92);backdrop-filter:blur(6px);border-bottom:1px solid var(--line);
 display:flex;align-items:center;gap:12px;padding:10px 22px;min-height:58px}
.top h1{font-size:18px;margin:0;font-weight:700}
#menu{display:none;border:0;background:none;font-size:22px;padding:4px 6px;cursor:pointer}
.job{margin-left:auto;display:flex;align-items:center;gap:8px;min-width:0}
.chip{display:inline-flex;align-items:center;gap:6px;padding:5px 11px;border-radius:999px;font-size:13px;font-weight:600;background:#e2e8f0;color:#334155;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;max-width:46vw}
.chip.ok{background:var(--okS);color:#166534}.chip.warn{background:var(--warnS);color:#92400e}.chip.bad{background:var(--badS);color:#991b1b}.chip.acc{background:var(--accS);color:#1e40af}
.btn{display:inline-flex;align-items:center;justify-content:center;gap:6px;border:1px solid var(--line);background:#fff;color:var(--ink);border-radius:9px;padding:8px 13px;font-weight:500;cursor:pointer;white-space:nowrap}
.btn:hover{border-color:#cbd5e1;background:#f8fafc}.btn:active{transform:translateY(1px)}.btn:disabled{opacity:.45;cursor:default;transform:none}
.btn.pri{background:var(--acc);border-color:var(--acc);color:#fff}.btn.go{background:var(--ok);border-color:var(--ok);color:#fff}
.btn.stop{background:var(--bad);border-color:var(--bad);color:#fff;font-weight:700;padding:8px 16px}
.btn.sm{padding:5px 9px;font-size:13px}.btn.ghost{background:transparent}
.page{display:none;padding:20px 22px 28px;max-width:1240px;width:100%}.page.on{display:block}
.grid{display:grid;gap:16px}.grid>*,.bk>*{min-width:0}.g4{grid-template-columns:repeat(4,minmax(0,1fr))}.g2{grid-template-columns:repeat(2,minmax(0,1fr))}
.g32{grid-template-columns:minmax(0,3fr) minmax(0,2fr)}
.card{background:var(--card);border:1px solid var(--line);border-radius:var(--r);padding:16px;box-shadow:0 1px 2px rgba(15,23,42,.04)}
.card h3{margin:0 0 12px;font-size:13px;text-transform:uppercase;letter-spacing:.05em;color:var(--mut);display:flex;align-items:center;gap:8px}
.card h3 .r{margin-left:auto;text-transform:none;letter-spacing:0}
.card h3.mt{margin-top:22px;padding-top:16px;border-top:1px solid var(--line)}
.stat .lbl{color:var(--mut);font-size:12.5px;font-weight:600;text-transform:uppercase;letter-spacing:.04em}
.stat .val{font-size:22px;font-weight:700;margin:6px 0 4px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.stat .sub{color:var(--mut);font-size:13px;min-height:20px}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}.row+.row{margin-top:10px}
.inp{border:1px solid var(--line);border-radius:9px;padding:8px 11px;background:#fff;min-width:0}
.inp:focus{outline:2px solid var(--accS);border-color:var(--acc)}
.hint{color:var(--mut);font-size:13px}.mt{margin-top:16px}
.list{display:flex;flex-direction:column}.li{display:flex;align-items:center;gap:10px;padding:10px 0;border-top:1px solid var(--line)}
.li:first-child{border-top:0}.li .nm{font-weight:600}.li .ds{color:var(--mut);font-size:13px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.li .grow{flex:1;min-width:0}
@media(max-width:520px){.li{flex-wrap:wrap}.li .grow{flex-basis:100%}.card h3 .r .btn{padding:4px 8px}}
.empty{color:var(--mut);text-align:center;padding:18px;border:1px dashed var(--line);border-radius:10px}
.bar{height:6px;background:#e2e8f0;border-radius:99px;overflow:hidden;margin-top:8px}.bar i{display:block;height:100%;background:var(--acc);width:0;transition:width .3s}
.logv{background:#0b1220;color:#d6dde6;border-radius:10px;padding:10px 12px;font:12.5px/1.5 ui-monospace,SFMono-Regular,Menlo,monospace;white-space:pre-wrap;overflow:auto}
.logv .e{color:#fca5a5}.logv .k{color:#86efac}.logv .c{color:#93c5fd}
/* thang */
.liftbox{display:flex;gap:22px;align-items:center}
.floor{width:116px;height:116px;border-radius:20px;background:linear-gradient(160deg,#1e293b,#0f172a);color:#fff;display:grid;place-items:center;flex:none}
.floor b{font-size:50px;line-height:1}.floor small{display:block;color:#94a3b8;font-size:12px;text-align:center}
.kv{display:grid;grid-template-columns:auto 1fr;gap:8px 16px;align-items:center}.kv span{color:var(--mut)}
.rssi{display:inline-flex;gap:2px;align-items:flex-end;height:14px;margin-right:6px}.rssi i{width:4px;background:#cbd5e1;border-radius:1px}.rssi i.on{background:var(--ok)}
.flbtns{display:grid;grid-template-columns:repeat(auto-fill,minmax(150px,1fr));gap:8px}
.flbtn{border:1px solid var(--line);background:#fff;border-radius:10px;padding:10px;text-align:left;cursor:pointer}
.flbtn:hover{border-color:var(--lift);background:#fff7ed}.flbtn b{display:block;font-size:20px}.flbtn span{color:var(--mut);font-size:12.5px}
/* robot */
.maprow{border:1px solid var(--line);border-radius:10px;padding:12px;margin-top:10px}.maprow.cur{border-color:var(--acc);background:#f8fbff}
.maprow .hd{display:flex;align-items:center;gap:8px}.maprow .hd b{flex:1}
.plans{display:flex;flex-wrap:wrap;gap:6px;margin-top:10px}
.pl{display:inline-flex;align-items:center;gap:6px;border:1px solid var(--line);border-radius:999px;padding:4px 6px 4px 11px;font-size:13px;background:#fff}
.pl button{border:0;background:var(--robot);color:#fff;border-radius:999px;width:24px;height:24px;cursor:pointer}
/* khối */
.bk{display:grid;grid-template-columns:250px minmax(0,1fr);gap:16px;align-items:start}
#palette{position:sticky;top:74px;max-height:calc(100vh - 92px);overflow:auto}
.cat{margin:14px 0 6px;font-size:12px;font-weight:700;color:var(--mut);display:flex;align-items:center;gap:7px;text-transform:uppercase;letter-spacing:.04em}
.cat:first-child{margin-top:0}.cat i{width:10px;height:10px;border-radius:3px}
.blk{position:relative;color:#fff;border-radius:8px;padding:8px 10px 8px 12px;margin:7px 0;display:flex;align-items:flex-start;gap:8px;
 font-weight:600;font-size:14px;box-shadow:0 2px 0 rgba(0,0,0,.16);cursor:grab;user-select:none}
.blk::before{content:"";position:absolute;top:-5px;left:18px;width:22px;height:7px;border-radius:0 0 5px 5px;background:inherit}
.blk.robot{background:var(--robot)}.blk.map{background:var(--map)}.blk.lift{background:var(--lift)}.blk.ctl{background:var(--ctl)}
#pal .blk{font-size:13.5px}#pal .blk:hover{filter:brightness(1.06)}
.blk input{border:0;border-radius:12px;padding:3px 9px;color:#0f172a;font-weight:500;min-width:0}
.blk .no{background:rgba(0,0,0,.2);border-radius:10px;padding:0 7px;font-size:12px;min-width:22px;text-align:center}
.blk .wn{flex-basis:100%;background:#fff1f2;color:#b91c1c;border-radius:6px;padding:3px 8px;font-size:12.5px;font-weight:600}
.blk .wn:empty{display:none}.blk input.bad{box-shadow:0 0 0 2px #dc2626}
.blk .ph{background:rgba(255,255,255,.9);color:#334155;border-radius:10px;padding:0 8px;font-size:12px}
.blk .bd{display:flex;flex-wrap:wrap;align-items:center;gap:6px;flex:1;min-width:0;min-height:26px}
.blk .tools{margin-left:auto;display:flex;gap:3px;opacity:.75;flex:none}.blk:hover .tools{opacity:1}
.blk .tools button{background:rgba(255,255,255,.22);border:0;color:#fff;border-radius:6px;width:26px;height:24px;cursor:pointer}
.blk.run{outline:3px solid #fde047;outline-offset:2px;animation:pulse 1s infinite}.blk.done{opacity:.6}.blk.done .no::after{content:" ✓"}
.blk.err{outline:3px solid var(--bad);outline-offset:2px}
@keyframes pulse{50%{outline-color:#fef9c3}}
.hat{background:#ffbf00;color:#3b2c00;border-radius:16px 16px 8px 8px;padding:10px 12px;font-weight:700;display:flex;gap:8px;align-items:center}
.hat input{border:0;border-radius:12px;padding:4px 11px;font-weight:600;width:220px;max-width:55vw}
#stack{min-height:40px}.ins{height:4px;background:var(--acc);border-radius:2px;margin:3px 0}
.dropend{border:2px dashed var(--line);border-radius:10px;padding:14px;color:var(--mut);text-align:center;margin-top:8px;font-size:13px}
.runbar{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin-bottom:14px}
.tb{display:flex;gap:8px;flex-wrap:wrap;align-items:center}.tb .sep{width:1px;height:26px;background:var(--line);margin:0 4px}
/* thông báo */
#toasts{position:fixed;right:18px;bottom:18px;z-index:40;display:flex;flex-direction:column;gap:8px;align-items:flex-end;pointer-events:none}
.toast{background:#0f172a;color:#fff;border-radius:10px;padding:10px 14px;font-size:13.5px;max-width:min(420px,90vw);box-shadow:0 6px 20px rgba(15,23,42,.25);
 animation:tin .15s ease-out}.toast.ok{background:#14532d}.toast.bad{background:#991b1b}
@keyframes tin{from{transform:translateY(8px);opacity:0}}
.btn.wait{opacity:.6;pointer-events:none}
/* đáp ứng */
#scrim{display:none}
@media(max-width:1000px){.g4{grid-template-columns:repeat(2,minmax(0,1fr))}.g32{grid-template-columns:1fr}}
@media(max-width:820px){#side{transform:translateX(-100%)}#side.open{transform:none}#main{margin-left:0}#menu{display:block}
 #scrim.open{display:block;position:fixed;inset:0;background:rgba(15,23,42,.4);z-index:15}
 .bk,.g2{grid-template-columns:1fr}#palette{position:static;max-height:none}.page{padding:14px}.top{padding:8px 12px}}
@media(max-width:520px){.top{flex-wrap:wrap;gap:8px}.job{width:100%;margin-left:0}.job .chip{flex:1;max-width:none}.g4{grid-template-columns:1fr 1fr}.stat .val{font-size:18px}.liftbox{flex-direction:column;align-items:flex-start}.top h1{font-size:16px}}
</style></head><body>
<aside id="side">
 <div class="brand"><div class="logo">A3</div><div><b>Robot A3</b><small>ESP32 · thang máy</small></div></div>
 <nav id="nav">
  <a href="#home" data-p="home"><span class="ic">🏠</span>Tổng quan</a>
  <a href="#blocks" data-p="blocks"><span class="ic">🧩</span>Lộ trình</a>
  <a href="#lift" data-p="lift"><span class="ic">🛗</span>Thang máy</a>
  <a href="#robot" data-p="robot"><span class="ic">🤖</span>Robot</a>
  <a href="#log" data-p="log"><span class="ic">📜</span>Log</a>
 </nav>
 <div class="sfoot">
  <div><span>ESP32</span><span id="sConn"><i class="dot"></i>…</span></div>
  <div><span>Robot</span><span id="sNet">–</span></div>
  <div><span>Thang</span><span id="sLift">–</span></div>
 </div>
</aside>
<div id="scrim" onclick="side(false)"></div>
<div id="main">
 <header class="top"><button id="menu" onclick="side(true)">☰</button><h1 id="title">Tổng quan</h1>
  <div class="job"><span id="jobChip" class="chip" onclick="dismiss()">Rảnh</span><button id="contBtn" class="btn pri" style="display:none" onclick="cont()">⏯ Tiếp tục</button>
  <button class="btn stop" onclick="stopAll()">■ DỪNG</button></div></header>

 <!-- ===== Tổng quan ===== -->
 <section class="page" id="p-home">
  <div class="grid g4">
   <div class="card stat"><div class="lbl">Mạng robot</div><div class="val" id="hNet">–</div><div class="sub" id="hNetS"></div></div>
   <div class="card stat"><div class="lbl">Thang máy</div><div class="val" id="hLift">–</div><div class="sub" id="hLiftS"></div></div>
   <div class="card stat"><div class="lbl">Cửa thang</div><div class="val" id="hHold">–</div><div class="sub"><button class="btn sm" onclick="cmd('nhathang')">Nhả thang</button></div></div>
   <div class="card stat"><div class="lbl">Việc đang chạy</div><div class="val" id="hJob">Rảnh</div><div class="sub" id="hJobS"></div><div class="bar"><i id="hBar"></i></div></div>
  </div>
  <div class="grid g32 mt">
   <div class="card"><h3>▶ Chạy nhanh<span class="r"><a class="btn sm ghost" href="#blocks">Sửa lộ trình →</a></span></h3>
    <div id="hScripts" class="list"></div>
    <h3 class="mt">Lộ trình cố định (config.h)<span class="r hint">sửa / xoá trong config.h rồi nạp lại</span></h3><div id="hRoutes" class="list"></div></div>
   <div class="card"><h3>📜 Log gần đây<span class="r"><a class="btn sm ghost" href="#log">Xem tất cả →</a></span></h3>
    <div class="logv" id="hLog" style="height:330px"></div></div>
  </div>
 </section>

 <!-- ===== Kịch bản ===== -->
 <section class="page" id="p-blocks">
  <div class="card"><div class="tb">
   <select id="sel" class="inp" onchange="pick(this.value)"></select>
   <button class="btn" onclick="addScript()">＋ Mới</button><button class="btn" onclick="dupScript()">⧉ Nhân bản</button>
   <button class="btn" onclick="delScript()">🗑 Xoá</button><span class="sep"></span>
   <button class="btn pri" onclick="save()">💾 Lưu vào ESP32</button><span id="dirty"></span>
   <span style="margin-left:auto" class="tb"><button class="btn sm" onclick="exportJson()">⬇ Xuất</button>
   <label class="btn sm">⬆ Nhập<input type="file" accept=".json" hidden onchange="importJson(this)"></label></span></div></div>
  <div class="bk mt">
   <div id="palette" class="card"><div id="pal"></div>
    <p class="hint">Kéo khối vào lộ trình, hoặc bấm để thêm vào cuối. Kéo khối thả về đây để xoá.</p>
    <button class="btn sm" onclick="loadNames()">↻ Tải tên map/plan</button><p class="hint" id="namesInfo">Gợi ý tên khi gõ (ESP32 đăng nhập robot → web Allytool bị đăng xuất).</p></div>
   <div>
    <div class="card">
     <div class="runbar"><button class="btn go" id="bRun" onclick="run(false)">▶ Chạy</button><button class="btn" id="bStep" onclick="run(true)">⏭ Chạy từng khối</button>
      <span id="runStat" class="hint"></span></div>
     <div class="hat">▶ Lộ trình <input id="name" oninput="rename(this.value)"></div>
     <div id="stack"></div><div class="dropend" id="dropend">Thả khối vào đây</div>
    </div>
    <div class="card mt"><h3>📜 Log</h3><div class="logv" id="bLog" style="height:190px"></div></div>
   </div>
  </div>
 </section>

 <!-- ===== Thang máy ===== -->
 <section class="page" id="p-lift">
  <div class="grid g2">
   <div class="card"><h3>Trạng thái thang</h3>
    <div class="liftbox"><div class="floor"><div><b id="lFloor">–</b><small>tầng</small></div></div>
     <div class="kv"><span>Cửa</span><b id="lDoor">–</b><span>Chuyển động</span><b id="lMot">–</b><span>Sóng LoRa</span><b id="lRssi">–</b>
      <span>Gói cuối</span><b id="lAge">–</b><span>Giữ cửa</span><b id="lHold">–</b></div></div>
    <h3 class="mt">Lỗi / cảnh báo gần đây</h3><div id="lErrs" class="list"></div></div>
   <div class="card"><h3>Gọi thang</h3>
    <div class="flbtns" id="lFloors"></div>
    <div class="row mt"><input id="fl" class="inp" type="number" placeholder="Tầng khác" style="width:130px">
     <button class="btn pri" onclick="callFloor(val('fl'))">Gọi + giữ cửa</button></div>
    <p class="hint">Gọi: ping → gọi tầng → chờ thang tới, mở cửa → giữ cửa. Robot không di chuyển.</p>
    <h3 class="mt">Lệnh lẻ</h3>
    <div class="row"><button class="btn pri" onclick="cmd('nhathang')">Nhả thang</button><button class="btn" onclick="cmd('ping')">Ping</button>
     <button class="btn" onclick="cmd('open')">Mở cửa</button><button class="btn" onclick="cmd('close')">Đóng cửa</button>
     <button class="btn" onclick="cmd('hold')">Giữ cửa</button><button class="btn" onclick="cmd('release')">Thôi giữ</button><button class="btn" onclick="cmd('clear')">Xoá lệnh gọi</button></div></div>
  </div>
 </section>

 <!-- ===== Robot ===== -->
 <section class="page" id="p-robot">
  <div class="grid g32">
   <div class="card"><h3>Bản đồ & plan<span class="r"><button class="btn sm" onclick="loadNames()">↻ Tải từ robot</button></span></h3>
    <div id="rMaps"><div class="empty">Bấm “Tải từ robot” để xem bản đồ và plan.<br><span class="hint">ESP32 đăng nhập robot → web Allytool sẽ bị đăng xuất.</span></div></div></div>
   <div>
    <div class="card"><h3>Nhiệm vụ</h3>
     <div class="row"><button class="btn" onclick="cmd('status')">Đọc trạng thái</button><button class="btn" onclick="cmd('floors')">Kiểm tra config</button></div>
     <div class="row"><button class="btn" onclick="cmd('quit')">Dừng nhiệm vụ (quit)</button><button class="btn" onclick="ask('Robot về sạc?')&&cmd('charge')">Về sạc</button></div></div>
    <div class="card mt"><h3>Chạy plan theo tên</h3>
     <div class="row"><input id="rPlan" class="inp" list="dl-plans" placeholder="vd EL_WAIT" style="flex:1">
      <button class="btn go" onclick="val('rPlan')&&ask('Robot chạy plan '+val('rPlan')+'?')&&cmd('run '+val('rPlan'))">▶ Chạy</button></div>
     <p class="hint">Chạy trên bản đồ hiện tại, xong tự hủy về sạc.</p></div>
    <div class="card mt"><h3>Định vị</h3>
     <div class="row"><button class="btn" onclick="cmd('locate')">Định vị tại cabin (config.h)</button></div>
     <div class="row"><input id="lx" class="inp" type="number" step="any" placeholder="x" style="width:80px"><input id="ly" class="inp" type="number" step="any" placeholder="y" style="width:80px">
      <input id="lyaw" class="inp" type="number" step="any" placeholder="hướng °" style="width:96px">
      <button class="btn" onclick="val('lx')&&val('ly')&&val('lyaw')&&cmd(`locate ${val('lx')} ${val('ly')} ${val('lyaw')}`)">Định vị</button></div></div>
   </div>
  </div>
 </section>

 <!-- ===== Log ===== -->
 <section class="page" id="p-log">
  <div class="card"><div class="row"><input id="lgFilter" class="inp" placeholder="Lọc log…" style="flex:1" oninput="drawLogs()">
   <label class="hint"><input type="checkbox" id="lgAuto" checked> Tự cuộn</label><button class="btn sm" onclick="logs=[];drawLogs()">Xoá màn hình</button></div>
   <div class="logv mt" id="lgBox" style="height:calc(100vh - 290px);min-height:260px"></div>
   <div class="row mt"><input id="raw" class="inp" style="flex:1" placeholder="Gõ lệnh như Serial, vd: help, status, routes…" onkeydown="if(event.key=='Enter'){cmd(this.value);this.value=''}">
    <button class="btn pri" onclick="cmd(val('raw'));q('raw').value=''">Gửi</button></div></div>
 </section>
</div>
<div id="toasts"></div><datalist id="dl-plans"></datalist><datalist id="dl-maps"></datalist>
<script>
const q=id=>document.getElementById(id),val=id=>q(id).value.trim(),ask=m=>confirm(m);
const esc=s=>String(s??'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
let ackSeq=null,ackPending=false,runOff=0,prevLift='',prevCmd='',st=null,logs=[],since=0,scripts=[],cur=0,dirty=false,runSig=null,names=null;
const TITLES={home:'Tổng quan',blocks:'Lộ trình',lift:'Thang máy',robot:'Robot',log:'Log'};
// ---------- điều hướng ----------
function side(o){q('side').classList.toggle('open',o);q('scrim').classList.toggle('open',o)}
function go(){let p=(location.hash||'').slice(1);if(location.pathname=='/blocks'&&!p)p='blocks';if(!TITLES[p])p='home';
 document.querySelectorAll('.page').forEach(e=>e.classList.toggle('on',e.id=='p-'+p));
 document.querySelectorAll('#nav a').forEach(a=>a.classList.toggle('on',a.dataset.p==p));q('title').textContent=TITLES[p];side(false);drawLogs()}
window.onhashchange=go;
// ---------- gọi ESP32 ----------
function toast(m,k){const t=document.createElement('div');t.className='toast '+(k||'');t.textContent=m;q('toasts').appendChild(t);setTimeout(()=>t.remove(),k=='bad'?6000:3500)}
async function cmd(c){if(!c)return;const b=document.activeElement&&document.activeElement.tagName=='BUTTON'?document.activeElement:null;
 if(b){b.classList.add('wait');setTimeout(()=>b.classList.remove('wait'),1200)}
 try{const r=await fetch('/api/cmd',{method:'POST',body:c});if(!r.ok)toast(await r.text(),'bad');else toast('Đã gửi: '+c)}catch(e){toast('Mất kết nối tới ESP32','bad')}setTimeout(poll,250)}
async function post(url,body){const r=await fetch(url,{method:'POST',body:typeof body=='string'?body:JSON.stringify(body)});const t=await r.text();if(!r.ok)throw new Error(t);return t}
async function cont(){await post('/api/script/cont','');poll()}
function callFloor(f){if(f===''||f==null)return;if(ask('Gọi thang THẬT tới tầng '+f+' và giữ cửa?'))cmd('goithang '+f)}
// ---------- log ----------
function cls(l){return/✘|lỗi|Lỗi|LỖI|MẤT|thất bại|⚠/.test(l)?'e':/✔|XONG/.test(l)?'k':/\] > /.test(l)?'c':''}
function logHtml(a){return a.map(l=>`<span class="${cls(l)}">${esc(l)}</span>`).join('\n')}
function fill(id,a){const b=q(id);if(!b||!b.offsetParent)return;const end=b.scrollTop+b.clientHeight>=b.scrollHeight-24;b.innerHTML=logHtml(a);if(end||id!='lgBox'||q('lgAuto').checked)b.scrollTop=b.scrollHeight}
function drawLogs(){const f=val('lgFilter').toLowerCase();fill('lgBox',f?logs.filter(l=>l.toLowerCase().includes(f)):logs);fill('hLog',logs.slice(-60));fill('bLog',logs.slice(-60))}
// ---------- trạng thái ----------
function rssiBars(r){const n=r>-75?4:r>-90?3:r>-105?2:r>-118?1:0;return`<span class="rssi">${[5,8,11,14].map((h,i)=>`<i style="height:${h}px" class="${i<n?'on':''}"></i>`).join('')}</span>`}
function paint(){if(!st)return;const L=st.lift,ss=st.script;
 const net=st.net?(st.login?['ok','Đã kết nối']:['warn','Chưa đăng nhập']):['bad','Mất kết nối'];
 q('sNet').innerHTML=`<i class="dot ${net[0]}"></i>${net[1]}`;q('hNet').textContent=st.net?st.link:'Không có';q('hNetS').textContent=st.net?`ESP32 ${st.ip} · ${net[1].toLowerCase()}`:'Kiểm tra cáp Ethernet';
 const liftOk=L.radio&&L.valid&&L.alive;
 q('sLift').innerHTML=!L.radio?'<i class="dot bad"></i>LoRa lỗi':!L.valid?'<i class="dot warn"></i>Chưa nghe':`<i class="dot ${L.alive?'ok':'bad'}"></i>Tầng ${L.floor}`;
 q('hLift').textContent=!L.radio?'LoRa lỗi':!L.valid?'Chưa nghe thấy':`Tầng ${L.floor}`;
 q('hLiftS').innerHTML=liftOk?`${rssiBars(L.rssi)}cửa ${esc(L.door)}, ${esc(L.motion)}`:L.valid?'<span style="color:var(--bad)">Mất tín hiệu</span>':'Chờ gói trạng thái từ thang';
 q('hHold').innerHTML=st.hold?'<span style="color:var(--warn)">Đang giữ</span>':'Không giữ';
 q('lFloor').textContent=L.valid?L.floor:'–';q('lDoor').textContent=L.valid?L.door:'–';q('lMot').textContent=L.valid?L.motion:'–';
 q('lRssi').innerHTML=L.valid?`${rssiBars(L.rssi)}${L.rssi} dBm`:'–';q('lAge').innerHTML=L.age>=0?(L.alive?`${(L.age/1000).toFixed(1)} s trước`:`<span style="color:var(--bad)">${Math.round(L.age/1000)} s trước – mất tín hiệu</span>`):'–';
 q('lHold').innerHTML=st.hold?'<span style="color:var(--warn)">Đang giữ cửa</span>':'Không';
 q('lErrs').innerHTML=L.errs&&L.errs.length?L.errs.map(e=>`<div class="li"><span class="chip ${/E/.test(e.code[1])?'bad':'warn'}">${esc(e.code)}</span><div class="grow">${esc(e.text)}</div><span class="hint">${e.ago}s</span></div>`).join(''):'<div class="hint">Không có</div>';
 // việc
 const chip=q('jobChip');let txt='Rảnh',c='',pct=0;
 if(ss&&ss.active){txt=ss.waiting?`⏸ ${ss.name}: chờ Tiếp tục (khối ${ss.block+1}/${ss.count})`:`▶ ${ss.name}: khối ${ss.block+1}/${ss.count}`;c=ss.waiting?'warn':'acc';pct=100*Math.max(0,ss.block)/ss.count}
 else if(st.active){txt='▶ '+st.step;c='acc'}
 else if(st.cmd||st.liftCmd){txt='⏳ Đang chạy lệnh: '+[st.cmd,st.liftCmd].filter(x=>x).join(', ')+(st.queued?` (+${st.queued} chờ)`:'');c='acc'}
 else if(fresh()&&ss&&ss.ran&&ss.failed>=0){txt=`✘ ${ss.name}: lỗi ở khối ${ss.failed+runOff+1} ✕`;c='bad'}
 else if(fresh()&&!st.lastOk){txt='✘ Việc trước lỗi – xem log ✕';c='bad'}
 else if(fresh()&&st.lastOk){txt='✔ Việc trước xong ✕';c='ok'}
 chip.textContent=txt;chip.className='chip '+c;chip.title=/✕$/.test(txt)?'Bấm để ẩn':'';chip.style.cursor=/✕$/.test(txt)?'pointer':'';q('contBtn').style.display=ss&&ss.waiting?'':'none';
 q('hJob').textContent=st.active?(ss&&ss.active?ss.name:'Đang chạy'):'Rảnh';q('hJobS').textContent=st.active?st.step:txt.replace(/ ✕$/,'');q('hBar').style.width=(st.active?pct:0)+'%';
 if(!q('hRoutes').dataset.done){q('hRoutes').dataset.done=1;
  q('hRoutes').innerHTML=st.routes.length?st.routes.map(r=>`<div class="li"><div class="grow"><div class="nm">${esc(r.name)}</div><div class="ds">${esc(r.desc)}</div></div>
   <button class="btn sm go" onclick="ask('Chạy lộ trình ${esc(r.name)}? Robot di chuyển và gọi thang thật.')&&cmd('route ${esc(r.name)}')">▶ Chạy</button></div>`).join(''):'<div class="hint">Không có</div>';
  q('lFloors').innerHTML=st.floors.filter(f=>f.lift>-128).map(f=>`<button class="flbtn" onclick="callFloor(${f.lift})"><b>${f.lift}</b><span>${esc(f.name)}</span></button>`).join('')||'<div class="hint">Chưa điền lift_floor trong config.h</div>'}
 paintRun()}
async function poll(){try{st=await (await fetch('/api/state')).json();
  if(ackSeq===null)ackSeq=st.active?st.jobSeq-1:st.jobSeq; // mở / tải lại trang: không hiện kết quả việc cũ
  if(ackPending&&!st.active){ackSeq=st.jobSeq;ackPending=false}paint();
  const l=await (await fetch('/api/log?since='+since)).json();if(l.next<since)logs=[];
  if(l.lines.length){logs.push(...l.lines);if(logs.length>1500)logs=logs.slice(-1200);drawLogs()}since=l.next;
  if(prevLift&&!st.liftCmd){const r=[...logs].reverse().find(x=>/Thang: .*→/.test(x));if(r){const m=r.replace(/^\[[^\]]*\]\s*/,'');toast(m,/→ OK/.test(m)?'ok':'bad')}}
  if(prevCmd&&!st.cmd)toast('Xong: '+prevCmd);
  prevLift=st.liftCmd;prevCmd=st.cmd;
  q('sConn').innerHTML='<i class="dot ok"></i>Đã kết nối'}
 catch(e){q('sConn').innerHTML='<i class="dot bad"></i>Mất kết nối'}}
// ---------- robot: bản đồ & plan ----------
async function loadNames(){q('namesInfo').textContent='Đang tải…';q('rMaps').innerHTML='<div class="empty">Đang tải…</div>';
 try{const r=await fetch('/api/robot/names');if(!r.ok)throw new Error(await r.text());names=await r.json();
  q('dl-maps').innerHTML=names.maps.map(m=>`<option value="${esc(m.name)}">`).join('');
  const pl={};names.maps.forEach(m=>m.plans.forEach(p=>(pl[p]=pl[p]||[]).push(m.name)));
  q('dl-plans').innerHTML=Object.keys(pl).map(p=>`<option value="${esc(p)}" label="${esc(pl[p].join(', '))}">`).join('');
  document.querySelectorAll('datalist[data-pm]').forEach(e=>e.remove());
  names.maps.forEach((m,k)=>{const d=document.createElement('datalist');d.id='dl-p-'+k;d.dataset.pm=1;d.innerHTML=m.plans.map(p=>`<option value="${esc(p)}">`).join('');document.body.appendChild(d)});
  if(S())render();
  q('namesInfo').textContent=`Robot đang ở: ${names.current||'?'} · ${names.maps.length} bản đồ, ${Object.keys(pl).length} tên plan`;
  q('rMaps').innerHTML=names.maps.map(m=>{const c=m.name==names.current;return`<div class="maprow ${c?'cur':''}"><div class="hd"><b>🗺 ${esc(m.name)}</b>${c?'<span class="chip acc">Đang dùng</span>':
   `<button class="btn sm" data-sw="${esc(m.name)}">Đổi sang</button>`}</div><div class="plans">${m.plans.length?m.plans.map(p=>`<span class="pl">${esc(p)}${c?`<button title="Chạy" data-run="${esc(p)}">▶</button>`:''}</span>`).join(''):'<span class="hint">Không có plan</span>'}</div></div>`}).join('')||'<div class="empty">Robot chưa có bản đồ</div>';
  q('rMaps').querySelectorAll('[data-sw]').forEach(b=>b.onclick=()=>ask('Đổi robot sang bản đồ '+b.dataset.sw+'?')&&cmd('switch '+b.dataset.sw).then(()=>setTimeout(loadNames,15000)));
  q('rMaps').querySelectorAll('[data-run]').forEach(b=>b.onclick=()=>ask('Robot chạy plan '+b.dataset.run+'?')&&cmd('run '+b.dataset.run))}
 catch(e){q('namesInfo').textContent='Không tải được: '+e.message;q('rMaps').innerHTML=`<div class="empty">Không tải được: ${esc(e.message)}</div>`}}
// ---------- kịch bản ghép khối ----------
const CAT={robot:'Robot',map:'Bản đồ',lift:'Thang máy',ctl:'Điều khiển'};
const DEF={
 plan:{c:'robot',p:['Chạy plan',{f:'a',l:'plans',w:9},'trên bản đồ',{f:'m',l:'maps',w:10}],d:{a:'',m:''}},charge:{c:'robot',p:['Về sạc']},quit:{c:'robot',p:['Dừng nhiệm vụ robot']},
 switch:{c:'map',p:['Đổi bản đồ',{f:'a',l:'maps',w:11}],d:{a:''}},loccab:{c:'map',p:['Định vị tại cabin']},
 locxy:{c:'map',p:['Định vị x',{f:'x',n:1,w:4},'y',{f:'y',n:1,w:4},'hướng',{f:'yaw',n:1,w:4},'°'],d:{x:0,y:0,yaw:0}},
 call:{c:'lift',p:['Gọi thang tới tầng',{f:'n',n:1,w:3},'→ chờ mở → giữ cửa'],d:{n:1}},free:{c:'lift',p:['Nhả thang (thôi giữ + đóng)']},
 ping:{c:'lift',p:['Ping thang']},hold:{c:'lift',p:['Giữ cửa']},release:{c:'lift',p:['Thôi giữ cửa']},open:{c:'lift',p:['Mở cửa']},close:{c:'lift',p:['Đóng cửa']},
 wait:{c:'ctl',p:['Chờ',{f:'n',n:1,w:3},'giây'],d:{n:5}},pause:{c:'ctl',p:['⏸ Chờ bấm Tiếp tục']},log:{c:'ctl',p:['Ghi log',{f:'a',w:12}],d:{a:''}}};
const SAMPLE={name:'12A_A10',blocks:[{t:'plan',a:'EL_WAIT',m:'Building 12A'},{t:'call',n:13},{t:'plan',a:'EL_IN',m:'Building 12A'},{t:'free'},{t:'call',n:1},
 {t:'switch',a:'Building A10_1'},{t:'loccab'},{t:'wait',n:5},{t:'plan',a:'EL_OUT',m:'Building A10_1'},{t:'free'}]};
const S=()=>scripts[cur];
function setDirty(v){dirty=v;q('dirty').innerHTML=v?'<span class="chip warn">● Chưa lưu</span>':'<span class="chip ok">Đã lưu</span>'}
function blockHtml(b,i){const d=DEF[b.t];if(!d)return'';let h=i==null?'<span class="bd">':`<span class="bd"><span class="no">${i+1}</span>`;
 for(const p of d.p){if(typeof p=='string'){h+=`<span>${esc(p)}</span>`;continue}
  h+=i==null?'<span class="ph">…</span>':`<input data-i="${i}" data-f="${p.f}" ${p.n?'type="number" step="any"':''} ${p.l?`list="${p.f=='a'&&b.t=='plan'?planList(b.m):'dl-'+p.l}"`:''} style="width:${p.w+1.5}em" value="${esc(b[p.f]??'')}">`}
 if(i!=null&&b.t=='plan')h+=`<span class="wn" data-w="${i}"></span>`;
 h+='</span>';
 if(i!=null)h+=`<span class="tools"><button title="Chạy riêng khối này" data-a="one" data-i="${i}">▶</button><button title="Chạy từ khối này, từng khối" data-a="from" data-i="${i}">⏭</button><button title="Lên" data-a="up" data-i="${i}">↑</button><button title="Xuống" data-a="down" data-i="${i}">↓</button><button title="Nhân bản" data-a="dup" data-i="${i}">⧉</button><button title="Xoá" data-a="del" data-i="${i}">✕</button></span>`;
 return h}
function palette(){let h='';for(const c in CAT){h+=`<div class="cat"><i style="background:var(--${c})"></i>${CAT[c]}</div>`;
  for(const t in DEF)if(DEF[t].c==c)h+=`<div class="blk ${c}" draggable="true" data-new="${t}">${blockHtml({t},null)}</div>`}
 q('pal').innerHTML=h;q('pal').querySelectorAll('[data-new]').forEach(e=>{e.ondragstart=ev=>ev.dataTransfer.setData('text','new:'+e.dataset.new);e.onclick=()=>insert(newBlock(e.dataset.new),S().blocks.length)})}
function newBlock(t){return Object.assign({t},JSON.parse(JSON.stringify(DEF[t].d||{})))}
function insert(b,at){S().blocks.splice(at,0,b);setDirty(true);render()}
function selList(){q('sel').innerHTML=scripts.map((s,i)=>`<option value="${i}" ${i==cur?'selected':''}>${esc(s.name)}</option>`).join('')}
function render(){selList();q('name').value=S().name;const sk=q('stack');
 sk.innerHTML=S().blocks.map((b,i)=>`<div class="blk ${DEF[b.t]?DEF[b.t].c:'ctl'}" draggable="true" data-i="${i}">${blockHtml(b,i)}</div>`).join('');
 sk.querySelectorAll('.blk').forEach(e=>e.ondragstart=ev=>{if(ev.target.tagName=='INPUT'){ev.preventDefault();return}ev.dataTransfer.setData('text','move:'+e.dataset.i)});
 sk.querySelectorAll('input').forEach(e=>e.oninput=()=>{const b=S().blocks[e.dataset.i];b[e.dataset.f]=e.type=='number'?(e.value===''?'':Number(e.value)):e.value;
  if(b.t=='plan'&&e.dataset.f=='m'){const a=sk.querySelector(`input[data-i="${e.dataset.i}"][data-f="a"]`);if(a)a.setAttribute('list',planList(b.m))}
  setDirty(true);hints();paintRun()});
 sk.querySelectorAll('button[data-a]').forEach(e=>e.onclick=()=>{const i=+e.dataset.i,B=S().blocks,a=e.dataset.a;
  if(a=='one'||a=='from')return runPart(i,a=='one');
  if(a=='up'&&i>0)[B[i-1],B[i]]=[B[i],B[i-1]];if(a=='down'&&i<B.length-1)[B[i+1],B[i]]=[B[i],B[i+1]];
  if(a=='dup')B.splice(i+1,0,JSON.parse(JSON.stringify(B[i])));if(a=='del')B.splice(i,1);setDirty(true);render()});
 hints();paintRun();renderHomeScripts()}
// Plan theo bản đồ: datalist riêng từng bản đồ (sau khi tải tên từ robot)
function planList(m){if(names){const k=names.maps.findIndex(x=>x.name==m);if(k>=0)return'dl-p-'+k}return'dl-plans'}
// Lần theo bản đồ robot qua từng khối: gợi ý ô bản đồ trống, cảnh báo khi ghi sai bản đồ / plan không có
function hints(){let map=names?names.current:'';const B=S().blocks,sk=q('stack');
 B.forEach((b,i)=>{if(b.t=='switch'&&b.a)map=b.a;if(b.t!='plan')return;
  const mi=sk.querySelector(`input[data-i="${i}"][data-f="m"]`),ai=sk.querySelector(`input[data-i="${i}"][data-f="a"]`),w=sk.querySelector(`[data-w="${i}"]`);if(!mi||!w)return;
  mi.placeholder=map?map+' (tự)':'bản đồ hiện tại';let msg='';
  if(b.m&&map&&b.m!=map)msg=`⚠ Lúc này robot ở “${map}”, không phải “${b.m}” – thêm khối Đổi bản đồ phía trên?`;
  else if(names&&b.a){const mm=names.maps.find(x=>x.name==(b.m||map));if(mm&&!mm.plans.includes(b.a))msg=`⚠ Bản đồ “${mm.name}” không có plan “${b.a}”`;
   else if(b.m&&!names.maps.some(x=>x.name==b.m))msg=`⚠ Robot không có bản đồ “${b.m}”`}
  w.textContent=msg;mi.classList.toggle('bad',!!msg&&msg.includes('bản đồ “'+b.m));ai&&ai.classList.toggle('bad',msg.includes('plan'))})}
function dropIndex(y){const els=[...q('stack').querySelectorAll('.blk')];for(let i=0;i<els.length;i++){const r=els[i].getBoundingClientRect();if(y<r.top+r.height/2)return i}return els.length}
function showIns(at){q('stack').querySelectorAll('.ins').forEach(e=>e.remove());if(at==null)return;const els=q('stack').querySelectorAll('.blk'),d=document.createElement('div');d.className='ins';
 if(at<els.length)q('stack').insertBefore(d,els[at]);else q('stack').appendChild(d)}
function onDrop(ev,at){ev.preventDefault();showIns(null);const s=ev.dataTransfer.getData('text');if(!s)return;
 if(s.startsWith('new:'))insert(newBlock(s.slice(4)),at);
 else if(s.startsWith('move:')){const from=+s.slice(5),B=S().blocks,[b]=B.splice(from,1);B.splice(at>from?at-1:at,0,b);setDirty(true);render()}}
for(const id of['stack','dropend']){const e=q(id);const at=ev=>id=='stack'?dropIndex(ev.clientY):S().blocks.length;
 e.ondragover=ev=>{ev.preventDefault();showIns(at(ev))};e.ondragleave=()=>showIns(null);e.ondrop=ev=>onDrop(ev,at(ev))}
q('palette').ondragover=ev=>ev.preventDefault();
q('palette').ondrop=ev=>{ev.preventDefault();const s=ev.dataTransfer.getData('text');if(s.startsWith('move:')){S().blocks.splice(+s.slice(5),1);setDirty(true);render()}};
function pick(i){cur=+i;render()}
function uniq(n){let k=n,i=2;while(scripts.some(s=>s.name==k))k=n+'_'+i++;return k}
function addScript(){const n=prompt('Tên lộ trình:',uniq('kich_ban'));if(!n)return;scripts.push({name:uniq(n.trim()),blocks:[]});cur=scripts.length-1;setDirty(true);render()}
function dupScript(){const c=JSON.parse(JSON.stringify(S()));c.name=uniq(c.name);scripts.push(c);cur=scripts.length-1;setDirty(true);render()}
function delScript(){if(!ask('Xoá lộ trình '+S().name+'? (bấm Lưu để xoá hẳn trên ESP32)'))return;scripts.splice(cur,1);if(!scripts.length)scripts.push({name:'kich_ban',blocks:[]});cur=0;setDirty(true);render()}
function rename(v){S().name=v;setDirty(true);selList();renderHomeScripts()}
function clean(s){return{name:s.name.trim(),blocks:s.blocks.map(b=>{const o={t:b.t};for(const k of['a','m','n','x','y','yaw'])if(k in b&&!(k=='m'&&b[k]===''))o[k]=b[k];return o})}}
async function save(){try{await post('/api/scripts',{scripts:scripts.map(clean)});setDirty(false);renderHomeScripts()}catch(e){alert('Chưa lưu: '+e.message)}}
function exportJson(){const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([JSON.stringify({scripts:scripts.map(clean)},null,1)],{type:'application/json'}));a.download='kich_ban_a3.json';a.click()}
function importJson(inp){const f=inp.files[0];if(!f)return;f.text().then(t=>{try{const d=JSON.parse(t);if(!Array.isArray(d.scripts))throw 0;
 for(const s of d.scripts){s.name=uniq(s.name||'nhap');scripts.push(s)}cur=scripts.length-1;setDirty(true);render()}catch(e){alert('File không đúng định dạng')}});inp.value=''}
async function runScript(s,step,off=0,msg){if(!s.blocks.length)return alert('Lộ trình chưa có khối');
 const blocks=s.blocks.slice(off,msg&&msg.one?off+1:undefined);
 if(!ask(msg?msg.text:`${step?'Chạy TỪNG KHỐI':'Chạy'} lộ trình "${s.name}"? Robot có thể di chuyển và gọi thang thật.`))return;
 try{await post('/api/script/run',{name:s.name,step,blocks});runSig=JSON.stringify(s);runOff=off;poll()}catch(e){alert(e.message)}}
// Chạy riêng 1 khối, hoặc từ khối i tới hết theo từng khối (để thử 1 bước giữa lộ trình)
function runPart(i,one){const s=clean(S());
 runScript(s,!one,i,{one,text:one?`Chạy RIÊNG khối ${i+1} của "${s.name}"? Robot / thang có thể chạy thật.`:
  `Chạy TỪNG KHỐI từ khối ${i+1} tới hết "${s.name}"? Mỗi khối xong sẽ chờ bấm Tiếp tục.`})}
// Kết quả việc: chỉ hiện kết quả MỚI (sau khi trang mở và chưa bấm ẩn / DỪNG)
function fresh(){return !!st&&(st.active||(ackSeq!==null&&st.jobSeq>ackSeq))}
function dismiss(){if(st&&!st.active){ackSeq=st.jobSeq;paint()}}
function stopAll(){ackPending=true;cmd('stop');if(st&&!st.active)dismiss()}
function run(step){runScript(clean(S()),step)}
function renderHomeScripts(){q('hScripts').innerHTML=scripts.filter(s=>s.blocks.length).map(s=>{const i=scripts.indexOf(s);
 return`<div class="li"><div class="grow"><div class="nm">${esc(s.name)}</div><div class="ds">${s.blocks.length} khối · ${esc(s.blocks.filter(b=>b.t=='plan').map(b=>b.a+(b.m?' @'+b.m:'')).join(' → ')||'—')}</div></div>
 <button class="btn sm ghost" title="Sửa" onclick="cur=${i};render();location.hash='#blocks'">✎</button><button class="btn sm ghost" title="Xoá" onclick="delSaved(${i})">🗑</button>
 <button class="btn sm" onclick="runScript(clean(scripts[${i}]),true)">⏭ Từng khối</button><button class="btn sm go" onclick="runScript(clean(scripts[${i}]),false)">▶ Chạy</button></div>`}).join('')||'<div class="empty">Chưa có lộ trình – tạo ở mục <a href="#blocks">Lộ trình</a></div>'}
// Xoá 1 lộ trình: chỉ xoá đúng lộ trình đó trong bản đã lưu trên ESP32 (không lưu kèm các sửa đổi chưa lưu khác)
async function delSaved(i){const name=scripts[i].name,ss=st&&st.script;
 if(ss&&ss.active&&ss.name==name)return alert('Lộ trình đang chạy – bấm DỪNG trước');
 if(!ask(`Xoá lộ trình "${name}"? Không khôi phục được (trừ khi đã Xuất file).`))return;
 try{const d=await (await fetch('/api/scripts')).json();const list=(d.scripts||[]).filter(s=>s.name!=name);
  if(list.length!=(d.scripts||[]).length)await post('/api/scripts',{scripts:list});
  scripts.splice(i,1);if(!scripts.length)scripts.push({name:'kich_ban',blocks:[]});if(cur>=scripts.length)cur=0;render()}
 catch(e){alert('Chưa xoá được: '+e.message)}}
function paintRun(){const els=q('stack').querySelectorAll('.blk');els.forEach(e=>e.classList.remove('run','done','err'));
 const ss=st&&st.script,busy=!!(st&&st.active);q('bRun').disabled=q('bStep').disabled=busy;
 sk_busy(busy);
 if(!ss||!ss.ran||!fresh()){q('runStat').textContent='';return}
 const hide=' <button class="btn sm ghost" onclick="dismiss()">✕ Ẩn</button>';
 q('runStat').innerHTML=ss.active?(ss.waiting?'⏸ Chờ bấm Tiếp tục':'⏳ '+esc(st.step)):ss.failed>=0?`<span style="color:var(--bad)">✘ Lỗi ở khối ${ss.failed+runOff+1} – xem log</span>${hide}`:
  ss.block>=ss.count?`<span style="color:var(--ok)">✔ Xong</span>${hide}`:hide;
 if(runSig!==JSON.stringify(clean(S())))return;
 const a=runOff,z=runOff+ss.count;
 els.forEach((e,i)=>{if(i<a||i>=z)return;const k=i-a;if(k<ss.block||ss.block>=ss.count)e.classList.add('done');if(k==ss.block&&ss.active)e.classList.add('run');if(k==ss.failed&&!ss.active)e.classList.add('err')})}
// Đang chạy thì khoá nút chạy theo khối
function sk_busy(b){q('stack').querySelectorAll('button[data-a="one"],button[data-a="from"]').forEach(x=>x.disabled=b)}
window.onbeforeunload=()=>dirty?'Chưa lưu':undefined;
(async()=>{go();palette();
 try{const d=await (await fetch('/api/scripts')).json();scripts=d.scripts||[]}catch(e){}
 if(!scripts.length){scripts=[JSON.parse(JSON.stringify(SAMPLE))];render();setDirty(true)}else{render();setDirty(false)}
 poll();setInterval(poll,1000)})();
</script></body></html>)HTML";
