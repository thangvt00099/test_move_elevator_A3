#pragma once
// Giao diện web điều khiển (1 trang): http://192.168.4.1
//   #home   Tổng quan  – việc đang chạy, trạng thái robot / thang, chạy nhanh lộ trình, log gần đây
//   #blocks Lộ trình   – ghép khối kiểu Scratch, lưu vào ESP32, chạy cả bài / từng khối / riêng 1 khối
//   #lift   Thang máy  – trạng thái thang, gọi / nhả / cửa
//   #robot  Robot      – bản đồ, plan, định vị, nhiệm vụ
//   #log    Log        – log đầy đủ, lọc, gõ lệnh như Serial
// Máy tính: sidebar bên trái. Điện thoại: thanh tab dưới đáy. Có chế độ sáng / tối (lưu trong trình duyệt).
inline constexpr char UI_PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="vi"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#0d1426"><title>Robot A3 · ESP32</title>
<script>document.documentElement.dataset.theme=localStorage.a3theme||(matchMedia('(prefers-color-scheme: dark)').matches?'dark':'light')</script>
<style>
:root{--bg:#f4f6fb;--bg2:#eef1f8;--card:#fff;--ink:#0f172a;--ink2:#334155;--mut:#6b7590;--line:#e4e8f1;--line2:#d5dbe8;--hov:#f6f8fc;
--acc:#4f5ff6;--acc2:#6d4ff6;--accS:#eceeff;--accT:#3340c9;--ok:#12a150;--okS:#e3f7ec;--okT:#0b6b35;--warn:#d98a07;--warnS:#fff4dc;--warnT:#8a5300;
--bad:#e0383e;--badS:#ffe8e8;--badT:#a3151b;--sh:0 1px 2px rgba(16,24,40,.04),0 4px 16px rgba(16,24,40,.05);--shH:0 10px 30px rgba(16,24,40,.12);
--side:#0d1426;--side2:#18213a;--sideTx:#a7b1c9;--robot:#4c97ff;--map:#9a6bff;--lift:#ff8c1a;--ctl:#36b55a;--r:16px;--dot:#d9deea;--inpBg:#fff}
[data-theme=dark]{--bg:#0a0f1d;--bg2:#0e1424;--card:#121a2d;--ink:#e7ebf5;--ink2:#c3cadb;--mut:#8792ad;--line:#1f2942;--line2:#2b3754;--hov:#172038;
--accS:#1f2550;--accT:#a9b2ff;--okS:#0f2e21;--okT:#6fe0a0;--warnS:#33270c;--warnT:#f5c56b;--badS:#3a1418;--badT:#ff9b9f;
--sh:0 1px 2px rgba(0,0,0,.3),0 6px 20px rgba(0,0,0,.25);--shH:0 12px 32px rgba(0,0,0,.45);--side:#070b16;--side2:#141c31;--dot:#1c2540;--inpBg:#0d1424}
*{box-sizing:border-box}html,body{height:100%}
body{margin:0;font:14.5px/1.5 "Inter",system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--ink);-webkit-font-smoothing:antialiased;transition:background .2s}
button,input,select{font:inherit;color:inherit}a{color:var(--acc)}
.i{width:18px;height:18px;flex:none;fill:none;stroke:currentColor;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}.i.f{fill:currentColor;stroke:none}.i.s{width:15px;height:15px}
/* ---------- sidebar ---------- */
#side{position:fixed;inset:0 auto 0 0;width:248px;background:var(--side);color:var(--sideTx);display:flex;flex-direction:column;z-index:20;
 background-image:radial-gradient(120% 60% at 0 0,rgba(79,95,246,.22),transparent 60%)}
