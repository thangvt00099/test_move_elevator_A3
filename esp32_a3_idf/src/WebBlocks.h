#pragma once
// Trang ghép khối kiểu Scratch: http://192.168.4.1/blocks
// Kéo khối từ bảng bên trái vào kịch bản (hoặc bấm vào khối để thêm vào cuối), kéo để đổi thứ tự,
// kéo ra ngoài bảng khối để xoá. Lưu vào ESP32 (NVS), chạy cả bài hoặc từng khối.
inline constexpr char BLOCKS_PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="vi"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Ghép khối – Robot A3</title>
<style>
:root{--bg:#eef1f5;--card:#fff;--ink:#1d2330;--mut:#667085;--line:#d9dde3;--robot:#4c97ff;--map:#9966ff;--lift:#ff8c1a;--ctl:#59c059;--red:#d1242f;--ok:#1a7f37}
*{box-sizing:border-box}body{margin:0;font:15px/1.4 system-ui,sans-serif;background:var(--bg);color:var(--ink)}
header{position:sticky;top:0;z-index:5;background:var(--ink);color:#fff;padding:8px 12px;display:flex;gap:10px;align-items:center;flex-wrap:wrap}
header h1{font-size:16px;margin:0}header a{color:#cfe0ff}header .sp{flex:1}
#stopAll{background:var(--red);color:#fff;border:0;border-radius:8px;padding:9px 16px;font-weight:700}
.wrap{display:grid;grid-template-columns:250px 1fr;gap:12px;padding:12px;max-width:1200px;margin:0 auto}
@media(max-width:760px){.wrap{grid-template-columns:1fr}}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:10px}
h2{font-size:12px;text-transform:uppercase;letter-spacing:.05em;color:var(--mut);margin:4px 0 8px}
#palette{position:sticky;top:60px;align-self:start;max-height:calc(100vh - 72px);overflow:auto}
.cat{margin:10px 0 4px;font-size:12px;font-weight:700;display:flex;align-items:center;gap:6px}
.cat i{width:12px;height:12px;border-radius:50%;display:inline-block}
.blk{position:relative;color:#fff;border-radius:7px;padding:8px 10px 8px 12px;margin:6px 0;display:flex;align-items:center;gap:6px;flex-wrap:wrap;
 font-weight:600;font-size:14px;box-shadow:0 2px 0 rgba(0,0,0,.18);cursor:grab;user-select:none}
.blk::before{content:"";position:absolute;top:-5px;left:18px;width:22px;height:7px;border-radius:0 0 5px 5px;background:inherit}
.blk.robot{background:var(--robot)}.blk.map{background:var(--map)}.blk.lift{background:var(--lift)}.blk.ctl{background:var(--ctl)}
.blk input{border:0;border-radius:12px;padding:3px 8px;font:inherit;font-weight:500;color:#1d2330;min-width:0}
.blk .no{background:rgba(0,0,0,.22);border-radius:10px;padding:0 7px;font-size:12px}
.blk .tools{margin-left:auto;display:flex;gap:2px}
.blk .tools button{background:rgba(255,255,255,.22);border:0;color:#fff;border-radius:5px;width:26px;height:24px;cursor:pointer;font-size:13px}
.blk.run{outline:3px solid #ffd400;outline-offset:2px;animation:pulse 1s infinite}
.blk.done{opacity:.75}.blk.done .no::after{content:" ✓"}
.blk.err{outline:3px solid var(--red);outline-offset:2px}
.blk .badge{background:#fff;color:var(--ink);border-radius:10px;padding:0 8px;font-size:12px}
@keyframes pulse{50%{outline-color:#fff3a0}}
.hat{background:#ffbf00;color:#3b2c00;border-radius:16px 16px 7px 7px;padding:10px 12px;font-weight:700;display:flex;gap:8px;align-items:center;flex-wrap:wrap}
.hat input{border:0;border-radius:12px;padding:4px 10px;font:inherit;font-weight:600;width:200px;max-width:60vw}
#stack{min-height:60px;padding:2px 0 2px 0}
.ins{height:4px;background:#1f6feb;border-radius:2px;margin:2px 0}
.dropend{border:2px dashed var(--line);border-radius:8px;padding:12px;color:var(--mut);text-align:center;margin-top:6px}
.bar{display:flex;gap:6px;flex-wrap:wrap;align-items:center;margin:6px 0}
button.b{border:1px solid var(--line);background:#fff;border-radius:7px;padding:7px 11px;font-size:14px;cursor:pointer}
button.go{background:var(--ok);border-color:var(--ok);color:#fff}button.pri{background:#1f6feb;border-color:#1f6feb;color:#fff}
button:disabled{opacity:.45;cursor:default}
select{border:1px solid var(--line);border-radius:7px;padding:7px;font-size:14px;max-width:220px}
#status{font-weight:600}.hint{color:var(--mut);font-size:13px}.dirty{color:#9a6700;font-weight:600}
#logbox{height:240px;overflow:auto;background:#0d1117;color:#d6dde6;border-radius:8px;padding:8px;font:12.5px/1.45 ui-monospace,monospace;white-space:pre-wrap}
</style></head><body>
<header><h1>🧩 Ghép khối</h1><a href="/">← Bảng điều khiển</a><span class="sp"></span><span id="conn" class="hint"></span>
<button id="stopAll" onclick="cmd('stop')">■ DỪNG</button></header>
<div class="wrap">
<div id="palette" class="card"><h2>Khối (kéo vào kịch bản hoặc bấm để thêm)</h2><div id="pal"></div>
<p class="hint">Kéo khối từ kịch bản thả vào đây để xoá.</p>
<button class="b" onclick="loadNames()">↻ Tải map/plan từ robot</button>
<p class="hint" id="namesInfo">Để gợi ý tên map/plan khi gõ. Lưu ý: ESP32 đăng nhập robot → web Allytool sẽ bị đăng xuất.</p></div>
<div>
<div class="card">
 <div class="bar"><select id="sel" onchange="pick(this.value)"></select>
  <button class="b" onclick="addScript()">＋ Mới</button><button class="b" onclick="dupScript()">⧉ Nhân bản</button>
  <button class="b" onclick="delScript()">🗑 Xoá</button><button class="b pri" onclick="save()">💾 Lưu vào ESP32</button>
  <span id="dirty"></span></div>
 <div class="bar"><button class="b" onclick="exportJson()">⬇ Xuất file</button><label class="b" style="cursor:pointer">⬆ Nhập file<input type="file" accept=".json" hidden onchange="importJson(this)"></label></div>
</div>
<div class="card" style="margin-top:12px">
 <div class="bar"><button class="b go" id="bRun" onclick="run(false)">▶ Chạy</button><button class="b" id="bStep" onclick="run(true)">⏭ Chạy từng khối</button>
  <button class="b pri" id="bCont" onclick="cont()" disabled>⏯ Tiếp tục</button><span id="status" class="hint"></span></div>
 <div class="hat">▶ Kịch bản <input id="name" oninput="rename(this.value)"></div>
 <div id="stack"></div><div class="dropend" id="dropend">Thả khối vào đây</div>
</div>
<div class="card" style="margin-top:12px"><h2>Log</h2><div id="logbox"></div></div>
</div></div>
<datalist id="dl-plans"></datalist><datalist id="dl-maps"></datalist>
<script>
const CAT={robot:'🤖 Robot',map:'🗺 Bản đồ',lift:'🛗 Thang máy',ctl:'⏱ Điều khiển'};
const DEF={
 plan:{c:'robot',p:['Chạy plan',{f:'a',l:'plans',w:9}],d:{a:''}},
 charge:{c:'robot',p:['Về sạc']},
 quit:{c:'robot',p:['Dừng nhiệm vụ robot']},
 switch:{c:'map',p:['Đổi bản đồ',{f:'a',l:'maps',w:11}],d:{a:''}},
 loccab:{c:'map',p:['Định vị tại cabin']},
 locxy:{c:'map',p:['Định vị x',{f:'x',n:1,w:4},'y',{f:'y',n:1,w:4},'hướng',{f:'yaw',n:1,w:4},'°'],d:{x:0,y:0,yaw:0}},
 ping:{c:'lift',p:['Ping thang']},
 call:{c:'lift',p:['Gọi thang tới tầng',{f:'n',n:1,w:3},'→ chờ mở cửa → giữ cửa'],d:{n:1}},
 free:{c:'lift',p:['Nhả thang (thôi giữ + đóng cửa)']},
 hold:{c:'lift',p:['Giữ cửa']},release:{c:'lift',p:['Thôi giữ cửa']},
 open:{c:'lift',p:['Mở cửa']},close:{c:'lift',p:['Đóng cửa']},
 wait:{c:'ctl',p:['Chờ',{f:'n',n:1,w:3},'giây'],d:{n:5}},
 pause:{c:'ctl',p:['⏸ Dừng chờ bấm Tiếp tục']},
 log:{c:'ctl',p:['Ghi log',{f:'a',w:12}],d:{a:''}},
};
const SAMPLE={name:'12A_A10',blocks:[{t:'plan',a:'EL_WAIT'},{t:'call',n:13},{t:'plan',a:'EL_IN'},{t:'free'},{t:'call',n:1},
 {t:'switch',a:'Building A10_1'},{t:'loccab'},{t:'wait',n:5},{t:'plan',a:'EL_OUT'},{t:'free'}]};
let scripts=[],cur=0,dirty=false,since=0,runSig=null,st=null;
const q=id=>document.getElementById(id);
const esc=s=>String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const S=()=>scripts[cur];
function setDirty(v){dirty=v;q('dirty').innerHTML=v?'<span class="dirty">● chưa lưu</span>':'<span class="hint">đã lưu</span>'}
async function cmd(c){try{await fetch('/api/cmd',{method:'POST',body:c})}catch(e){}}
async function post(url,body){const r=await fetch(url,{method:'POST',body:typeof body=='string'?body:JSON.stringify(body)});
 const t=await r.text();if(!r.ok)throw new Error(t);return t}

function blockHtml(b,i){const d=DEF[b.t];if(!d)return'';
 let h=i==null?'':`<span class="no">${i+1}</span>`;
 for(const p of d.p){if(typeof p=='string'){h+=`<span>${esc(p)}</span>`;continue}
  const v=b[p.f]??'';
  h+=i==null?`<span class="badge">${p.n?'…':'…'}</span>`:
   `<input data-i="${i}" data-f="${p.f}" ${p.n?'type="number" step="any"':''} ${p.l?`list="dl-${p.l}"`:''} style="width:${p.w+1}em" value="${esc(v)}">`}
 if(i!=null)h+=`<span class="tools"><button title="Lên" data-a="up" data-i="${i}">↑</button><button title="Xuống" data-a="down" data-i="${i}">↓</button><button title="Nhân bản" data-a="dup" data-i="${i}">⧉</button><button title="Xoá" data-a="del" data-i="${i}">✕</button></span>`;
 return h}
function palette(){let h='';
 for(const c in CAT){h+=`<div class="cat"><i style="background:var(--${c})"></i>${CAT[c]}</div>`;
  for(const t in DEF)if(DEF[t].c==c)h+=`<div class="blk ${c}" draggable="true" data-new="${t}">${blockHtml({t},null)}</div>`}
 q('pal').innerHTML=h;
 q('pal').querySelectorAll('[data-new]').forEach(e=>{
  e.ondragstart=ev=>ev.dataTransfer.setData('text','new:'+e.dataset.new);
  e.onclick=()=>{insert(newBlock(e.dataset.new),S().blocks.length)}})}
function newBlock(t){return Object.assign({t},JSON.parse(JSON.stringify(DEF[t].d||{})))}
function insert(b,at){S().blocks.splice(at,0,b);setDirty(true);render()}
function selList(){q('sel').innerHTML=scripts.map((s,i)=>`<option value="${i}" ${i==cur?'selected':''}>${esc(s.name)}</option>`).join('')}
function render(){selList();q('name').value=S()?S().name:'';
 const st_=q('stack');st_.innerHTML=S().blocks.map((b,i)=>`<div class="blk ${DEF[b.t]?DEF[b.t].c:'ctl'}" draggable="true" data-i="${i}">${blockHtml(b,i)}</div>`).join('');
 st_.querySelectorAll('.blk').forEach(e=>{e.ondragstart=ev=>{if(ev.target.tagName=='INPUT'){ev.preventDefault();return}ev.dataTransfer.setData('text','move:'+e.dataset.i)}});
 st_.querySelectorAll('input').forEach(e=>e.oninput=()=>{const b=S().blocks[e.dataset.i];const p=e.dataset.f;
  b[p]=e.type=='number'?(e.value===''?'':Number(e.value)):e.value;setDirty(true);paintRun()});
 st_.querySelectorAll('button[data-a]').forEach(e=>e.onclick=()=>{const i=+e.dataset.i,B=S().blocks;
  if(e.dataset.a=='up'&&i>0)[B[i-1],B[i]]=[B[i],B[i-1]];
  if(e.dataset.a=='down'&&i<B.length-1)[B[i+1],B[i]]=[B[i],B[i+1]];
  if(e.dataset.a=='dup')B.splice(i+1,0,JSON.parse(JSON.stringify(B[i])));
  if(e.dataset.a=='del')B.splice(i,1);
  setDirty(true);render()});
 paintRun()}
// kéo thả
function dropIndex(y){const els=[...q('stack').querySelectorAll('.blk')];
 for(let i=0;i<els.length;i++){const r=els[i].getBoundingClientRect();if(y<r.top+r.height/2)return i}return els.length}
function showIns(at){q('stack').querySelectorAll('.ins').forEach(e=>e.remove());if(at==null)return;
 const els=q('stack').querySelectorAll('.blk'),d=document.createElement('div');d.className='ins';
 if(at<els.length)q('stack').insertBefore(d,els[at]);else q('stack').appendChild(d)}
function onDrop(ev,at){ev.preventDefault();showIns(null);const s=ev.dataTransfer.getData('text');if(!s)return;
 if(s.startsWith('new:'))insert(newBlock(s.slice(4)),at);
 else if(s.startsWith('move:')){const from=+s.slice(5),B=S().blocks,[b]=B.splice(from,1);B.splice(at>from?at-1:at,0,b);setDirty(true);render()}}
for(const id of['stack','dropend']){const e=q(id);
 e.ondragover=ev=>{ev.preventDefault();showIns(id=='stack'?dropIndex(ev.clientY):S().blocks.length)};
 e.ondragleave=()=>showIns(null);
 e.ondrop=ev=>onDrop(ev,id=='stack'?dropIndex(ev.clientY):S().blocks.length)}
q('palette').ondragover=ev=>ev.preventDefault();
q('palette').ondrop=ev=>{ev.preventDefault();const s=ev.dataTransfer.getData('text');
 if(s.startsWith('move:')){S().blocks.splice(+s.slice(5),1);setDirty(true);render()}};
// kịch bản
function pick(i){cur=+i;render()}
function uniq(n){let k=n,i=2;while(scripts.some(s=>s.name==k))k=n+'_'+i++;return k}
function addScript(){const n=prompt('Tên kịch bản (không dấu cách cũng được):',uniq('kich_ban'));if(!n)return;
 scripts.push({name:uniq(n.trim()),blocks:[]});cur=scripts.length-1;setDirty(true);render()}
function dupScript(){const c=JSON.parse(JSON.stringify(S()));c.name=uniq(c.name);scripts.push(c);cur=scripts.length-1;setDirty(true);render()}
function delScript(){if(!confirm('Xoá kịch bản '+S().name+'? (bấm Lưu để xoá hẳn trên ESP32)'))return;
 scripts.splice(cur,1);if(!scripts.length)scripts.push({name:'kich_ban',blocks:[]});cur=0;setDirty(true);render()}
function rename(v){S().name=v;setDirty(true);selList()}
function clean(s){return{name:s.name.trim(),blocks:s.blocks.map(b=>{const o={t:b.t};for(const k of['a','n','x','y','yaw'])if(k in b)o[k]=b[k];return o})}}
async function save(){try{await post('/api/scripts',{scripts:scripts.map(clean)});setDirty(false);alert('Đã lưu vào ESP32')}catch(e){alert('Chưa lưu: '+e.message)}}
function exportJson(){const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([JSON.stringify({scripts:scripts.map(clean)},null,1)],{type:'application/json'}));
 a.download='kich_ban_a3.json';a.click()}
function importJson(inp){const f=inp.files[0];if(!f)return;f.text().then(t=>{try{const d=JSON.parse(t);if(!Array.isArray(d.scripts))throw 0;
 for(const s of d.scripts){s.name=uniq(s.name||'nhap');scripts.push(s)}cur=scripts.length-1;setDirty(true);render()}catch(e){alert('File không đúng định dạng')}});inp.value=''}
async function loadNames(){q('namesInfo').textContent='Đang tải…';
 try{const r=await fetch('/api/robot/names');if(!r.ok)throw new Error(await r.text());const d=await r.json();
  q('dl-maps').innerHTML=d.maps.map(m=>`<option value="${esc(m.name)}">`).join('');
  const pl={};d.maps.forEach(m=>m.plans.forEach(p=>(pl[p]=pl[p]||[]).push(m.name)));
  q('dl-plans').innerHTML=Object.keys(pl).map(p=>`<option value="${esc(p)}" label="${esc(pl[p].join(', '))}">`).join('');
  q('namesInfo').textContent=`Robot đang ở bản đồ: ${d.current||'?'} – ${d.maps.length} bản đồ, ${Object.keys(pl).length} tên plan.`}
 catch(e){q('namesInfo').textContent='Không tải được: '+e.message}}
// chạy
async function run(step){const s=clean(S());if(!s.blocks.length)return alert('Kịch bản chưa có khối');
 if(!confirm(`${step?'Chạy TỪNG KHỐI':'Chạy'} kịch bản "${s.name}"? Robot có thể di chuyển và gọi thang thật.`))return;
 try{await post('/api/script/run',{name:s.name,step,blocks:s.blocks});runSig=JSON.stringify(s);poll()}catch(e){alert(e.message)}}
async function cont(){await post('/api/script/cont','');poll()}
function paintRun(){const els=q('stack').querySelectorAll('.blk');els.forEach(e=>e.classList.remove('run','done','err'));
 const ss=st&&st.script;const same=ss&&ss.ran&&runSig===JSON.stringify(clean(S()));
 q('bCont').disabled=!(ss&&ss.waiting);q('bRun').disabled=q('bStep').disabled=!!(st&&st.active);
 if(!ss||!ss.ran){q('status').textContent='';return}
 q('status').innerHTML=ss.active?(ss.waiting?'⏸ Chờ bấm Tiếp tục':'⏳ '+esc(st.step)):
  ss.failed>=0?`<span style="color:var(--red)">✘ Lỗi ở khối ${ss.failed+1} – xem log</span>`:ss.block>=ss.count?'<span style="color:var(--ok)">✔ Xong</span>':esc(st.step);
 if(!same)return;
 els.forEach((e,i)=>{if(i<ss.block||ss.block>=ss.count)e.classList.add('done');
  if(i==ss.block&&ss.active)e.classList.add('run');if(i==ss.failed&&!ss.active)e.classList.add('err')})}
async function poll(){try{st=await (await fetch('/api/state')).json();paintRun();
 const l=await (await fetch('/api/log?since='+since)).json();
 if(l.lines.length){const b=q('logbox'),end=b.scrollTop+b.clientHeight>=b.scrollHeight-20;
  b.insertAdjacentHTML('beforeend',l.lines.map(esc).join('\n')+'\n');if(b.textContent.length>80000)b.textContent=b.textContent.slice(-60000);if(end)b.scrollTop=b.scrollHeight}
 since=l.next;q('conn').textContent='● đã kết nối';q('conn').style.color='#7ee787'}
 catch(e){q('conn').textContent='● mất kết nối';q('conn').style.color='#ff7b72'}}
window.onbeforeunload=()=>dirty?'Chưa lưu':undefined;
(async()=>{palette();
 try{const d=await (await fetch('/api/scripts')).json();scripts=d.scripts||[]}catch(e){}
 if(!scripts.length){scripts=[JSON.parse(JSON.stringify(SAMPLE))];render();setDirty(true)}else{render();setDirty(false)}
 poll();setInterval(poll,1000)})();
</script></body></html>)HTML";