.brand{display:flex;align-items:center;gap:12px;padding:22px 20px 18px}
.logo{width:40px;height:40px;border-radius:12px;background:linear-gradient(135deg,#5b6cff,#9a5bff);display:grid;place-items:center;color:#fff;font-weight:800;letter-spacing:-.02em;box-shadow:0 6px 18px rgba(91,108,255,.45)}
.brand b{color:#fff;font-size:15.5px;display:block;letter-spacing:-.01em}.brand small{color:#7c87a3;font-size:12px}
.navh{padding:14px 22px 6px;font-size:11px;font-weight:700;letter-spacing:.09em;text-transform:uppercase;color:#56607a}
#side nav{padding:0 12px;display:flex;flex-direction:column;gap:2px}
#side nav a{position:relative;display:flex;align-items:center;gap:12px;padding:10px 12px;border-radius:10px;color:var(--sideTx);text-decoration:none;font-weight:500;transition:background .15s,color .15s}
#side nav a:hover{background:var(--side2);color:#fff}
#side nav a.on{background:linear-gradient(90deg,rgba(91,108,255,.28),rgba(91,108,255,.08));color:#fff}
#side nav a.on::before{content:"";position:absolute;left:-12px;top:9px;bottom:9px;width:3px;border-radius:0 3px 3px 0;background:#7c8bff}
#side nav a .i{opacity:.85}#side nav a.on .i{color:#9aa6ff;opacity:1}
.sfoot{margin:auto 12px 12px;padding:14px;border-radius:14px;background:rgba(255,255,255,.04);border:1px solid rgba(255,255,255,.06);font-size:12.5px;display:grid;gap:9px}
.sfoot>div{display:flex;justify-content:space-between;align-items:center;gap:8px}.sfoot>div>span:first-child{color:#6f7a95}.sfoot>div>span:last-child{color:#d5dbea;font-weight:500}
.theme{display:flex;align-items:center;justify-content:center;gap:8px;border:1px solid rgba(255,255,255,.08);background:transparent;color:var(--sideTx);border-radius:9px;padding:7px;cursor:pointer;margin-top:2px}
.theme:hover{background:var(--side2);color:#fff}
.dot{display:inline-block;width:8px;height:8px;border-radius:50%;margin-right:7px;vertical-align:1px;background:#64748b;flex:none}
.dot.ok{background:#22c55e;box-shadow:0 0 0 3px rgba(34,197,94,.18)}.dot.bad{background:#ef4444;box-shadow:0 0 0 3px rgba(239,68,68,.18)}.dot.warn{background:#f59e0b;box-shadow:0 0 0 3px rgba(245,158,11,.18)}
/* ---------- khung chính ---------- */
#main{margin-left:248px;min-height:100%;display:flex;flex-direction:column}
.top{position:sticky;top:0;z-index:10;background:color-mix(in srgb,var(--bg) 85%,transparent);backdrop-filter:saturate(1.4) blur(10px);-webkit-backdrop-filter:blur(10px);
 border-bottom:1px solid var(--line);display:flex;align-items:center;gap:14px;padding:12px 28px;min-height:68px}
.ttl h1{font-size:19px;margin:0;font-weight:700;letter-spacing:-.015em}.ttl p{margin:1px 0 0;color:var(--mut);font-size:12.5px}
.tlogo,.btn.tth{display:none}
.job{margin-left:auto;display:flex;align-items:center;gap:10px;min-width:0}
.chip{display:inline-flex;align-items:center;gap:7px;padding:6px 12px;border-radius:999px;font-size:13px;font-weight:600;background:var(--bg2);color:var(--ink2);border:1px solid var(--line);
 white-space:nowrap;overflow:hidden;text-overflow:ellipsis;max-width:42vw}
.chip::before{content:"";width:7px;height:7px;border-radius:50%;background:currentColor;opacity:.55;flex:none}
.chip.ok{background:var(--okS);color:var(--okT);border-color:transparent}.chip.warn{background:var(--warnS);color:var(--warnT);border-color:transparent}
.chip.bad{background:var(--badS);color:var(--badT);border-color:transparent}.chip.acc{background:var(--accS);color:var(--accT);border-color:transparent}
.chip.acc::before{opacity:1;animation:blink 1.2s infinite}.chip.plain::before{display:none}
@keyframes blink{50%{opacity:.25}}
.btn{display:inline-flex;align-items:center;justify-content:center;gap:7px;border:1px solid var(--line2);background:var(--card);color:var(--ink);border-radius:10px;padding:8px 14px;
 font-weight:600;font-size:13.5px;cursor:pointer;white-space:nowrap;transition:background .15s,border-color .15s,box-shadow .15s,transform .05s;text-decoration:none}
.btn:hover{background:var(--hov);border-color:var(--mut)}.btn:active{transform:translateY(1px)}.btn:disabled{opacity:.4;cursor:default;transform:none}
.btn.pri{background:linear-gradient(180deg,#5d6bff,var(--acc));border-color:transparent;color:#fff;box-shadow:0 2px 8px rgba(79,95,246,.35)}.btn.pri:hover{filter:brightness(1.07)}
.btn.go{background:linear-gradient(180deg,#1cb35f,var(--ok));border-color:transparent;color:#fff;box-shadow:0 2px 8px rgba(18,161,80,.3)}.btn.go:hover{filter:brightness(1.07)}
.btn.stop{background:linear-gradient(180deg,#f04a50,var(--bad));border-color:transparent;color:#fff;font-weight:800;letter-spacing:.03em;padding:9px 18px;box-shadow:0 3px 12px rgba(224,56,62,.4)}
.btn.stop:hover{filter:brightness(1.08)}
.btn.sm{padding:5px 10px;font-size:12.5px;border-radius:8px;gap:5px}.btn.ghost{background:transparent;border-color:transparent;color:var(--mut)}.btn.ghost:hover{background:var(--hov);color:var(--ink)}
.btn.ic{padding:6px;width:32px;height:32px}.btn.sm.ic{width:28px;height:28px;padding:0}
.btn.wait{opacity:.6;pointer-events:none}
.page{display:none;padding:24px 28px 40px;max-width:1320px;width:100%;animation:fade .2s ease-out}.page.on{display:block}
@keyframes fade{from{opacity:0;transform:translateY(4px)}}
.grid{display:grid;gap:18px}.grid>*,.bk>*{min-width:0}.g3{grid-template-columns:repeat(3,minmax(0,1fr))}.g2{grid-template-columns:repeat(2,minmax(0,1fr))}
.g32{grid-template-columns:minmax(0,7fr) minmax(0,5fr)}.mt{margin-top:18px}
.card{background:var(--card);border:1px solid var(--line);border-radius:var(--r);padding:20px;box-shadow:var(--sh)}
.ch{display:flex;align-items:center;gap:10px;margin:-2px 0 16px}.ch h3{margin:0;font-size:15px;font-weight:700;letter-spacing:-.01em}
.ch .r{margin-left:auto;display:flex;gap:6px;align-items:center}
.ch .bx{width:32px;height:32px;border-radius:10px;display:grid;place-items:center;background:var(--accS);color:var(--accT);flex:none}
.bx.robot{background:color-mix(in srgb,var(--robot) 15%,transparent);color:var(--robot)}.bx.map{background:color-mix(in srgb,var(--map) 15%,transparent);color:var(--map)}
.bx.lift{background:color-mix(in srgb,var(--lift) 15%,transparent);color:var(--lift)}.bx.ctl{background:color-mix(in srgb,var(--ctl) 15%,transparent);color:var(--ctl)}
.sec{margin:22px 0 12px;padding-top:18px;border-top:1px solid var(--line);font-size:12px;font-weight:700;color:var(--mut);text-transform:uppercase;letter-spacing:.07em;display:flex;align-items:center;gap:8px}
.sec .r{margin-left:auto;text-transform:none;letter-spacing:0;font-weight:500}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}.row+.row{margin-top:10px}
.inp{border:1px solid var(--line2);border-radius:10px;padding:8px 12px;background:var(--inpBg);min-width:0;transition:border-color .15s,box-shadow .15s}
.inp:focus{outline:0;border-color:var(--acc);box-shadow:0 0 0 3px color-mix(in srgb,var(--acc) 20%,transparent)}
.hint{color:var(--mut);font-size:12.5px}
.empty{color:var(--mut);text-align:center;padding:26px 16px;border:1.5px dashed var(--line2);border-radius:12px;font-size:13.5px}
/* ---------- tổng quan ---------- */
.hero{display:flex;align-items:center;gap:18px;padding:22px 24px;position:relative;overflow:hidden}
.hero::after{content:"";position:absolute;inset:0;pointer-events:none;background:radial-gradient(60% 120% at 100% 0,var(--hc,transparent),transparent 70%);opacity:.5}
.hero .av{width:56px;height:56px;border-radius:16px;display:grid;place-items:center;background:var(--bg2);color:var(--mut);flex:none}
.hero .av .i{width:26px;height:26px}
.hero[data-s=run]{--hc:color-mix(in srgb,var(--acc) 22%,transparent)}.hero[data-s=run] .av{background:var(--accS);color:var(--acc)}
.hero[data-s=wait]{--hc:color-mix(in srgb,var(--warn) 22%,transparent)}.hero[data-s=wait] .av{background:var(--warnS);color:var(--warn)}
.hero[data-s=ok]{--hc:color-mix(in srgb,var(--ok) 20%,transparent)}.hero[data-s=ok] .av{background:var(--okS);color:var(--ok)}
.hero[data-s=bad]{--hc:color-mix(in srgb,var(--bad) 20%,transparent)}.hero[data-s=bad] .av{background:var(--badS);color:var(--bad)}
.hero[data-s=run] .av .i{animation:spin 2.4s linear infinite}@keyframes spin{to{transform:rotate(360deg)}}
.hero .tx{flex:1;min-width:0;position:relative;z-index:1}.hero .lbl{font-size:12px;font-weight:700;color:var(--mut);text-transform:uppercase;letter-spacing:.07em}
.hero .val{font-size:22px;font-weight:750;letter-spacing:-.02em;margin:2px 0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.hero .sub{color:var(--ink2);font-size:13.5px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.hero .act{display:flex;gap:8px;position:relative;z-index:1}
.bar{height:6px;background:var(--bg2);border-radius:99px;overflow:hidden;margin-top:12px}.bar i{display:block;height:100%;width:0;border-radius:99px;background:linear-gradient(90deg,var(--acc),var(--acc2));transition:width .4s}
.tile{display:flex;flex-direction:column;gap:4px;padding:18px 20px}
.tile .hd{display:flex;align-items:center;gap:10px;color:var(--mut);font-size:12.5px;font-weight:600}
.tile .hd .bx{width:30px;height:30px;border-radius:9px;display:grid;place-items:center}
.tile .val{font-size:21px;font-weight:750;letter-spacing:-.02em;margin-top:8px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.tile .sub{color:var(--mut);font-size:13px;min-height:21px;display:flex;align-items:center;gap:6px;flex-wrap:wrap}
.list{display:flex;flex-direction:column;gap:8px}
.li{display:flex;align-items:center;gap:12px;padding:11px 12px;border:1px solid var(--line);border-radius:12px;background:var(--card);transition:border-color .15s,box-shadow .15s}
.li:hover{border-color:var(--line2);box-shadow:var(--sh)}
.li .av{width:36px;height:36px;border-radius:10px;display:grid;place-items:center;flex:none;background:var(--accS);color:var(--acc)}
.li .av.cfg{background:color-mix(in srgb,var(--map) 14%,transparent);color:var(--map)}
.li .nm{font-weight:650}.li .ds{color:var(--mut);font-size:12.5px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.li .grow{flex:1;min-width:0}.li .acts{display:flex;gap:4px;align-items:center}
.li.flat{border:0;border-radius:0;padding:10px 2px;border-top:1px solid var(--line)}.li.flat:first-child{border-top:0}.li.flat:hover{box-shadow:none}
/* ---------- log ---------- */
.logv{background:#0a0f1c;color:#cfd7e6;border-radius:12px;padding:12px 14px;font:12.5px/1.6 ui-monospace,"JetBrains Mono",SFMono-Regular,Menlo,Consolas,monospace;white-space:pre-wrap;word-break:break-word;overflow:auto;border:1px solid #1a2236}
.logv .e{color:#ff9a9e}.logv .k{color:#7ee2a8}.logv .c{color:#8fb6ff}
.logv::-webkit-scrollbar{width:10px}.logv::-webkit-scrollbar-thumb{background:#273049;border-radius:10px;border:3px solid #0a0f1c}
.term{display:flex;align-items:center;gap:10px;background:#0a0f1c;border:1px solid #1a2236;border-radius:12px;padding:6px 6px 6px 14px;margin-top:12px}
.term b{color:#7ee2a8;font:600 14px ui-monospace,Menlo,monospace}.term input{flex:1;background:transparent;border:0;outline:0;color:#e7ebf5;font:13.5px ui-monospace,Menlo,monospace;min-width:0}
.tgl{display:inline-flex;align-items:center;gap:8px;color:var(--mut);font-size:13px;cursor:pointer;user-select:none}
.tgl input{appearance:none;width:34px;height:20px;border-radius:99px;background:var(--line2);position:relative;cursor:pointer;transition:background .15s;margin:0}
.tgl input::after{content:"";position:absolute;top:2px;left:2px;width:16px;height:16px;border-radius:50%;background:#fff;transition:left .15s;box-shadow:0 1px 3px rgba(0,0,0,.2)}
.tgl input:checked{background:var(--acc)}.tgl input:checked::after{left:16px}
/* ---------- thang ---------- */
.elev{display:flex;gap:22px;align-items:center;padding:20px;border-radius:14px;background:linear-gradient(150deg,#172036,#0b1120);color:#fff;position:relative;overflow:hidden}
.elev::after{content:"";position:absolute;inset:0;background:radial-gradient(60% 90% at 0 0,rgba(255,140,26,.18),transparent 70%);pointer-events:none}
.elev .disp{width:132px;height:132px;border-radius:18px;background:#05080f;border:1px solid #232c44;display:flex;flex-direction:column;align-items:center;justify-content:center;flex:none;box-shadow:inset 0 0 30px rgba(255,140,26,.08)}
.elev .disp b{font:700 58px/1 ui-monospace,Menlo,monospace;color:#ffb35c;text-shadow:0 0 18px rgba(255,140,26,.55);letter-spacing:-.04em}
.elev .disp small{color:#6f7a95;font-size:11px;letter-spacing:.12em;text-transform:uppercase;margin-top:6px}
.elev .dir{display:flex;flex-direction:column;gap:4px;color:#2b354f}.elev .dir .i{width:26px;height:26px;stroke-width:3}.elev .dir .on{color:#ffb35c;filter:drop-shadow(0 0 6px rgba(255,140,26,.7))}
.elev.off .disp b{color:#3a4560;text-shadow:none}
.kv{display:grid;grid-template-columns:auto 1fr;gap:9px 18px;align-items:center;font-size:13.5px;position:relative;z-index:1}.kv span{color:#8792ad}.kv b{font-weight:600}
.rssi{display:inline-flex;gap:2px;align-items:flex-end;height:14px;margin-right:7px;vertical-align:-1px}.rssi i{width:4px;background:var(--line2);border-radius:1px}.rssi i.on{background:var(--ok)}
.elev .rssi i{background:#2b354f}.elev .rssi i.on{background:#34d27b}
.flbtns{display:grid;grid-template-columns:repeat(auto-fill,minmax(140px,1fr));gap:10px}
.flbtn{border:1px solid var(--line2);background:var(--card);border-radius:14px;padding:14px;text-align:left;cursor:pointer;display:flex;align-items:center;gap:12px;transition:all .15s}
.flbtn:hover{border-color:var(--lift);background:color-mix(in srgb,var(--lift) 7%,var(--card));transform:translateY(-1px);box-shadow:var(--shH)}
.flbtn b{width:44px;height:44px;border-radius:12px;display:grid;place-items:center;font-size:19px;background:color-mix(in srgb,var(--lift) 14%,transparent);color:var(--lift);flex:none}
.flbtn span{color:var(--mut);font-size:12.5px;display:block}.flbtn em{font-style:normal;font-weight:650;display:block}
.seg{display:grid;grid-template-columns:repeat(auto-fill,minmax(118px,1fr));gap:8px}
.seg .btn{justify-content:flex-start;padding:10px 12px}
/* ---------- robot ---------- */
.maprow{border:1px solid var(--line);border-radius:14px;padding:14px 16px;transition:border-color .15s}.maprow+.maprow{margin-top:10px}
.maprow.cur{border-color:color-mix(in srgb,var(--acc) 55%,transparent);background:color-mix(in srgb,var(--acc) 5%,var(--card));box-shadow:0 0 0 3px color-mix(in srgb,var(--acc) 10%,transparent)}
.maprow .hd{display:flex;align-items:center;gap:10px}.maprow .hd b{flex:1;font-weight:650}
.plans{display:flex;flex-wrap:wrap;gap:6px;margin-top:12px}
.pl{display:inline-flex;align-items:center;gap:6px;border:1px solid var(--line2);border-radius:999px;padding:4px 5px 4px 12px;font-size:12.5px;font-weight:550;background:var(--card)}
.pl:not(:has(button)){padding-right:12px}
.pl button{border:0;background:var(--robot);color:#fff;border-radius:999px;width:24px;height:24px;cursor:pointer;display:grid;place-items:center}.pl button .i{width:11px;height:11px}
.pl button:hover{filter:brightness(1.1)}
.fld{display:flex;flex-direction:column;gap:5px;font-size:12px;color:var(--mut);font-weight:600}
/* ---------- cấu hình ---------- */
.tscroll{overflow-x:auto;margin:0 -4px;padding:0 4px}
.cfgt{width:100%;border-collapse:separate;border-spacing:0 6px;min-width:860px}
.cfgt th{text-align:left;font-size:11.5px;font-weight:700;color:var(--mut);text-transform:uppercase;letter-spacing:.06em;padding:0 6px 2px;white-space:nowrap}
.cfgt td{padding:0 3px;vertical-align:middle}.cfgt td:first-child{padding-left:0}
.cfgt .inp{width:100%;min-width:112px;padding:7px 9px;font-size:13.5px}.cfgt .inp.n{width:80px;min-width:80px}.cfgt td.nm .inp{min-width:150px}.cfgt .inp.bad{border-color:var(--bad);box-shadow:0 0 0 3px color-mix(in srgb,var(--bad) 18%,transparent)}
.cfgt .inp::placeholder{color:var(--mut);opacity:.7}
.cfgt th.grp{color:var(--map)}.cfgt td.acts{white-space:nowrap;text-align:right}
.cfgt tr.sep td{height:0}.cfgt .no{display:inline-grid;place-items:center;width:24px;height:24px;border-radius:7px;background:var(--bg2);color:var(--mut);font-size:12px;font-weight:700}
.cfgbar{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin-bottom:18px}.cfgbar .chip{max-width:100%}.cfgbar .r{margin-left:auto;display:flex;gap:8px;flex-wrap:wrap}
.modes{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:10px}
.mode{display:flex;gap:12px;align-items:flex-start;text-align:left;border:1.5px solid var(--line2);background:var(--card);border-radius:14px;padding:14px;cursor:pointer;color:var(--ink);font:inherit;transition:border-color .15s,background .15s}
.mode:hover{border-color:var(--mut)}.mode b{display:block;font-weight:700;margin-bottom:3px}.mode span{color:var(--mut);font-size:12.5px;line-height:1.45}
.mode .bx{width:34px;height:34px;border-radius:10px;display:grid;place-items:center;flex:none;background:var(--bg2);color:var(--mut)}
.mode.on{border-color:var(--acc);background:color-mix(in srgb,var(--acc) 6%,var(--card));box-shadow:0 0 0 3px color-mix(in srgb,var(--acc) 12%,transparent)}.mode.on .bx{background:var(--accS);color:var(--acc)}
.note{display:flex;gap:10px;align-items:flex-start;padding:12px 14px;border-radius:12px;background:var(--warnS);color:var(--warnT);font-size:13px;margin-bottom:18px}.note .i{flex:none;margin-top:1px}
.steps{margin:0;padding-left:20px;color:var(--ink2);font-size:13.5px;line-height:1.7}.steps b{color:var(--ink)}
/* ---------- khối ---------- */
.tb{display:flex;gap:8px;flex-wrap:wrap;align-items:center}.tb .sep{width:1px;height:26px;background:var(--line);margin:0 4px}
.tb select{font-weight:650;min-width:180px}
.bk{display:grid;grid-template-columns:264px minmax(0,1fr);gap:18px;align-items:start}
#palette{position:sticky;top:88px;max-height:calc(100vh - 106px);overflow:auto;padding:16px}
.cat{margin:16px 0 6px;font-size:11.5px;font-weight:700;color:var(--mut);display:flex;align-items:center;gap:8px;text-transform:uppercase;letter-spacing:.07em}
.cat:first-child{margin-top:0}.cat i{width:10px;height:10px;border-radius:3px}
.blk{position:relative;color:#fff;border-radius:10px;padding:9px 10px 9px 12px;margin:8px 0;display:flex;align-items:flex-start;gap:8px;
 font-weight:600;font-size:14px;box-shadow:0 2px 0 rgba(0,0,0,.18),0 4px 10px rgba(0,0,0,.06);cursor:grab;user-select:none;transition:transform .1s,filter .1s}
.blk::before{content:"";position:absolute;top:-5px;left:20px;width:22px;height:7px;border-radius:0 0 5px 5px;background:inherit}
.blk.robot{background:linear-gradient(180deg,#5aa0ff,var(--robot))}.blk.map{background:linear-gradient(180deg,#a679ff,var(--map))}
.blk.lift{background:linear-gradient(180deg,#ff9a33,var(--lift))}.blk.ctl{background:linear-gradient(180deg,#45c468,var(--ctl))}
#pal .blk{font-size:13px;padding:7px 10px}#pal .blk:hover{filter:brightness(1.07);transform:translateX(2px)}
.blk input{border:0;border-radius:999px;padding:3px 10px;color:#0f172a;background:#fff;font-weight:600;min-width:0}
.blk input:focus{outline:2px solid rgba(255,255,255,.7)}
.blk select{border:0;border-radius:999px;padding:3px 8px;color:#0f172a;background:#fff;font-weight:600}.blk select.clean{background:#fde68a;color:#78350f}
.blk .no{background:rgba(0,0,0,.2);border-radius:999px;padding:1px 8px;font-size:12px;min-width:24px;text-align:center}
.blk .wn{flex-basis:100%;background:#fff1f2;color:#b91c1c;border-radius:7px;padding:4px 9px;font-size:12.5px;font-weight:600}
.blk .wn:empty{display:none}.blk input.bad{box-shadow:0 0 0 2px #dc2626}
.blk .ph{background:rgba(255,255,255,.85);color:#334155;border-radius:999px;padding:0 9px;font-size:12px}
.blk .bd{display:flex;flex-wrap:wrap;align-items:center;gap:6px;flex:1;min-width:0;min-height:26px}
.blk .tools{margin-left:auto;display:flex;gap:3px;opacity:.55;flex:none;transition:opacity .15s}.blk:hover .tools{opacity:1}
.blk .tools button{background:rgba(255,255,255,.2);border:0;color:#fff;border-radius:7px;width:27px;height:26px;cursor:pointer;display:grid;place-items:center}
.blk .tools button .i{width:14px;height:14px}.blk .tools button:hover{background:rgba(255,255,255,.36)}.blk .tools button:disabled{opacity:.35;cursor:default}
.blk .tools .gap{width:6px}
.blk.run{outline:3px solid #fde047;outline-offset:2px;animation:pulse 1s infinite}.blk.done{opacity:.55}.blk.done .no::after{content:" ✓"}
.blk.err{outline:3px solid var(--bad);outline-offset:2px}
@keyframes pulse{50%{outline-color:#fef9c3}}
.canvas{border-radius:14px;padding:18px;min-height:280px;background:radial-gradient(var(--dot) 1.2px,transparent 1.2px) 0 0/18px 18px,var(--bg2);border:1px solid var(--line)}
.hat{background:linear-gradient(180deg,#ffc933,#ffb300);color:#3b2c00;border-radius:18px 18px 10px 10px;padding:11px 14px;font-weight:750;display:flex;gap:10px;align-items:center;box-shadow:0 2px 0 rgba(0,0,0,.15)}
.hat input{border:0;border-radius:999px;padding:5px 12px;font-weight:650;width:240px;max-width:55vw;background:#fff;color:#0f172a}
#stack{min-height:40px}.ins{height:4px;background:var(--acc);border-radius:2px;margin:3px 0;box-shadow:0 0 8px var(--acc)}
.dropend{border:2px dashed var(--line2);border-radius:12px;padding:14px;color:var(--mut);text-align:center;margin-top:10px;font-size:13px;background:color-mix(in srgb,var(--card) 60%,transparent)}
.runbar{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin-bottom:14px}#runStat{margin-left:auto;display:flex;align-items:center;gap:6px;font-weight:600}
.legend{display:flex;gap:12px;flex-wrap:wrap;margin-top:12px;color:var(--mut);font-size:12px}.legend span{display:inline-flex;align-items:center;gap:5px}
.legend b{display:inline-grid;place-items:center;width:20px;height:20px;border-radius:6px;background:var(--bg2);color:var(--ink2)}.legend b .i{width:12px;height:12px}
/* ---------- thông báo ---------- */
#toasts{position:fixed;right:20px;bottom:20px;z-index:40;display:flex;flex-direction:column;gap:8px;align-items:flex-end;pointer-events:none}
.toast{display:flex;align-items:center;gap:10px;background:#111a2e;color:#fff;border-radius:12px;padding:11px 15px;font-size:13.5px;max-width:min(440px,92vw);box-shadow:0 10px 30px rgba(0,0,0,.25);
 border:1px solid rgba(255,255,255,.08);animation:tin .2s ease-out}
.toast::before{content:"";width:8px;height:8px;border-radius:50%;background:#8fb6ff;flex:none}.toast.ok::before{background:#34d27b}.toast.bad::before{background:#ff5a5f}
.toast.bad{background:#3a1216}
@keyframes tin{from{transform:translateY(10px) scale(.98);opacity:0}}
/* ---------- thanh tab điện thoại ---------- */
#tabs{display:none}
.mvw{position:relative;height:calc(100vh - 250px);min-height:340px;border-radius:12px;overflow:hidden;background:var(--bg2);border:1px solid var(--line);touch-action:none}
.mvw canvas{display:block;width:100%;height:100%;cursor:grab}.mvw canvas:active{cursor:grabbing}
.mvi{position:absolute;left:10px;bottom:10px;background:color-mix(in srgb,var(--card) 90%,transparent);border:1px solid var(--line);border-radius:9px;padding:5px 9px;font-size:12px;color:var(--ink2);pointer-events:none;font-variant-numeric:tabular-nums}
.mvi:empty{display:none}.mvbar{display:flex;flex-wrap:wrap;gap:6px;margin-top:12px}.ch .r select.inp{padding:5px 8px;font-size:12.5px;border-radius:8px;max-width:180px}
.btn.on{border-color:var(--acc);color:var(--acc);background:var(--accS)}
@media(max-width:860px){.mvw{height:48vh;min-height:280px}#tabs a{white-space:nowrap;font-size:10.5px;letter-spacing:-.01em}.ch.mvh{flex-wrap:wrap}.ch.mvh .r{flex-wrap:wrap;margin-left:0;width:100%}}
@media(max-width:1100px){.g3{grid-template-columns:repeat(3,minmax(0,1fr))}.g32{grid-template-columns:1fr}}
@media(max-width:860px){
 #side{display:none}#main{margin-left:0}.top{padding:10px 14px;min-height:58px;gap:10px}.ttl p{display:none}.ttl h1{font-size:17px}
 .tlogo{display:grid;width:34px;height:34px;border-radius:10px;font-size:13px}
 .btn.tth{display:inline-flex}.ttl{flex:1;min-width:0}.job{margin-left:0}
 .page{padding:14px 14px calc(92px + env(safe-area-inset-bottom))}.bk,.g2,.g3{grid-template-columns:1fr}#palette{position:static;max-height:none}
 #tabs{display:flex;position:fixed;left:0;right:0;bottom:0;z-index:30;background:color-mix(in srgb,var(--card) 92%,transparent);backdrop-filter:blur(12px);-webkit-backdrop-filter:blur(12px);
  border-top:1px solid var(--line);padding:6px 6px calc(6px + env(safe-area-inset-bottom))}
 #tabs a{flex:1;display:flex;flex-direction:column;align-items:center;gap:3px;padding:6px 0;border-radius:10px;color:var(--mut);text-decoration:none;font-size:11px;font-weight:600}
 #tabs a.on{color:var(--acc)}#tabs a.on .i{background:var(--accS);border-radius:8px;padding:3px 12px;width:44px;height:26px;box-sizing:border-box}
 #toasts{bottom:calc(84px + env(safe-area-inset-bottom));right:12px;left:12px;align-items:stretch}
 .hero{flex-wrap:wrap}.hero .act{width:100%}.hero .act .btn{flex:1}
}
@media(max-width:560px){.top{flex-wrap:wrap}.job{width:100%;margin-left:0}.job .chip{flex:1;max-width:none}.tile .val{font-size:18px}
 .elev{flex-direction:column;align-items:stretch}.elev .scr{display:flex;gap:14px;align-items:center;justify-content:center}
 .li:not(.flat){flex-wrap:wrap}.li:not(.flat) .grow{flex-basis:calc(100% - 50px)}.li .acts{width:100%;justify-content:flex-end}.blk .tools{flex-wrap:wrap}}
</style></head><body>
<svg width="0" height="0" style="position:absolute"><defs>
<symbol id="i-home" viewBox="0 0 24 24"><path d="M3 10.5 12 3l9 7.5V20a1 1 0 0 1-1 1h-5v-6H9v6H4a1 1 0 0 1-1-1z"/></symbol>
<symbol id="i-route" viewBox="0 0 24 24"><circle cx="6" cy="19" r="3"/><path d="M9 19h8.5a3.5 3.5 0 0 0 0-7h-11a3.5 3.5 0 0 1 0-7H15"/><circle cx="18" cy="5" r="3"/></symbol>
<symbol id="i-lift" viewBox="0 0 24 24"><rect x="4" y="2.5" width="16" height="19" rx="2.5"/><path d="M9 9.5l3-3 3 3M9 14.5l3 3 3-3"/></symbol>
<symbol id="i-bot" viewBox="0 0 24 24"><path d="M12 8V4H8"/><rect width="16" height="12" x="4" y="8" rx="2"/><path d="M2 14h2M20 14h2M15 13v2M9 13v2"/></symbol>
<symbol id="i-term" viewBox="0 0 24 24"><path d="m4 17 6-6-6-6M12 19h8"/></symbol>
<symbol id="i-play" viewBox="0 0 24 24"><path d="M7 4.6v14.8a1 1 0 0 0 1.5.86l12-7.4a1 1 0 0 0 0-1.72l-12-7.4A1 1 0 0 0 7 4.6z"/></symbol>
<symbol id="i-stop" viewBox="0 0 24 24"><rect x="5" y="5" width="14" height="14" rx="2.5"/></symbol>
<symbol id="i-step" viewBox="0 0 24 24"><path d="M5 5v14l10-7zM19 5v14"/></symbol>
<symbol id="i-pause" viewBox="0 0 24 24"><path d="M8 5v14M16 5v14"/></symbol>
<symbol id="i-plus" viewBox="0 0 24 24"><path d="M12 5v14M5 12h14"/></symbol>
<symbol id="i-copy" viewBox="0 0 24 24"><rect x="9" y="9" width="12" height="12" rx="2"/><path d="M5 15H4a1 1 0 0 1-1-1V4a1 1 0 0 1 1-1h10a1 1 0 0 1 1 1v1"/></symbol>
<symbol id="i-trash" viewBox="0 0 24 24"><path d="M3 6h18M8 6V4h8v2M6 6l1 14h10l1-14M10 11v5M14 11v5"/></symbol>
<symbol id="i-save" viewBox="0 0 24 24"><path d="M5 3h11l5 5v11a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2z"/><path d="M7 3v5h8M7 21v-7h10v7"/></symbol>
<symbol id="i-down" viewBox="0 0 24 24"><path d="M12 3v12M7 10l5 5 5-5M4 20h16"/></symbol>
<symbol id="i-up" viewBox="0 0 24 24"><path d="M12 15V3M7 8l5-5 5 5M4 20h16"/></symbol>
<symbol id="i-ref" viewBox="0 0 24 24"><path d="M21 12a9 9 0 1 1-2.6-6.4M21 4v5h-5"/></symbol>
<symbol id="i-map" viewBox="0 0 24 24"><path d="m9 4-6 2v14l6-2 6 2 6-2V4l-6 2z"/><path d="M9 4v14M15 6v14"/></symbol>
<symbol id="i-loc" viewBox="0 0 24 24"><circle cx="12" cy="12" r="7"/><path d="M12 2v3M12 19v3M2 12h3M19 12h3"/><circle cx="12" cy="12" r="2"/></symbol>
<symbol id="i-bolt" viewBox="0 0 24 24"><path d="M13 2 4 14h7l-1 8 9-12h-7z"/></symbol>
<symbol id="i-moon" viewBox="0 0 24 24"><path d="M21 13A9 9 0 1 1 11 3a7 7 0 0 0 10 10z"/></symbol>
<symbol id="i-sun" viewBox="0 0 24 24"><circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M4.9 4.9l1.4 1.4M17.7 17.7l1.4 1.4M2 12h2M20 12h2M4.9 19.1l1.4-1.4M17.7 6.3l1.4-1.4"/></symbol>
<symbol id="i-x" viewBox="0 0 24 24"><path d="M18 6 6 18M6 6l12 12"/></symbol>
<symbol id="i-edit" viewBox="0 0 24 24"><path d="M4 20h4L19 9l-4-4L4 16z"/><path d="m13.5 6.5 4 4"/></symbol>
<symbol id="i-au" viewBox="0 0 24 24"><path d="m6 15 6-6 6 6"/></symbol>
<symbol id="i-ad" viewBox="0 0 24 24"><path d="m6 9 6 6 6-6"/></symbol>
<symbol id="i-door" viewBox="0 0 24 24"><path d="M5 21V4a1 1 0 0 1 1-1h12a1 1 0 0 1 1 1v17M3 21h18M12 3v18"/></symbol>
<symbol id="i-plug" viewBox="0 0 24 24"><path d="M9 2v6M15 2v6M6 8h12v3a6 6 0 0 1-12 0zM12 17v5"/></symbol>
<symbol id="i-hand" viewBox="0 0 24 24"><path d="M8 13V5.5a1.5 1.5 0 0 1 3 0V11M11 10.5V4a1.5 1.5 0 0 1 3 0v6.5M14 10.5V6a1.5 1.5 0 0 1 3 0v7.5a7.5 7.5 0 0 1-7.5 7.5h-.6a7 7 0 0 1-5.9-3.2L4 14.6a1.5 1.5 0 0 1 2.5-1.7L8 15"/></symbol>
<symbol id="i-send" viewBox="0 0 24 24"><path d="M22 2 11 13M22 2l-7 20-4-9-9-4z"/></symbol>
<symbol id="i-list" viewBox="0 0 24 24"><path d="M9 6h11M9 12h11M9 18h11M4 6h.01M4 12h.01M4 18h.01"/></symbol>
<symbol id="i-chk" viewBox="0 0 24 24"><path d="M20 6 9 17l-5-5"/></symbol>
<symbol id="i-warn" viewBox="0 0 24 24"><path d="M12 3 2 21h20zM12 10v5M12 18h.01"/></symbol>
<symbol id="i-gear" viewBox="0 0 24 24"><circle cx="12" cy="12" r="3"/><path d="M12 2v3M12 19v3M4.2 4.2l2.1 2.1M17.7 17.7l2.1 2.1M2 12h3M19 12h3M4.2 19.8l2.1-2.1M17.7 6.3l2.1-2.1"/></symbol>
<symbol id="i-wifi" viewBox="0 0 24 24"><path d="M2 8.8a15 15 0 0 1 20 0M5 12.4a10 10 0 0 1 14 0M8.5 15.9a5 5 0 0 1 7 0"/><path d="M12 19.5h.01"/></symbol>
<symbol id="i-signal" viewBox="0 0 24 24"><path d="M4 20v-3M9 20v-7M14 20V9M19 20V4"/></symbol>
<symbol id="i-clock" viewBox="0 0 24 24"><circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/></symbol>
<symbol id="i-arr" viewBox="0 0 24 24"><path d="M5 12h14M13 6l6 6-6 6"/></symbol>
<symbol id="i-moving" viewBox="0 0 24 24"><path d="M12 3a9 9 0 1 0 9 9"/></symbol>
</defs></svg>
<aside id="side">
 <div class="brand"><div class="logo">A3</div><div><b>Robot A3</b><small>Bộ điều khiển ESP32</small></div></div>
 <div class="navh">Vận hành</div>
 <nav id="nav">
  <a href="#home" data-p="home"><svg class="i"><use href="#i-home"/></svg>Tổng quan</a>
  <a href="#blocks" data-p="blocks"><svg class="i"><use href="#i-route"/></svg>Lộ trình</a>
  <a href="#map" data-p="map"><svg class="i"><use href="#i-map"/></svg>Bản đồ</a>
  <a href="#lift" data-p="lift"><svg class="i"><use href="#i-lift"/></svg>Thang máy</a>
  <a href="#robot" data-p="robot"><svg class="i"><use href="#i-bot"/></svg>Robot</a>
 </nav>
 <div class="navh">Hệ thống</div>
 <nav><a href="#cfg" data-p="cfg"><svg class="i"><use href="#i-gear"/></svg>Cấu hình</a>
  <a href="#log" data-p="log"><svg class="i"><use href="#i-term"/></svg>Log &amp; lệnh</a></nav>
 <div class="sfoot">
  <div><span>ESP32</span><span id="sConn"><i class="dot"></i>…</span></div>
  <div><span>Robot</span><span id="sNet">–</span></div>
  <div><span>Thang</span><span id="sLift">–</span></div>
  <div><span>WiFi robot</span><span id="sWeb">–</span></div>
  <div><span>Chế độ</span><span id="sMode">–</span></div>
  <button class="theme" onclick="theme()"><svg class="i s thIc"><use href="#i-moon"/></svg><span class="thTx">Giao diện tối</span></button>
 </div>
</aside>
<div id="main">
 <header class="top"><div class="logo tlogo">A3</div><div class="ttl"><h1 id="title">Tổng quan</h1><p id="subtitle"></p></div>
  <button class="btn ghost ic tth" title="Sáng / tối" onclick="theme()"><svg class="i s thIc"><use href="#i-moon"/></svg></button>
  <div class="job"><span id="jobChip" class="chip" onclick="dismiss()">Rảnh</span>
   <button id="contBtn" class="btn pri" style="display:none" onclick="cont()"><svg class="i s f"><use href="#i-play"/></svg>Tiếp tục</button>
   <button class="btn stop" onclick="stopAll()"><svg class="i s f"><use href="#i-stop"/></svg>DỪNG</button></div></header>

 <!-- ===== Tổng quan ===== -->
 <section class="page" id="p-home">
  <div class="card hero" id="hero" data-s="idle"><div class="av"><svg class="i" id="hIc"><use href="#i-chk"/></svg></div>
   <div class="tx"><div class="lbl">Việc đang chạy</div><div class="val" id="hJob">Rảnh</div><div class="sub" id="hJobS">Sẵn sàng nhận lệnh</div><div class="bar"><i id="hBar"></i></div></div>
   <div class="act"><button id="contBtn2" class="btn pri" style="display:none" onclick="cont()"><svg class="i s f"><use href="#i-play"/></svg>Tiếp tục</button>
    <button id="hideBtn" class="btn" style="display:none" onclick="dismiss()"><svg class="i s"><use href="#i-x"/></svg>Ẩn kết quả</button></div></div>
  <div class="grid g3 mt">
   <div class="card tile"><div class="hd"><span class="bx robot"><svg class="i s"><use href="#i-plug"/></svg></span>Kết nối robot</div><div class="val" id="hNet">–</div><div class="sub" id="hNetS"></div></div>
   <div class="card tile"><div class="hd"><span class="bx lift"><svg class="i s"><use href="#i-lift"/></svg></span>Thang máy</div><div class="val" id="hLift">–</div><div class="sub" id="hLiftS"></div></div>
   <div class="card tile"><div class="hd"><span class="bx ctl"><svg class="i s"><use href="#i-hand"/></svg></span>Giữ cửa thang</div><div class="val" id="hHold">–</div>
    <div class="sub"><button class="btn sm" onclick="cmd('nhathang')"><svg class="i s"><use href="#i-door"/></svg>Nhả thang</button></div></div>
  </div>
  <div class="grid g32 mt">
   <div class="card"><div class="ch"><span class="bx"><svg class="i s f"><use href="#i-play"/></svg></span><h3>Chạy nhanh</h3><span class="r"><a class="btn sm ghost" href="#blocks">Sửa lộ trình<svg class="i s"><use href="#i-arr"/></svg></a></span></div>
    <div id="hScripts" class="list"></div>
    <div class="sec"><svg class="i s"><use href="#i-gear"/></svg>Lộ trình cố định<span class="r"><a class="btn sm ghost" href="#cfg">Sửa ở Cấu hình</a></span></div><div id="hRoutes" class="list"></div></div>
   <div class="card"><div class="ch"><span class="bx"><svg class="i s"><use href="#i-term"/></svg></span><h3>Log gần đây</h3><span class="r"><a class="btn sm ghost" href="#log">Xem tất cả<svg class="i s"><use href="#i-arr"/></svg></a></span></div>
    <div class="logv" id="hLog" style="height:380px"></div></div>
  </div>
 </section>

 <!-- ===== Lộ trình ===== -->
 <section class="page" id="p-blocks">
  <div class="card" style="padding:14px 16px"><div class="tb">
   <select id="sel" class="inp" onchange="pick(this.value)"></select>
   <button class="btn" onclick="addScript()"><svg class="i s"><use href="#i-plus"/></svg>Mới</button>
   <button class="btn ic" title="Nhân bản" onclick="dupScript()"><svg class="i s"><use href="#i-copy"/></svg></button>
   <button class="btn ic" title="Xoá lộ trình" onclick="delScript()"><svg class="i s"><use href="#i-trash"/></svg></button><span class="sep"></span>
   <button class="btn pri" onclick="save()"><svg class="i s"><use href="#i-save"/></svg>Lưu vào ESP32</button><span id="dirty"></span>
   <span style="margin-left:auto" class="tb"><button class="btn sm ghost" onclick="exportJson()"><svg class="i s"><use href="#i-down"/></svg>Xuất</button>
   <label class="btn sm ghost"><svg class="i s"><use href="#i-up"/></svg>Nhập<input type="file" accept=".json" hidden onchange="importJson(this)"></label></span></div></div>
  <div class="bk mt">
   <div id="palette" class="card"><div id="pal"></div>
    <div class="sec" style="margin-top:16px">Gợi ý tên</div>
    <button class="btn sm" style="width:100%" onclick="loadNames()"><svg class="i s"><use href="#i-ref"/></svg>Tải tên map / plan từ robot</button>
    <p class="hint" id="namesInfo">Để gợi ý khi gõ. ESP32 đăng nhập robot → web Allytool bị đăng xuất.</p>
    <p class="hint" style="margin-bottom:0">Kéo khối vào lộ trình, hoặc bấm để thêm vào cuối. Kéo khối thả về đây để xoá.</p></div>
   <div>
    <div class="card">
     <div class="runbar"><button class="btn go" id="bRun" onclick="run(false)"><svg class="i s f"><use href="#i-play"/></svg>Chạy</button>
      <button class="btn" id="bStep" onclick="run(true)"><svg class="i s"><use href="#i-step"/></svg>Chạy từng khối</button><span id="runStat" class="hint"></span></div>
     <div class="canvas"><div class="hat"><svg class="i s f"><use href="#i-play"/></svg>Lộ trình <input id="name" oninput="rename(this.value)"></div>
      <div id="stack"></div><div class="dropend" id="dropend">＋ Thả khối vào đây</div></div>
     <div class="legend"><span><b><svg class="i f"><use href="#i-play"/></svg></b>chạy riêng khối</span><span><b><svg class="i"><use href="#i-step"/></svg></b>chạy từ khối này, từng khối</span>
      <span><b><svg class="i"><use href="#i-au"/></svg></b><b><svg class="i"><use href="#i-ad"/></svg></b>đổi thứ tự</span><span><b><svg class="i"><use href="#i-copy"/></svg></b>nhân bản</span></div>
    </div>
    <div class="card mt"><div class="ch"><span class="bx"><svg class="i s"><use href="#i-term"/></svg></span><h3>Log</h3></div><div class="logv" id="bLog" style="height:200px"></div></div>
   </div>
  </div>
 </section>

 <!-- ===== Thang máy ===== -->
 <section class="page" id="p-lift">
  <div class="grid g2">
   <div class="card"><div class="ch"><span class="bx lift"><svg class="i s"><use href="#i-lift"/></svg></span><h3>Trạng thái thang</h3></div>
    <div class="elev off" id="elev"><div class="scr" style="display:flex;gap:14px;align-items:center"><div class="disp"><b id="lFloor">–</b><small>Tầng</small></div>
     <div class="dir"><svg class="i" id="dUp"><use href="#i-au"/></svg><svg class="i" id="dDn"><use href="#i-ad"/></svg></div></div>
     <div class="kv"><span>Cửa</span><b id="lDoor">–</b><span>Chuyển động</span><b id="lMot">–</b><span>Sóng LoRa</span><b id="lRssi">–</b>
      <span>Gói cuối</span><b id="lAge">–</b><span>Giữ cửa</span><b id="lHold">–</b></div></div>
    <div class="sec"><svg class="i s"><use href="#i-warn"/></svg>Lỗi / cảnh báo gần đây</div><div id="lErrs" class="list"></div></div>
   <div>
    <div class="card"><div class="ch"><span class="bx lift"><svg class="i s"><use href="#i-hand"/></svg></span><h3>Gọi thang</h3></div>
     <div class="flbtns" id="lFloors"></div>
     <div class="row mt"><input id="fl" class="inp" type="number" placeholder="Tầng khác" style="width:130px">
      <button class="btn pri" onclick="callFloor(val('fl'))">Gọi + giữ cửa</button></div>
     <p class="hint" style="margin-bottom:0">Ping → gọi tầng → chờ thang tới, mở cửa → giữ cửa. Robot không di chuyển.</p></div>
    <div class="card mt"><div class="ch"><span class="bx lift"><svg class="i s"><use href="#i-door"/></svg></span><h3>Lệnh lẻ</h3>
     <span class="r"><button class="btn pri sm" onclick="cmd('nhathang')">Nhả thang</button></span></div>
     <div class="seg"><button class="btn" onclick="cmd('open')">◀▶ Mở cửa</button><button class="btn" onclick="cmd('close')">▶◀ Đóng cửa</button>
      <button class="btn" onclick="cmd('hold')"><svg class="i s"><use href="#i-hand"/></svg>Giữ cửa</button><button class="btn" onclick="cmd('release')"><svg class="i s"><use href="#i-x"/></svg>Thôi giữ</button>
      <button class="btn" onclick="cmd('ping')"><svg class="i s"><use href="#i-wifi"/></svg>Ping</button><button class="btn" onclick="cmd('clear')"><svg class="i s"><use href="#i-trash"/></svg>Xoá lệnh gọi</button></div></div>
   </div>
  </div>
 </section>

 <!-- ===== Robot ===== -->
 <section class="page" id="p-robot">
  <div class="note" id="rLiftOnly" style="display:none"><svg class="i s"><use href="#i-warn"/></svg><div>Đang ở chế độ <b>Chỉ thang</b>: robot do neofleet điều khiển, các nút robot ở đây sẽ bị từ chối. Đổi ở mục <a href="#cfg">Cấu hình</a>.</div></div>
  <div class="grid g32">
   <div class="card"><div class="ch"><span class="bx map"><svg class="i s"><use href="#i-map"/></svg></span><h3>Bản đồ &amp; plan</h3>
    <span class="r"><button class="btn sm" onclick="loadNames()"><svg class="i s"><use href="#i-ref"/></svg>Tải từ robot</button></span></div>
    <div id="rMaps"><div class="empty">Bấm <b>Tải từ robot</b> để xem bản đồ và plan.<br><span class="hint">ESP32 đăng nhập robot → web Allytool sẽ bị đăng xuất.</span></div></div></div>
   <div>
    <div class="card"><div class="ch"><span class="bx robot"><svg class="i s"><use href="#i-bot"/></svg></span><h3>Nhiệm vụ</h3></div>
     <div class="seg"><button class="btn" onclick="cmd('status')"><svg class="i s"><use href="#i-list"/></svg>Trạng thái</button>
      <button class="btn" onclick="cmd('floors')"><svg class="i s"><use href="#i-gear"/></svg>Kiểm tra cấu hình</button>
      <button class="btn" onclick="cmd('quit')"><svg class="i s f"><use href="#i-stop"/></svg>Dừng nhiệm vụ</button>
      <button class="btn" onclick="ask('Robot về sạc?')&&cmd('charge')"><svg class="i s"><use href="#i-bolt"/></svg>Về sạc</button></div></div>
    <div class="card mt"><div class="ch"><span class="bx robot"><svg class="i s f"><use href="#i-play"/></svg></span><h3>Chạy plan theo tên</h3></div>
     <div class="row"><input id="rPlan" class="inp" list="dl-plans" placeholder="vd PLAN_WAIT" style="flex:1">
      <button class="btn go" onclick="val('rPlan')&&ask('Robot chạy plan '+val('rPlan')+'?')&&cmd('run '+val('rPlan'))"><svg class="i s f"><use href="#i-play"/></svg>Chạy</button></div>
     <p class="hint" style="margin-bottom:0">Chạy trên bản đồ hiện tại, xong tự hủy về sạc.</p></div>
    <div class="card mt"><div class="ch"><span class="bx map"><svg class="i s"><use href="#i-loc"/></svg></span><h3>Định vị</h3>
     <span class="r"><button class="btn sm" onclick="cmd('locate')" title="Toạ độ cabin của bản đồ hiện tại, trong mục Cấu hình">Tại cabin</button></span></div>
     <div class="row" style="align-items:flex-end"><label class="fld">x<input id="lx" class="inp" type="number" step="any" style="width:84px"></label>
      <label class="fld">y<input id="ly" class="inp" type="number" step="any" style="width:84px"></label>
      <label class="fld">hướng °<input id="lyaw" class="inp" type="number" step="any" style="width:90px"></label>
      <button class="btn" onclick="val('lx')&&val('ly')&&val('lyaw')&&cmd(`locate ${val('lx')} ${val('ly')} ${val('lyaw')}`)"><svg class="i s"><use href="#i-loc"/></svg>Định vị</button></div></div>
   </div>
  </div>
 </section>

 <!-- ===== Cấu hình ===== -->
 <!-- ===== Bản đồ trực tiếp ===== -->
 <section class="page" id="p-map">
  <div class="card"><div class="ch mvh"><span class="bx map"><svg class="i s"><use href="#i-map"/></svg></span><h3 id="mvName">Bản đồ</h3>
   <span class="r"><select id="mvSel" class="inp" onchange="mvPick(this.value)" title="Bản đồ đang xem"></select>
    <button class="btn sm on" id="mvFol" onclick="mvFollow(!mv.follow)" title="Giữ robot ở giữa khung"><svg class="i s"><use href="#i-loc"/></svg>Theo robot</button>
    <button class="btn sm" onclick="mvFit()" title="Hiện cả bản đồ">Vừa khung</button>
    <button class="btn sm" onclick="mvLoad()" title="Đọc lại bản đồ đang dùng từ robot"><svg class="i s"><use href="#i-ref"/></svg>Tải lại</button></span></div>
   <div class="mvw" id="mvW"><canvas id="mv"></canvas><div class="mvi" id="mvInfo"></div></div>
   <div class="mvbar" id="mvBar"></div>
   <p class="hint" style="margin-bottom:0">Vị trí robot lấy thẳng từ robot (WebSocket, không đăng nhập) – máy đang xem phải bắt WiFi robot. Lăn chuột / chụm 2 ngón để phóng to, kéo để di chuyển, bấm 1 điểm để xem toạ độ.
    IP robot trên WiFi: <input id="mvHost" class="inp" style="width:110px;padding:3px 7px;font-size:12px" onchange="mvSetHost(this.value)"></p></div>
 </section>

 <section class="page" id="p-cfg">
  <div class="cfgbar"><span id="cfgSrc" class="chip plain">…</span>
   <span class="r"><button class="btn" onclick="loadNames()"><svg class="i s"><use href="#i-ref"/></svg>Tải tên từ robot</button>
    <button class="btn" onclick="cfgReset()"><svg class="i s"><use href="#i-down"/></svg>Về mặc định</button>
    <button class="btn" onclick="loadCfg(true)"><svg class="i s"><use href="#i-x"/></svg>Bỏ thay đổi</button>
    <button id="cfgSave" class="btn" onclick="saveCfg()"><svg class="i s"><use href="#i-save"/></svg>Lưu</button></span></div>
  <div class="card"><div class="ch"><span class="bx ctl"><svg class="i s"><use href="#i-plug"/></svg></span><h3>Ai điều khiển robot</h3></div>
   <div class="modes"><button class="mode" id="mFull" onclick="setMode(false)"><span class="bx"><svg class="i s"><use href="#i-bot"/></svg></span><div><b>ESP32 này: robot + thang</b>
     <span>ESP32 đăng nhập robot, tự chạy chuyến, lộ trình, kịch bản. Dùng khi không có neofleet.</span></div></button>
    <button class="mode" id="mLift" onclick="setMode(true)"><span class="bx"><svg class="i s"><use href="#i-lift"/></svg></span><div><b>Chỉ thang (robot do neofleet)</b>
     <span>ESP32 không gọi robot, không đăng nhập → không đá phiên của neofleet. Neofleet gọi thang qua <code>/api/cmd</code>.</span></div></button></div></div>
  <div class="card mt"><div class="ch"><span class="bx map"><svg class="i s"><use href="#i-map"/></svg></span><h3>Bản đồ &amp; vị trí cabin</h3>
   <span class="r"><button class="btn sm" onclick="addF()"><svg class="i s"><use href="#i-plus"/></svg>Thêm bản đồ</button></span></div>
   <div class="tscroll"><table class="cfgt"><thead><tr><th></th><th>Tên bản đồ trên robot</th><th>Tầng thang</th><th>Plan vào cabin</th><th>Plan ra</th><th>Plan xoay</th>
    <th class="grp">x</th><th class="grp">y</th><th class="grp">Hướng °</th><th></th></tr></thead><tbody id="cfgF"></tbody></table></div>
   <p class="hint" style="margin-bottom:0">Ô plan để trống = bản đồ đó không dùng cho bước này. x, y, hướng = robot đứng trong cabin, <b>mặt ra cửa</b>, trên chính bản đồ đó.
    Nút <svg class="i s" style="vertical-align:-3px"><use href="#i-loc"/></svg> lấy toạ độ từ robot: điểm cuối plan xoay, nếu không có thì điểm đầu plan ra.</p></div>
   <div class="card mt"><div class="ch"><span class="bx"><svg class="i s"><use href="#i-route"/></svg></span><h3>Lộ trình cố định</h3>
    <span class="r"><button class="btn sm" onclick="addR()"><svg class="i s"><use href="#i-plus"/></svg>Thêm lộ trình</button></span></div>
    <div class="tscroll"><table class="cfgt" style="min-width:720px"><thead><tr><th></th><th>Tên</th><th>Plan trước</th><th>Từ bản đồ</th><th>Đến bản đồ</th><th>Plan sau</th><th></th></tr></thead><tbody id="cfgR"></tbody></table></div>
    <p class="hint" style="margin-bottom:0">Plan trước chạy trên bản đồ đi (tới cửa thang), plan sau chạy trên bản đồ đến. Để trống = bỏ qua.</p></div>
   <div class="card mt"><div class="ch"><span class="bx ctl"><svg class="i s"><use href="#i-chk"/></svg></span><h3>Sau khi quét bản đồ mới</h3></div>
    <ol class="steps"><li>Tạo lại các plan trên bản đồ mới (vào cabin, xoay, ra…).</li><li>Bấm <b>Tải tên từ robot</b> để có gợi ý tên.</li>
     <li>Sửa tên bản đồ / plan, bấm <svg class="i s" style="vertical-align:-3px"><use href="#i-loc"/></svg> để lấy toạ độ cabin.</li><li>Bấm <b>Lưu</b> – dùng ngay, không cần nạp lại code.</li>
     <li>Bấm <b>Kiểm tra trên robot</b> để chắc tên đúng.</li></ol>
    <div class="row mt"><button class="btn" onclick="cmd('floors')"><svg class="i s"><use href="#i-gear"/></svg>Kiểm tra trên robot</button><a class="btn ghost" href="#log">Xem log<svg class="i s"><use href="#i-arr"/></svg></a></div>
    <p class="hint" style="margin-bottom:0">Tải tên và lấy toạ độ cần ESP32 đăng nhập robot → web Allytool sẽ bị đăng xuất.</p></div>
 </section>

 <!-- ===== Log ===== -->
 <section class="page" id="p-log">
  <div class="card"><div class="row" style="margin-bottom:12px"><input id="lgFilter" class="inp" placeholder="Lọc log…" style="flex:1" oninput="drawLogs()">
   <label class="tgl"><input type="checkbox" id="lgAuto" checked>Tự cuộn</label><button class="btn sm" onclick="logs=[];drawLogs()"><svg class="i s"><use href="#i-trash"/></svg>Xoá màn hình</button></div>
   <div class="logv" id="lgBox" style="height:calc(100vh - 300px);min-height:280px"></div>
   <div class="term"><b>&gt;</b><input id="raw" placeholder="Gõ lệnh như Serial, vd: help, status, routes…" onkeydown="if(event.key=='Enter'){cmd(this.value);this.value=''}">
    <button class="btn pri sm" onclick="cmd(val('raw'));q('raw').value=''"><svg class="i s"><use href="#i-send"/></svg>Gửi</button></div></div>
 </section>
</div>
<nav id="tabs">
 <a href="#home" data-p="home"><svg class="i"><use href="#i-home"/></svg>Tổng quan</a><a href="#blocks" data-p="blocks"><svg class="i"><use href="#i-route"/></svg>Lộ trình</a>
 <a href="#map" data-p="map"><svg class="i"><use href="#i-map"/></svg>Bản đồ</a><a href="#lift" data-p="lift"><svg class="i"><use href="#i-lift"/></svg>Thang</a><a href="#robot" data-p="robot"><svg class="i"><use href="#i-bot"/></svg>Robot</a>
 <a href="#cfg" data-p="cfg"><svg class="i"><use href="#i-gear"/></svg>Cấu hình</a><a href="#log" data-p="log"><svg class="i"><use href="#i-term"/></svg>Log</a></nav>
<div id="toasts"></div><datalist id="dl-plans"></datalist><datalist id="dl-maps"></datalist>
<script>
const q=id=>document.getElementById(id),val=id=>q(id).value.trim(),ask=m=>confirm(m);
const esc=s=>String(s??'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const ic=(n,c)=>`<svg class="i s ${c||''}"><use href="#i-${n}"/></svg>`;
let ackSeq=null,ackPending=false,runOff=0,prevLift='',prevCmd='',st=null,logs=[],since=0,scripts=[],cur=0,dirty=false,runSig=null,names=null;
const TITLES={home:'Tổng quan',blocks:'Lộ trình',map:'Bản đồ',lift:'Thang máy',robot:'Robot',cfg:'Cấu hình',log:'Log & lệnh'};
const SUBS={home:'Trạng thái và chạy nhanh',map:'Vị trí robot trực tiếp trên bản đồ – không cần mở web Allytool',blocks:'Ghép khối thành lộ trình, lưu trên ESP32',lift:'Theo dõi và điều khiển thang qua LoRa',robot:'Bản đồ, plan, định vị',cfg:'Bản đồ, vị trí cabin, lộ trình – lưu trên ESP32, không cần nạp lại code',log:'Log ESP32 và gõ lệnh như Serial'};
// ---------- điều hướng / giao diện ----------
function theme(t){t=t||(document.documentElement.dataset.theme=='dark'?'light':'dark');document.documentElement.dataset.theme=t;localStorage.a3theme=t;themeBtn();mvDraw()}
function themeBtn(){const d=document.documentElement.dataset.theme=='dark';document.querySelectorAll('.thIc use').forEach(u=>u.setAttribute('href',d?'#i-sun':'#i-moon'));
 document.querySelectorAll('.thTx').forEach(e=>e.textContent=d?'Giao diện sáng':'Giao diện tối')}
function go(){let p=(location.hash||'').slice(1);if(location.pathname=='/blocks'&&!p)p='blocks';if(!TITLES[p])p='home';
 document.querySelectorAll('.page').forEach(e=>e.classList.toggle('on',e.id=='p-'+p));
 document.querySelectorAll('#side nav a,#tabs a').forEach(a=>a.classList.toggle('on',a.dataset.p==p));q('title').textContent=TITLES[p];q('subtitle').textContent=SUBS[p];drawLogs();if(p=='cfg'&&!cfgDirty)loadCfg();mvShow(p=='map')}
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
 const net=st.liftOnly?['','Neofleet điều khiển']:st.net?(st.login?['ok','Đã kết nối']:['warn','Chưa đăng nhập']):['bad','Mất kết nối'];
 q('sNet').innerHTML=`<i class="dot ${net[0]}"></i>${net[1]}`;
 q('hNet').innerHTML=`<i class="dot ${net[0]}"></i>${st.net||st.liftOnly?net[1]:'Không có mạng'}`;q('hNetS').textContent=st.net?`${st.link} · ESP32 ${st.ip}`:'Kiểm tra cáp Ethernet';
 const liftOk=L.radio&&L.valid&&L.alive;
 q('sLift').innerHTML=!L.radio?'<i class="dot bad"></i>LoRa lỗi':!L.valid?'<i class="dot warn"></i>Chưa nghe':`<i class="dot ${L.alive?'ok':'bad'}"></i>Tầng ${L.floor}`;
 q('hLift').textContent=!L.radio?'LoRa lỗi':!L.valid?'Chưa nghe thấy':`Tầng ${L.floor}`;
 q('hLiftS').innerHTML=liftOk?`${rssiBars(L.rssi)}cửa ${esc(L.door)} · ${esc(L.motion)}`:L.valid?'<span style="color:var(--bad)">Mất tín hiệu</span>':'Chờ gói trạng thái từ thang';
 q('hHold').innerHTML=st.hold?'<span style="color:var(--warn)">Đang giữ</span>':'Không giữ';
 q('elev').classList.toggle('off',!liftOk);
 q('lFloor').textContent=L.valid?L.floor:'–';q('lDoor').textContent=L.valid?L.door:'–';q('lMot').textContent=L.valid?L.motion:'–';
 q('dUp').classList.toggle('on',liftOk&&/lên/i.test(L.motion));q('dDn').classList.toggle('on',liftOk&&/xuống/i.test(L.motion));
 q('lRssi').innerHTML=L.valid?`${rssiBars(L.rssi)}${L.rssi} dBm`:'–';q('lAge').innerHTML=L.age>=0?(L.alive?`${(L.age/1000).toFixed(1)} s trước`:`<span style="color:#ff8a8f">${Math.round(L.age/1000)} s trước – mất tín hiệu</span>`):'–';
 q('lHold').innerHTML=st.hold?'<span style="color:#ffb35c">Đang giữ cửa</span>':'Không';
 q('lErrs').innerHTML=L.errs&&L.errs.length?L.errs.map(e=>`<div class="li flat"><span class="chip plain ${/E/.test(e.code[1])?'bad':'warn'}">${esc(e.code)}</span><div class="grow">${esc(e.text)}</div><span class="hint">${e.ago}s trước</span></div>`).join(''):'<div class="hint">Không có lỗi nào</div>';
 // việc
 const chip=q('jobChip');let txt='Rảnh',c='',pct=0,hs='idle';
 if(ss&&ss.active){txt=ss.waiting?`⏸ ${ss.name}: chờ Tiếp tục (khối ${ss.block+1}/${ss.count})`:`${ss.name}: khối ${ss.block+1}/${ss.count}`;c=ss.waiting?'warn':'acc';hs=ss.waiting?'wait':'run';pct=100*Math.max(0,ss.block)/ss.count}
 else if(st.active){txt=st.step;c='acc';hs='run'}
 else if(st.cmd||st.liftCmd){txt='Đang chạy lệnh: '+[st.cmd,st.liftCmd].filter(x=>x).join(', ')+(st.queued?` (+${st.queued} chờ)`:'');c='acc';hs='run'}
 else if(fresh()&&ss&&ss.ran&&ss.failed>=0){txt=`✘ ${ss.name}: lỗi ở khối ${ss.failed+runOff+1} ✕`;c='bad';hs='bad'}
 else if(fresh()&&!st.lastOk){txt='✘ Việc trước lỗi – xem log ✕';c='bad';hs='bad'}
 else if(fresh()&&st.lastOk){txt='✔ Việc trước xong ✕';c='ok';hs='ok'}
 const done=/✕$/.test(txt);
 chip.textContent=txt;chip.className='chip '+c;chip.title=done?'Bấm để ẩn':'';chip.style.cursor=done?'pointer':'';
 q('contBtn').style.display=q('contBtn2').style.display=ss&&ss.waiting?'':'none';q('hideBtn').style.display=done?'':'none';
 const H=q('hero');if(H.dataset.s!=hs){H.dataset.s=hs;q('hIc').innerHTML=`<use href="#i-${{idle:'chk',run:'moving',wait:'pause',ok:'chk',bad:'warn'}[hs]}"/>`}
 q('hJob').textContent=ss&&ss.active?ss.name:st.active?'Đang chạy':hs=='idle'?'Rảnh':txt.replace(/^[✘✔] /,'').replace(/ ✕$/,'');
 q('hJobS').textContent=st.active?st.step:hs=='idle'?'Sẵn sàng nhận lệnh':hs=='run'?txt:'Bấm ✕ trên chip hoặc “Ẩn kết quả” để xoá thông báo';
 q('hBar').style.width=(st.active?pct:0)+'%';q('hBar').parentNode.style.visibility=ss&&ss.active?'':'hidden';
 if(!q('hRoutes').dataset.done){q('hRoutes').dataset.done=1;
  q('hRoutes').innerHTML=st.routes.length?st.routes.map(r=>`<div class="li"><span class="av cfg">${ic('route')}</span><div class="grow"><div class="nm">${esc(r.name)}</div><div class="ds">${esc(r.desc)}</div></div>
   <div class="acts"><button class="btn sm go" onclick="ask('Chạy lộ trình ${esc(r.name)}? Robot di chuyển và gọi thang thật.')&&cmd('route ${esc(r.name)}')">${ic('play','f')}Chạy</button></div></div>`).join(''):'<div class="hint">Không có</div>';
  q('lFloors').innerHTML=st.floors.filter(f=>f.lift>-128).map(f=>`<button class="flbtn" onclick="callFloor(${f.lift})"><b>${f.lift}</b><div><em>Tầng ${f.lift}</em><span>${esc(f.name)}</span></div></button>`).join('')||'<div class="hint">Chưa điền lift_floor trong config.h</div>'}
 paintRun()}
async function poll(){try{st=await (await fetch('/api/state')).json();
  if(ackSeq===null)ackSeq=st.active?st.jobSeq-1:st.jobSeq; // mở / tải lại trang: không hiện kết quả việc cũ
  if(ackPending&&!st.active){ackSeq=st.jobSeq;ackPending=false}paint();
  const l=await (await fetch('/api/log?since='+since)).json();if(l.next<since)logs=[];
  if(l.lines.length){logs.push(...l.lines);if(logs.length>1500)logs=logs.slice(-1200);drawLogs()}since=l.next;
  if(prevLift&&!st.liftCmd){const r=[...logs].reverse().find(x=>/Thang: .*→/.test(x));if(r){const m=r.replace(/^\[[^\]]*\]\s*/,'');toast(m,/→ OK/.test(m)?'ok':'bad')}}
  if(prevCmd&&!st.cmd)toast('Xong: '+prevCmd);
  prevLift=st.liftCmd;prevCmd=st.cmd;mvState();
  q('sConn').innerHTML='<i class="dot ok"></i>Đã kết nối';
  q('sMode').textContent=st.liftOnly?'Chỉ thang':'Robot + thang';q('mFull').classList.toggle('on',!st.liftOnly);q('mLift').classList.toggle('on',!!st.liftOnly);
  q('rLiftOnly').style.display=st.liftOnly?'':'none';
  q('sWeb').innerHTML=st.webIp?`<i class="dot ok"></i>${esc(st.webIp)}`:'<i class="dot"></i>chưa nối'}
 catch(e){q('sConn').innerHTML='<i class="dot bad"></i>Mất kết nối'}}
// ---------- bản đồ trực tiếp ----------
// Ảnh và vị trí lấy THẲNG từ robot, không qua ESP32, không cần đăng nhập:
//   ảnh  http://<robot>:29876/resource/map/<…>/map.png     vị trí  ws://<robot>:29997/robot (tin ROBOT_GESTURE ~2 lần/giây)
// ESP32 chỉ trả bản đồ đang dùng + thông số ghép toạ độ (/api/robot/maps). Ảnh kiểu ROS: origin = góc dưới trái, mét.
const RSTATE=['','Rảnh','Đang làm','Đang về sạc','Tạm dừng','Tạm dừng','Rảnh','Đang làm','Điều khiển tay','Đang sạc','Dừng','Lỗi'];
const mv={on:false,host:localStorage.a3rhost||'10.42.0.1',maps:null,cur:'',view:'',manual:false,m:null,img:null,imgOk:false,
 pose:null,trail:[],rb:null,task:null,ws:null,hb:0,s:1,tx:0,ty:0,follow:true,pt:new Map(),click:null,loadAt:0,loading:false,err:''};
let mvRaf=0;
function mvInfo(t){q('mvInfo').textContent=t}
function mvSetHost(h){h=h.trim();if(!h||h==mv.host)return;mv.host=localStorage.a3rhost=h;mvWs(false);mvWs(true);mv.m=null;mvUseMap()}
function mvShow(on){if(on==mv.on)return;mv.on=on;if(!on){mvWs(false);return}
 q('mvHost').value=mv.host;mvWs(true);mvSize();if(!cfg)loadCfg().then(mvDraw);if(!mv.maps||Date.now()-mv.loadAt>15000)mvLoad();else mvDraw()}
async function mvLoad(quiet){if(mv.loading)return;mv.loading=true;if(!mv.maps)mvInfo('Đang đọc bản đồ từ robot…');
 try{const r=await fetch('/api/robot/maps');if(!r.ok)throw new Error(await r.text());const d=await r.json();
  if(mv.cur&&d.current!=mv.cur)mv.trail=[];mv.maps=d.maps;mv.cur=d.current;mv.err='';
  if(!mv.manual||!mv.maps.some(m=>m.name==mv.view)){mv.view=mv.cur;mv.manual=false}
  if(!mv.click)mvInfo('');mvSelFill();mvUseMap()}
 catch(e){mv.err=e.message;if(!mv.click)mvInfo('');if(!quiet)toast('Không đọc được bản đồ: '+e.message,'bad');mvDraw()}
 finally{mv.loading=false;mv.loadAt=Date.now();mvBar()}}
function mvSelFill(){q('mvSel').innerHTML=(mv.maps||[]).map(m=>`<option value="${esc(m.name)}"${m.name==mv.view?' selected':''}>${esc(m.name)}${m.name==mv.cur?' (đang dùng)':''}</option>`).join('')}
function mvPick(n){mv.view=n;mv.manual=n!=mv.cur;mv.click=null;mvInfo('');mvUseMap();mvBar()}
function mvUseMap(){const m=(mv.maps||[]).find(x=>x.name==mv.view);q('mvName').textContent=m?m.name:'Bản đồ';
 if(!m){mv.m=null;mv.imgOk=false;mvDraw();return}
 const same=mv.m&&mv.m.img==m.img&&mv.img&&mv.img.src.includes(mv.host);mv.m=m;if(same){mvDraw();return}
 mv.imgOk=false;const im=new Image();mv.img=im;
 im.onload=()=>{if(mv.img!==im)return;mv.imgOk=true;mvFit()};
 im.onerror=()=>{if(mv.img!==im)return;mvDraw();toast('Không tải được ảnh bản đồ từ '+mv.host+' – máy này đã bắt WiFi robot chưa?','bad')};
 im.src=`http://${mv.host}:29876${m.img}`;mvDraw()}
function mvState(){if(!mv.on||document.hidden||mv.loading)return;if(Date.now()-mv.loadAt>15000)mvLoad(true)} // gọi mỗi lần poll: đọc lại bản đồ đang dùng mỗi 15 s
// --- WebSocket của robot ---
function mvWs(on){if(!on){clearInterval(mv.hb);if(mv.ws){const w=mv.ws;mv.ws=null;w.onclose=null;try{w.close()}catch(e){}}mvBar();return}
 if(mv.ws)return;let w;try{w=new WebSocket(`ws://${mv.host}:29997/robot`)}catch(e){return}mv.ws=w;
 w.onopen=()=>{mvBar();w.send('{"type":"HEARTBEAT","msg":"PING"}')};
 w.onmessage=e=>{let j;try{j=JSON.parse(e.data)}catch(x){return}mvMsg(j)};
 w.onclose=()=>{if(mv.ws!==w)return;mv.ws=null;clearInterval(mv.hb);mvBar();if(mv.on)setTimeout(()=>{if(mv.on)mvWs(true)},3000)};
 clearInterval(mv.hb);mv.hb=setInterval(()=>{if(w.readyState==1)w.send('{"type":"HEARTBEAT","msg":"PING"}')},3000)}
function mvMsg(j){const c=j.content||{};
 if(j.type=='ROBOT_GESTURE'&&c.position){const o=c.orientation||{},ox=o.x||0,oy=o.y||0,oz=o.z||0,ow=o.w==null?1:o.w;
  const p={x:c.position.x,y:c.position.y,yaw:Math.atan2(2*(ow*oz+ox*oy),1-2*(oy*oy+oz*oz)),v:c.speed||0,t:Date.now()},l=mv.trail[mv.trail.length-1];
  if(l&&Math.hypot(p.x-l.x,p.y-l.y)>3)mv.trail=[]; // nhảy xa = vừa định vị lại / đổi bản đồ
  if(!l||Math.hypot(p.x-l.x,p.y-l.y)>.05){mv.trail.push(p);if(mv.trail.length>800)mv.trail.splice(0,200)}
  mv.pose=p;if(mv.follow&&mvRobotHere())mvCenter(p);mvDraw();mvBar()}
 else if(j.type=='ROBOT'){const was=mv.rb?mv.rb.localization:null;mv.rb=c;
  if(was===false&&c.localization)setTimeout(()=>mvLoad(true),1500); // vừa định vị xong (thường sau khi đổi bản đồ)
  mvBar();mvDraw()}
 else if(j.type=='TASK_STATUS')mv.task=c}
// --- vẽ ---
const mvRobotHere=()=>mv.imgOk&&mv.view==mv.cur&&!!mv.pose;
function mvW2S(x,y){const m=mv.m,H=mv.img.naturalHeight;return[((x-m.ox)/m.res)*mv.s+mv.tx,(H-(y-m.oy)/m.res)*mv.s+mv.ty]} // mét → điểm màn hình
function mvS2W(sx,sy){const m=mv.m,H=mv.img.naturalHeight;return[((sx-mv.tx)/mv.s)*m.res+m.ox,(H-(sy-mv.ty)/mv.s)*m.res+m.oy]}
function mvCenter(p){const w=q('mvW'),[sx,sy]=mvW2S(p.x,p.y);mv.tx+=w.clientWidth/2-sx;mv.ty+=w.clientHeight/2-sy}
function mvFit(user){if(!mv.imgOk)return;const w=q('mvW'),W=mv.img.naturalWidth,H=mv.img.naturalHeight;
 mv.s=Math.min(w.clientWidth/W,w.clientHeight/H)*.95;mv.tx=(w.clientWidth-W*mv.s)/2;mv.ty=(w.clientHeight-H*mv.s)/2;
 if(user)mvFollow(false);else if(mv.follow&&mvRobotHere())mvCenter(mv.pose);mvDraw()}
function mvFollow(on){mv.follow=on;q('mvFol').classList.toggle('on',on);if(on&&mvRobotHere()){mvCenter(mv.pose);mvDraw()}}
function mvZoom(f,cx,cy){const s=Math.min(40,Math.max(.05,mv.s*f));f=s/mv.s;mv.tx=cx-(cx-mv.tx)*f;mv.ty=cy-(cy-mv.ty)*f;mv.s=s;
 if(mv.follow&&mvRobotHere())mvCenter(mv.pose);mvDraw()}
function mvSize(){const c=q('mv'),w=q('mvW'),r=devicePixelRatio||1;c.width=Math.round(w.clientWidth*r);c.height=Math.round(w.clientHeight*r);mvDraw()}
function mvDraw(){if(!mvRaf)mvRaf=requestAnimationFrame(mvPaint)}
function mvArrow(x,sx,sy,yaw,r,fill,line){const a=-yaw;x.save();x.translate(sx,sy);x.rotate(a);
 x.beginPath();x.arc(0,0,r,0,7);x.fillStyle=fill;x.fill();x.lineWidth=2;x.strokeStyle=line;x.stroke();
 x.beginPath();x.moveTo(r*1.9,0);x.lineTo(r*.55,-r*.7);x.lineTo(r*.55,r*.7);x.closePath();x.fillStyle=fill;x.fill();x.stroke();x.restore()}
function mvPaint(){mvRaf=0;if(!mv.on)return;const c=q('mv'),x=c.getContext('2d'),r=devicePixelRatio||1,cs=getComputedStyle(document.documentElement),
 col=n=>cs.getPropertyValue(n).trim(),W=c.width/r,H=c.height/r;
 x.setTransform(r,0,0,r,0,0);x.clearRect(0,0,W,H);x.font='600 12px system-ui,sans-serif';
 if(!mv.imgOk){x.fillStyle=col('--mut');x.textAlign='center';x.font='14px system-ui,sans-serif';
  x.fillText(mv.err?mv.err:mv.m?'Đang tải ảnh bản đồ…':mv.maps?'Chưa có bản đồ':'Đang đọc bản đồ…',W/2,H/2);return}
 x.imageSmoothingEnabled=mv.s<1.5;if(document.documentElement.dataset.theme=='dark')x.filter='invert(1) hue-rotate(180deg) brightness(.8)';
 x.drawImage(mv.img,mv.tx,mv.ty,mv.img.naturalWidth*mv.s,mv.img.naturalHeight*mv.s);x.filter='none';
 const k=mv.s/mv.m.res; // số điểm màn hình / 1 mét
 (cfg&&cfg.floors||[]).filter(f=>f.name==mv.m.name&&f.x!=null&&f.y!=null).forEach(f=>{const[sx,sy]=mvW2S(f.x,f.y),h=Math.max(9,.6*k);
  x.save();x.translate(sx,sy);x.rotate(-(f.yaw||0)*Math.PI/180);x.strokeStyle=col('--lift')||'#d98a07';x.lineWidth=2;x.setLineDash([4,3]);
  x.strokeRect(-h,-h,2*h,2*h);x.setLineDash([]);x.beginPath();x.moveTo(0,0);x.lineTo(h*1.4,0);x.stroke();x.restore();
  x.fillStyle=col('--lift')||'#d98a07';x.textAlign='center';x.fillText('Cabin',sx,sy-h-6)});
 if(mvRobotHere()){const t=mv.trail;if(t.length>1){x.beginPath();t.forEach((p,i)=>{const[sx,sy]=mvW2S(p.x,p.y);i?x.lineTo(sx,sy):x.moveTo(sx,sy)});
   x.strokeStyle=col('--acc');x.globalAlpha=.45;x.lineWidth=3;x.lineJoin='round';x.stroke();x.globalAlpha=1}
  const p=mv.pose,[sx,sy]=mvW2S(p.x,p.y),old=Date.now()-p.t>5000,lost=old||(mv.rb&&mv.rb.localization===false);
  mvArrow(x,sx,sy,p.yaw,Math.max(7,.3*k),lost?'#8792ad':col('--acc'),'#fff');
  if(lost){x.fillStyle=col('--bad');x.textAlign='center';x.fillText(old?'mất tín hiệu':'chưa định vị',sx,sy-Math.max(7,.3*k)-8)}}
 if(mv.click){const[sx,sy]=mvW2S(mv.click.x,mv.click.y);x.strokeStyle=col('--bad');x.lineWidth=2;x.beginPath();
  x.moveTo(sx-7,sy);x.lineTo(sx+7,sy);x.moveTo(sx,sy-7);x.lineTo(sx,sy+7);x.stroke()}}
function mvBar(){if(!mv.on)return;const ch=(t,k)=>`<span class="chip ${k||''}">${t}</span>`,b=[],rb=mv.rb,cs=rb&&rb.chassisStatus||{};
 b.push(mv.ws&&mv.ws.readyState==1?ch('Trực tiếp','ok'):ch('Chưa nối được robot '+esc(mv.host),'bad'));
 if(rb){b.push(rb.localization?ch('Đã định vị','ok'):ch('Chưa định vị','warn'));if(RSTATE[rb.robotState])b.push(ch(RSTATE[rb.robotState]));
  if(cs.batteryPercent!=null)b.push(ch('Pin '+Math.round(cs.batteryPercent)+'%'+(cs.charging?' · đang sạc':''),cs.batteryPercent<20?'bad':''));
  if(cs.emergencyStop||cs.emergencyStopManual)b.push(ch('NÚT DỪNG KHẨN đang bấm','bad'));
  if(rb.haveTaskRunning&&mv.task)b.push(ch('Nhiệm vụ '+Math.round(mv.task.percentage||0)+'%','acc'))}
 const p=mv.pose;if(p)b.push(ch(`x ${p.x.toFixed(2)} · y ${p.y.toFixed(2)} · ${Math.round(p.yaw*180/Math.PI)}°`+(p.v?` · ${p.v.toFixed(2)} m/s`:'')));
 if(mv.maps&&mv.view!=mv.cur)b.push(ch('Đang xem bản đồ khác – robot đang ở '+esc(mv.cur||'?'),'warn'));
 if(mv.err)b.push(ch('Bản đồ: '+esc(mv.err),'bad'));
 q('mvBar').innerHTML=b.join('')}
(()=>{const c=q('mv');let moved=0;
 c.addEventListener('pointerdown',e=>{try{c.setPointerCapture(e.pointerId)}catch(x){}mv.pt.set(e.pointerId,[e.offsetX,e.offsetY]);if(mv.pt.size==1)moved=0});
 c.addEventListener('pointermove',e=>{if(!mv.pt.has(e.pointerId))return;const p0=mv.pt.get(e.pointerId),p=[e.offsetX,e.offsetY];
  if(mv.pt.size==1){const dx=p[0]-p0[0],dy=p[1]-p0[1];moved+=Math.abs(dx)+Math.abs(dy);if(moved>4){mv.tx+=dx;mv.ty+=dy;mvFollow(false)}}
  else{const o=[...mv.pt].find(([id])=>id!=e.pointerId)[1],d0=Math.hypot(p0[0]-o[0],p0[1]-o[1]),d1=Math.hypot(p[0]-o[0],p[1]-o[1]);
   moved=99;if(d0>0)mvZoom(d1/d0,(p[0]+o[0])/2,(p[1]+o[1])/2)}
  mv.pt.set(e.pointerId,p);mvDraw()});
 const up=e=>{if(!mv.pt.has(e.pointerId))return;mv.pt.delete(e.pointerId);
  if(e.type=='pointerup'&&moved<=4&&!mv.pt.size&&mv.imgOk){const[wx,wy]=mvS2W(e.offsetX,e.offsetY);mv.click={x:wx,y:wy};mvInfo(`Điểm đã bấm: x ${wx.toFixed(2)} · y ${wy.toFixed(2)}`);mvDraw()}};
 c.addEventListener('pointerup',up);c.addEventListener('pointercancel',up);
 c.addEventListener('wheel',e=>{e.preventDefault();mvZoom(Math.exp(-e.deltaY*.0015),e.offsetX,e.offsetY)},{passive:false});
 c.addEventListener('dblclick',()=>mvFit(true));
 new ResizeObserver(()=>{if(mv.on)mvSize()}).observe(q('mvW'));
 document.addEventListener('visibilitychange',()=>{if(!mv.on)return;if(document.hidden)mvWs(false);else mvWs(true)})})();
// ---------- cấu hình bản đồ / lộ trình ----------
let cfg=null,cfgDirty=false;
function cfgSetDirty(d){cfgDirty=d;q('cfgSave').classList.toggle('pri',d);q('cfgSave').innerHTML=ic('save')+(d?'Lưu thay đổi':'Lưu')}
async function loadCfg(force){if(force&&cfgDirty&&!ask('Bỏ các thay đổi chưa lưu?'))return;
 try{const r=await fetch('/api/floors');if(!r.ok)throw new Error(await r.text());cfg=await r.json();cfgSetDirty(false);drawCfg()}catch(e){toast('Không đọc được cấu hình: '+e.message,'bad')}}
function plList(m){const k=names?names.maps.findIndex(x=>x.name==m):-1;return k>=0?'dl-p-'+k:'dl-plans'}
const nv=v=>v==null?'':v;
function drawCfg(){if(!cfg)return;const web=cfg.source=='web';q('cfgSrc').className='chip '+(web?'ok':'warn');
 q('cfgSrc').textContent=web?'Đang dùng cấu hình lưu trên ESP32':'Đang dùng mặc định trong config.h';
 const inp=(i,k,v,o)=>`<input class="inp ${o&&o.n?'n':''}" data-i="${i}" data-k="${k}" value="${esc(nv(v))}" ${o&&o.t?`type="number" step="any"`:''} ${o&&o.l?`list="${o.l}"`:''} placeholder="${o&&o.ph||''}">`;
 q('cfgF').innerHTML=cfg.floors.map((f,i)=>{const l=plList(f.name);return`<tr><td><span class="no">${i}</span></td><td class="nm">${inp(i,'name',f.name,{l:'dl-maps',ph:'vd Sanh_A10'})}</td>
  <td>${inp(i,'lift',f.lift,{t:1,n:1,ph:'–'})}</td><td>${inp(i,'in',f.in,{l,ph:'không dùng'})}</td><td>${inp(i,'out',f.out,{l,ph:'không dùng'})}</td><td>${inp(i,'turn',f.turn,{l,ph:'không xoay'})}</td>
  <td>${inp(i,'x',f.x,{t:1,n:1})}</td><td>${inp(i,'y',f.y,{t:1,n:1})}</td><td>${inp(i,'yaw',f.yaw,{t:1,n:1})}</td>
  <td class="acts"><button class="btn sm ic" title="Lấy toạ độ cabin từ plan trên robot" onclick="pickPose(${i})">${ic('loc')}</button><button class="btn sm ic ghost" title="Xoá" onclick="delF(${i})">${ic('trash')}</button></td></tr>`}).join('')
  ||'<tr><td colspan="10"><div class="empty">Chưa có bản đồ nào – bấm Thêm bản đồ</div></td></tr>';
 drawRoutes()}
function drawRoutes(){const opts=v=>'<option value="">– chọn –</option>'+cfg.floors.filter(f=>f.name).map(f=>`<option ${f.name==v?'selected':''}>${esc(f.name)}</option>`).join('');
 const pl=(i,k,v,m)=>`<input class="inp" data-r="${i}" data-k="${k}" value="${esc(v)}" list="${plList(m)}" placeholder="bỏ qua">`;
 q('cfgR').innerHTML=cfg.routes.map((r,i)=>`<tr><td><span class="no">${i+1}</span></td><td class="nm"><input class="inp" data-r="${i}" data-k="name" value="${esc(r.name)}" placeholder="vd 12A_A10"></td>
  <td>${pl(i,'before',r.before,r.src)}</td><td><select class="inp" data-r="${i}" data-k="src">${opts(r.src)}</select></td><td><select class="inp" data-r="${i}" data-k="dst">${opts(r.dst)}</select></td>
  <td>${pl(i,'after',r.after,r.dst)}</td><td class="acts"><button class="btn sm ic ghost" title="Xoá" onclick="delR(${i})">${ic('trash')}</button></td></tr>`).join('')
  ||'<tr><td colspan="7"><div class="empty">Chưa có lộ trình cố định</div></td></tr>'}
function cfgInput(e){const t=e.target,k=t.dataset.k;if(!k)return;t.classList.remove('bad');
 if(t.dataset.i!=null){const f=cfg.floors[+t.dataset.i];let v=t.value.trim();
  if(k=='name'){const old=f.name;cfg.routes.forEach(r=>{if(r.src==old)r.src=v;if(r.dst==old)r.dst=v});f.name=v;
   t.closest('tr').querySelectorAll('[data-k=in],[data-k=out],[data-k=turn]').forEach(x=>x.setAttribute('list',plList(v)));if(e.type=='change')drawRoutes()}
  else f[k]=['lift','x','y','yaw'].includes(k)?(v===''?null:+v):v}
 else{const r=cfg.routes[+t.dataset.r];r[k]=k=='name'?t.value.replace(/\s/g,''):t.value.trim();if(k=='src'||k=='dst')drawRoutes()}
 cfgSetDirty(true)}
['input','change'].forEach(ev=>{q('cfgF').addEventListener(ev,cfgInput);q('cfgR').addEventListener(ev,cfgInput)});
function addF(){cfg.floors.push({name:'',lift:null,in:'EL_IN',out:'EL_OUT',turn:'Xoay',x:0,y:0,yaw:0});cfgSetDirty(true);drawCfg();
 const r=q('cfgF').lastElementChild;r&&r.querySelector('input').focus()}
function delF(i){const f=cfg.floors[i],u=cfg.routes.filter(r=>r.src==f.name||r.dst==f.name).map(r=>r.name);
 if(u.length)return toast(`Lộ trình ${u.join(', ')} đang dùng '${f.name}' – xoá / sửa lộ trình trước`,'bad');
 if(f.name&&!ask(`Xoá bản đồ '${f.name}' khỏi cấu hình?`))return;cfg.floors.splice(i,1);cfgSetDirty(true);drawCfg()}
function addR(){const n=cfg.floors.filter(f=>f.name);cfg.routes.push({name:'',src:n[0]?n[0].name:'',before:'',dst:n[1]?n[1].name:'',after:''});cfgSetDirty(true);drawRoutes()}
function delR(i){if(cfg.routes[i].name&&!ask(`Xoá lộ trình '${cfg.routes[i].name}'?`))return;cfg.routes.splice(i,1);cfgSetDirty(true);drawRoutes()}
function markBad(sel,msg){const e=document.querySelector(sel);if(e){e.classList.add('bad');e.focus()}toast(msg,'bad');return false}
function checkCfg(){for(const[i,f]of cfg.floors.entries()){const s=`#cfgF [data-i="${i}"]`;
  if(!f.name)return markBad(s+'[data-k=name]',`Dòng ${i}: chưa điền tên bản đồ`);
  for(const k of['x','y','yaw'])if(f[k]==null||isNaN(f[k]))return markBad(s+`[data-k=${k}]`,`'${f.name}': chưa điền ${k=='yaw'?'hướng':k}`)}
 for(const[i,r]of cfg.routes.entries()){const s=`#cfgR [data-r="${i}"]`;
  if(!r.name)return markBad(s+'[data-k=name]',`Lộ trình ${i+1}: chưa điền tên`);
  if(!r.src||!r.dst)return markBad(s+`[data-k=${r.src?'dst':'src'}]`,`Lộ trình '${r.name}': chưa chọn bản đồ`);
  if(r.src==r.dst)return markBad(s+'[data-k=dst]',`Lộ trình '${r.name}': bản đồ đi và đến phải khác nhau`)}
 return true}
async function saveCfg(){if(!cfg||!checkCfg())return;
 try{const t=await post('/api/floors',{floors:cfg.floors,routes:cfg.routes});cfg=JSON.parse(t);cfgSetDirty(false);drawCfg();toast('Đã lưu – dùng ngay, không cần nạp lại','ok')}
 catch(e){toast('Không lưu được: '+e.message,'bad')}}
async function cfgReset(){if(!ask('Xoá cấu hình đã lưu, quay về bảng mặc định trong config.h?'))return;
 try{cfg=JSON.parse(await post('/api/floors/reset',''));cfgSetDirty(false);drawCfg();toast('Đã về mặc định config.h','ok')}catch(e){toast(e.message,'bad')}}
async function pickPose(i){const f=cfg.floors[i];if(!f.name)return toast('Điền tên bản đồ trước','bad');
 const src=f.turn?{plan:f.turn,first:false}:f.out?{plan:f.out,first:true}:f.in?{plan:f.in,first:false}:null;
 if(!src)return toast(`'${f.name}' chưa có plan nào để lấy toạ độ`,'bad');
 const b=document.activeElement;b&&b.classList.add('wait');
 try{const p=JSON.parse(await post('/api/robot/planpoint',{map:f.name,...src}));f.x=p.x;f.y=p.y;f.yaw=p.yaw;cfgSetDirty(true);drawCfg();
  toast(`${f.name}: lấy ${src.first?'điểm đầu':'điểm cuối'} plan ${src.plan} → x ${p.x}, y ${p.y}, ${p.yaw}° – bấm Lưu`,'ok')}
 catch(e){toast('Không lấy được toạ độ: '+e.message,'bad')}finally{b&&b.classList.remove('wait')}}
async function setMode(on){if(st&&!!st.liftOnly==on)return;
 if(!ask(on?'Chuyển sang CHỈ THANG? ESP32 sẽ thôi điều khiển robot, để neofleet điều khiển.':'Chuyển sang ESP32 điều khiển cả robot? ESP32 sẽ đăng nhập robot khi cần → đá phiên của neofleet / web Allytool.'))return;
 try{await post('/api/mode',{liftOnly:on});toast(on?'Đã chuyển sang Chỉ thang':'ESP32 điều khiển cả robot + thang','ok');poll()}catch(e){toast(e.message,'bad')}}
window.addEventListener('beforeunload',e=>{if(cfgDirty){e.preventDefault();e.returnValue=''}});
// ---------- robot: bản đồ & plan ----------
async function loadNames(){q('namesInfo').textContent='Đang tải…';q('rMaps').innerHTML='<div class="empty">Đang tải…</div>';
 try{const r=await fetch('/api/robot/names');if(!r.ok)throw new Error(await r.text());names=await r.json();
  q('dl-maps').innerHTML=names.maps.map(m=>`<option value="${esc(m.name)}">`).join('');
  const pl={};names.maps.forEach(m=>m.plans.forEach(p=>(pl[p]=pl[p]||[]).push(m.name)));
  q('dl-plans').innerHTML=Object.keys(pl).map(p=>`<option value="${esc(p)}" label="${esc(pl[p].join(', '))}">`).join('');
  document.querySelectorAll('datalist[data-pm]').forEach(e=>e.remove());
  names.maps.forEach((m,k)=>{const d=document.createElement('datalist');d.id='dl-p-'+k;d.dataset.pm=1;d.innerHTML=m.plans.map(p=>`<option value="${esc(p)}">`).join('');document.body.appendChild(d)});
  if(S())render();
  if(cfg)drawCfg();
  q('namesInfo').textContent=`Robot đang ở: ${names.current||'?'} · ${names.maps.length} bản đồ, ${Object.keys(pl).length} tên plan`;
  q('rMaps').innerHTML=names.maps.map(m=>{const c=m.name==names.current;return`<div class="maprow ${c?'cur':''}"><div class="hd"><span class="bx map" style="width:30px;height:30px;border-radius:9px;display:grid;place-items:center">${ic('map')}</span><b>${esc(m.name)}</b>${c?'<span class="chip acc plain">Đang dùng</span>':
   `<button class="btn sm" data-sw="${esc(m.name)}">${ic('arr')}Đổi sang</button>`}</div><div class="plans">${m.plans.length?m.plans.map(p=>`<span class="pl">${esc(p)}${c?`<button title="Chạy plan" data-run="${esc(p)}">${ic('play','f')}</button>`:''}</span>`).join(''):'<span class="hint">Không có plan</span>'}</div></div>`}).join('')||'<div class="empty">Robot chưa có bản đồ</div>';
  q('rMaps').querySelectorAll('[data-sw]').forEach(b=>b.onclick=()=>ask('Đổi robot sang bản đồ '+b.dataset.sw+'?')&&cmd('switch '+b.dataset.sw).then(()=>setTimeout(loadNames,15000)));
  q('rMaps').querySelectorAll('[data-run]').forEach(b=>b.onclick=()=>ask('Robot chạy plan '+b.dataset.run+'?')&&cmd('run '+b.dataset.run))}
 catch(e){q('namesInfo').textContent='Không tải được: '+e.message;q('rMaps').innerHTML=`<div class="empty">Không tải được: ${esc(e.message)}</div>`}}
// ---------- lộ trình ghép khối ----------
const CAT={robot:'Robot',map:'Bản đồ',lift:'Thang máy',ctl:'Điều khiển'};
const MODES=[[1,'chỉ đi'],[2,'hút bụi'],[3,'lau sàn'],[4,'đẩy bụi'],[5,'lau + hút']];
const DEF={
 plan:{c:'robot',p:['Chạy plan',{f:'a',l:'plans',w:9},'trên bản đồ',{f:'m',l:'maps',w:10},{f:'mode',s:MODES,w:7},{f:'pw',s:[[1,'tiêu chuẩn'],[2,'mạnh']],w:6,cl:1},{t:'tối đa',cl:1},{f:'to',n:1,w:4,ph:'300',cl:1},{t:'s',cl:1}],d:{a:'',m:''}},charge:{c:'robot',p:['Về sạc']},quit:{c:'robot',p:['Dừng nhiệm vụ robot']},
 switch:{c:'map',p:['Đổi bản đồ',{f:'a',l:'maps',w:11}],d:{a:''}},loccab:{c:'map',p:['Định vị tại cabin']},
 locxy:{c:'map',p:['Định vị x',{f:'x',n:1,w:4},'y',{f:'y',n:1,w:4},'hướng',{f:'yaw',n:1,w:4},'°'],d:{x:0,y:0,yaw:0}},
 call:{c:'lift',p:['Gọi thang tới tầng',{f:'n',n:1,w:3},'→ chờ mở → giữ cửa'],d:{n:1}},free:{c:'lift',p:['Nhả thang (thôi giữ + đóng)']},
 ping:{c:'lift',p:['Ping thang']},hold:{c:'lift',p:['Giữ cửa']},release:{c:'lift',p:['Thôi giữ cửa']},open:{c:'lift',p:['Mở cửa']},close:{c:'lift',p:['Đóng cửa']},
 wait:{c:'ctl',p:['Chờ',{f:'n',n:1,w:3},'giây'],d:{n:5}},pause:{c:'ctl',p:['⏸ Chờ bấm Tiếp tục']},log:{c:'ctl',p:['Ghi log',{f:'a',w:12}],d:{a:''}}};
const SAMPLE={name:'12A_A10',blocks:[{t:'plan',a:'EL_WAIT',m:'Building 12A'},{t:'call',n:13},{t:'plan',a:'EL_IN',m:'Building 12A'},{t:'free'},{t:'call',n:1},
 {t:'switch',a:'Building A10_1'},{t:'loccab'},{t:'wait',n:5},{t:'plan',a:'EL_OUT',m:'Building A10_1'},{t:'free'}]};
const S=()=>scripts[cur];
function setDirty(v){dirty=v;q('dirty').innerHTML=v?'<span class="chip warn">Chưa lưu</span>':'<span class="chip ok">Đã lưu</span>'}
function blockHtml(b,i){const d=DEF[b.t];if(!d)return'';let h=i==null?'<span class="bd">':`<span class="bd"><span class="no">${i+1}</span>`;
 const cln=(b.mode||1)>1;
 for(const p of d.p){if(typeof p=='string'){h+=`<span>${esc(p)}</span>`;continue}
  if(p.cl&&(i==null||!cln))continue; // cường độ / thời gian: chỉ hiện khi chọn chế độ dọn
  if(p.t){h+=`<span>${esc(p.t)}</span>`;continue}
  if(p.s){if(i==null)continue;const v=b[p.f]||1;h+=`<select data-i="${i}" data-f="${p.f}" class="${p.f=='mode'&&cln?'clean':''}">${p.s.map(([k,t])=>`<option value="${k}" ${k==v?'selected':''}>${t}</option>`).join('')}</select>`;continue}
  h+=i==null?'<span class="ph">…</span>':`<input data-i="${i}" data-f="${p.f}" ${p.n?'type="number" step="any"':''} ${p.l?`list="${p.f=='a'&&b.t=='plan'?planList(b.m):'dl-'+p.l}"`:''} style="width:${p.w+1.5}em" value="${esc(b[p.f]??'')}" ${p.ph?`placeholder="${p.ph}"`:''}>`}
 if(i!=null&&b.t=='plan')h+=`<span class="wn" data-w="${i}"></span>`;
 h+='</span>';
 if(i!=null)h+=`<span class="tools"><button title="Chạy riêng khối này" data-a="one" data-i="${i}">${ic('play','f')}</button><button title="Chạy từ khối này, từng khối" data-a="from" data-i="${i}">${ic('step')}</button><span class="gap"></span>`+
  `<button title="Lên" data-a="up" data-i="${i}">${ic('au')}</button><button title="Xuống" data-a="down" data-i="${i}">${ic('ad')}</button><button title="Nhân bản" data-a="dup" data-i="${i}">${ic('copy')}</button><button title="Xoá" data-a="del" data-i="${i}">${ic('x')}</button></span>`;
 return h}
function palette(){let h='';for(const c in CAT){h+=`<div class="cat"><i style="background:var(--${c})"></i>${CAT[c]}</div>`;
  for(const t in DEF)if(DEF[t].c==c)h+=`<div class="blk ${c}" draggable="true" data-new="${t}">${blockHtml({t},null)}</div>`}
 q('pal').innerHTML=h;q('pal').querySelectorAll('[data-new]').forEach(e=>{e.ondragstart=ev=>ev.dataTransfer.setData('text','new:'+e.dataset.new);e.onclick=()=>insert(newBlock(e.dataset.new),S().blocks.length)})}
function newBlock(t){return Object.assign({t},JSON.parse(JSON.stringify(DEF[t].d||{})))}
function insert(b,at){S().blocks.splice(at,0,b);setDirty(true);render()}
function selList(){q('sel').innerHTML=scripts.map((s,i)=>`<option value="${i}" ${i==cur?'selected':''}>${esc(s.name)}</option>`).join('')}
function render(){selList();q('name').value=S().name;const sk=q('stack');
 sk.innerHTML=S().blocks.map((b,i)=>`<div class="blk ${DEF[b.t]?DEF[b.t].c:'ctl'}" draggable="true" data-i="${i}">${blockHtml(b,i)}</div>`).join('');
 sk.querySelectorAll('.blk').forEach(e=>e.ondragstart=ev=>{if(ev.target.tagName=='INPUT'||ev.target.tagName=='SELECT'){ev.preventDefault();return}ev.dataTransfer.setData('text','move:'+e.dataset.i)});
 sk.querySelectorAll('select').forEach(e=>e.onchange=()=>{const b=S().blocks[e.dataset.i];b[e.dataset.f]=Number(e.value);
  if(e.dataset.f=='mode'&&b.mode==4)b.pw=1;setDirty(true);render()});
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
function addScript(){const n=prompt('Tên lộ trình:',uniq('lo_trinh'));if(!n)return;scripts.push({name:uniq(n.trim()),blocks:[]});cur=scripts.length-1;setDirty(true);render()}
function dupScript(){const c=JSON.parse(JSON.stringify(S()));c.name=uniq(c.name);scripts.push(c);cur=scripts.length-1;setDirty(true);render()}
function delScript(){if(!ask('Xoá lộ trình '+S().name+'? (bấm Lưu để xoá hẳn trên ESP32)'))return;scripts.splice(cur,1);if(!scripts.length)scripts.push({name:'lo_trinh',blocks:[]});cur=0;setDirty(true);render()}
function rename(v){S().name=v;setDirty(true);selList();renderHomeScripts()}
function clean(s){return{name:s.name.trim(),blocks:s.blocks.map(b=>{const o={t:b.t};for(const k of['a','m','n','x','y','yaw'])if(k in b&&!(k=='m'&&b[k]===''))o[k]=b[k];
 if(b.t=='plan'&&(b.mode||1)>1){o.mode=b.mode;o.pw=b.mode==4?1:(b.pw||1);if(b.to)o.to=b.to}return o})}}
async function save(){try{await post('/api/scripts',{scripts:scripts.map(clean)});setDirty(false);renderHomeScripts();toast('Đã lưu vào ESP32','ok')}catch(e){alert('Chưa lưu: '+e.message)}}
function exportJson(){const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([JSON.stringify({scripts:scripts.map(clean)},null,1)],{type:'application/json'}));a.download='lo_trinh_a3.json';a.click()}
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
// Nút trong HTML (onclick="…") hiểu 'scripts' là document.scripts → gọi qua hàm này
function runSaved(i,step){runScript(clean(scripts[i]),step)}
function renderHomeScripts(){q('hScripts').innerHTML=scripts.filter(s=>s.blocks.length).map(s=>{const i=scripts.indexOf(s);
 return`<div class="li"><span class="av">${ic('route')}</span><div class="grow"><div class="nm">${esc(s.name)}</div><div class="ds">${s.blocks.length} khối · ${esc(s.blocks.filter(b=>b.t=='plan').map(b=>b.a+(b.m?' @'+b.m:'')).join(' → ')||'—')}</div></div>
 <div class="acts"><button class="btn sm ghost ic" title="Sửa" onclick="cur=${i};render();location.hash='#blocks'">${ic('edit')}</button><button class="btn sm ghost ic" title="Xoá" onclick="delSaved(${i})">${ic('trash')}</button>
 <button class="btn sm" title="Chạy từng khối" onclick="runSaved(${i},true)">${ic('step')}Từng khối</button><button class="btn sm go" onclick="runSaved(${i},false)">${ic('play','f')}Chạy</button></div></div>`}).join('')||'<div class="empty">Chưa có lộ trình – tạo ở mục <a href="#blocks">Lộ trình</a></div>'}
// Xoá 1 lộ trình: chỉ xoá đúng lộ trình đó trong bản đã lưu trên ESP32 (không lưu kèm các sửa đổi chưa lưu khác)
async function delSaved(i){const name=scripts[i].name,ss=st&&st.script;
 if(ss&&ss.active&&ss.name==name)return alert('Lộ trình đang chạy – bấm DỪNG trước');
 if(!ask(`Xoá lộ trình "${name}"? Không khôi phục được (trừ khi đã Xuất file).`))return;
 try{const d=await (await fetch('/api/scripts')).json();const list=(d.scripts||[]).filter(s=>s.name!=name);
  if(list.length!=(d.scripts||[]).length)await post('/api/scripts',{scripts:list});
  scripts.splice(i,1);if(!scripts.length)scripts.push({name:'lo_trinh',blocks:[]});if(cur>=scripts.length)cur=0;render()}
 catch(e){alert('Chưa xoá được: '+e.message)}}
function paintRun(){const els=q('stack').querySelectorAll('.blk');els.forEach(e=>e.classList.remove('run','done','err'));
 const ss=st&&st.script,busy=!!(st&&st.active);q('bRun').disabled=q('bStep').disabled=busy;
 sk_busy(busy);
 if(!ss||!ss.ran||!fresh()){q('runStat').textContent='';return}
 const hide=' <button class="btn sm ghost" onclick="dismiss()">'+ic('x')+'Ẩn</button>';
 q('runStat').innerHTML=ss.active?(ss.waiting?'<span class="chip warn">Chờ bấm Tiếp tục</span>':'<span class="chip acc">'+esc(st.step)+'</span>'):ss.failed>=0?`<span class="chip bad">Lỗi ở khối ${ss.failed+runOff+1} – xem log</span>${hide}`:
  ss.block>=ss.count?`<span class="chip ok">Xong</span>${hide}`:hide;
 if(runSig!==JSON.stringify(clean(S())))return;
 const a=runOff,z=runOff+ss.count;
 els.forEach((e,i)=>{if(i<a||i>=z)return;const k=i-a;if(k<ss.block||ss.block>=ss.count)e.classList.add('done');if(k==ss.block&&ss.active)e.classList.add('run');if(k==ss.failed&&!ss.active)e.classList.add('err')})}
// Đang chạy thì khoá nút chạy theo khối
function sk_busy(b){q('stack').querySelectorAll('button[data-a="one"],button[data-a="from"]').forEach(x=>x.disabled=b)}
window.onbeforeunload=()=>dirty?'Chưa lưu':undefined;
(async()=>{themeBtn();go();palette();
 try{const d=await (await fetch('/api/scripts')).json();scripts=d.scripts||[]}catch(e){}
 if(!scripts.length){scripts=[JSON.parse(JSON.stringify(SAMPLE))];render();setDirty(true)}else{render();setDirty(false)}
 poll();setInterval(poll,1000)})();
</script></body></html>)HTML";
