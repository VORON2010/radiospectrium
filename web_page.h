// Страница, которую отдаёт само устройство. Всё рисуется в браузере из /api/state.
#pragma once

const char WEB_PAGE[] PROGMEM = R"BBHTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>BLACK BOX</title>
<style>
:root{--bg:#0b0d12;--panel:#141821;--panel2:#1c212c;--line:#262c39;--dim:#7b8496;--text:#c7ccd6;--hi:#eceef2;
--ok:#5cc480;--warn:#e25640;--amber:#e0ac46;--wifi:#48b6ce;--ble:#b270de;--sub:#e6825f;--gps:#78c8dc}
*{box-sizing:border-box}html,body{margin:0;background:var(--bg);color:var(--text);font:14px/1.4 system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
header{display:flex;align-items:center;gap:10px;padding:10px 14px;background:var(--panel);border-bottom:1px solid var(--line);position:sticky;top:0;z-index:2}
header b{color:var(--hi);letter-spacing:.08em}header .st{margin-left:auto;color:var(--dim);font-size:12px;text-align:right}
nav{display:flex;gap:2px;overflow-x:auto;background:var(--panel);border-bottom:1px solid var(--line);padding:0 8px}
nav button{background:none;border:0;color:var(--dim);padding:9px 10px;font:inherit;white-space:nowrap;border-bottom:2px solid transparent}
nav button.on{color:var(--hi);border-color:var(--ok)}
main{padding:12px;max-width:980px;margin:0 auto}
.card{background:var(--panel);border:1px solid var(--line);border-radius:6px;padding:10px;margin-bottom:10px}
.card h3{margin:0 0 8px;font-size:12px;color:var(--dim);font-weight:600;letter-spacing:.06em;text-transform:uppercase}
canvas{width:100%;display:block;background:#07090d;border-radius:4px}
table{width:100%;border-collapse:collapse;font-size:13px}th{color:var(--dim);font-weight:500;text-align:left;padding:4px 6px;cursor:pointer}
td{padding:4px 6px;border-top:1px solid var(--line);white-space:nowrap;overflow:hidden;text-overflow:ellipsis;max-width:170px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(130px,1fr));gap:8px}
.kv{background:var(--panel2);border-radius:4px;padding:8px}.kv small{color:var(--dim);display:block;font-size:11px}.kv span{color:var(--hi);font-size:18px}
.alert{display:none;background:#3a1612;color:#ffb4a6;border:1px solid #6a2a20;border-radius:6px;padding:8px 10px;margin-bottom:10px}
.tag{display:inline-block;padding:0 6px;border-radius:3px;background:var(--panel2);color:var(--dim);font-size:11px;margin-right:4px}
.tag.w{background:#3a1612;color:#ffb4a6}.tag.a{background:#33280f;color:#f0c870}
.btn{background:var(--panel2);color:var(--text);border:1px solid var(--line);border-radius:5px;padding:9px 14px;font:inherit;cursor:pointer}
.btn:active{background:var(--line)}.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
.pad{display:grid;grid-template-columns:repeat(3,72px);gap:8px;justify-content:center;margin:10px 0}
.pad .btn{height:56px}label{display:block;margin:8px 0 3px;color:var(--dim);font-size:12px}
input,select{width:100%;background:var(--panel2);color:var(--text);border:1px solid var(--line);border-radius:4px;padding:8px;font:inherit}
.muted{color:var(--dim);font-size:12px}.sec{display:none}.sec.on{display:block}
.ev{display:flex;gap:8px;padding:3px 0;border-top:1px solid var(--line);font-size:13px}.ev i{font-style:normal;width:44px;color:var(--dim)}
</style></head><body>
)BBHTML" R"BBHTML(<header><b>BLACK BOX</b><span id="nm" class="muted"></span><div class="st" id="st">connecting…</div></header>
<nav id="nav"></nav>
<main>
<div class="alert" id="al"></div>

<section class="sec" id="s-live">
 <div class="card"><h3>2400–2525 MHz</h3><canvas id="cs" height="180"></canvas><canvas id="cw" height="140" style="margin-top:6px"></canvas>
  <div class="muted" style="margin-top:6px">fill — now, line — peak, dots — long average. Wi-Fi 1/6/11 and BLE 37/38/39 marked below.</div></div>
 <div class="card"><h3>What is on the air</h3><div id="sigs" class="muted">—</div></div>
 <div class="card"><h3>Channels</h3><div class="grid" id="ch"></div></div>
</section>

<section class="sec" id="s-wifi">
 <div class="card"><h3>Summary</h3><div class="grid" id="wsum"></div></div>
 <div class="card"><h3>Networks</h3><table><thead><tr><th data-k="s">SSID</th><th data-k="ch">CH</th><th data-k="r">dBm</th><th data-k="sec">SEC</th><th data-k="v">Vendor</th><th data-k="b">BSSID</th></tr></thead><tbody id="wt"></tbody></table></div>
</section>

<section class="sec" id="s-ble">
 <div class="card"><h3>Summary</h3><div class="grid" id="bsum"></div></div>
 <div class="card"><h3>Devices</h3><table><thead><tr><th data-k="n">Name</th><th data-k="v">Vendor</th><th data-k="k">Type</th><th data-k="r">dBm</th><th data-k="d">~m</th><th data-k="for">Seen for</th></tr></thead><tbody id="bt"></tbody></table></div>
</section>

<section class="sec" id="s-pkt">
 <div class="card"><h3>802.11 frames</h3><div class="row"><button class="btn" onclick="go(3)">Start on device</button><span class="muted" id="pst"></span></div>
  <canvas id="cp" height="170" style="margin-top:8px"></canvas><canvas id="ch2" height="90" style="margin-top:6px"></canvas></div>
 <div class="card"><div class="grid" id="psum"></div></div>
</section>

<section class="sec" id="s-sub">
 <div class="card"><h3 id="subh">Sub-GHz</h3><canvas id="cu" height="160"></canvas>
  <div class="row" style="margin-top:8px"><button class="btn" onclick="cmd('ok')">Listen / sweep</button><button class="btn" onclick="cmd('up')">Band</button><span class="muted" id="subst"></span></div></div>
 <div class="card"><h3>Captured bursts</h3><div id="bursts" class="muted">nothing yet</div></div>
</section>

<section class="sec" id="s-gps">
 <div class="card"><h3>Position</h3><div class="grid" id="gsum"></div><p id="glink" class="muted"></p></div>
</section>

<section class="sec" id="s-log">
 <div class="card"><h3>Journal</h3><div class="grid" id="lsum"></div>
  <div class="row" style="margin-top:10px"><a class="btn" href="/api/log">Download .jsonl</a><a class="btn" href="/api/wigle.csv">WiGLE CSV</a>
  <button class="btn" onclick="cmd('upload')">Send now</button><button class="btn" onclick="clearLog()">Clear</button></div></div>
 <div class="card"><h3>Latest</h3><div id="rows"></div></div>
</section>

<section class="sec" id="s-rc">
 <div class="card"><h3>Remote</h3>
  <div class="pad"><span></span><button class="btn" onclick="cmd('up')">▲</button><span></span>
  <button class="btn" onclick="cmd('prev')">◀</button><button class="btn" onclick="cmd('ok')">OK</button><button class="btn" onclick="cmd('next')">▶</button>
  <button class="btn" onclick="cmd('back')">Back</button><button class="btn" onclick="cmd('down')">▼</button><button class="btn" onclick="cmd('pause')">Pause</button></div>
  <div class="row" id="pg"></div>
  <div class="row" style="margin-top:10px"><button class="btn" onclick="cmd('reset')">Reset stats</button></div></div>
</section>

)BBHTML" R"BBHTML(<section class="sec" id="s-set">
 <div class="card"><h3>Device</h3><form id="f">
  <label>Name</label><input name="name">
  <label>Control</label><select name="control"><option value="0">Board button</option><option value="1">4 buttons</option><option value="2">Joystick</option><option value="3">Web page</option></select>
  <label>Theme</label><select name="theme" id="th"></select>
  <label>Modules</label>
  <div class="row"><select name="nrf" style="flex:1"><option value="1">nRF24 on</option><option value="0">nRF24 off</option></select>
  <select name="cc" style="flex:1"><option value="1">CC1101 on</option><option value="0">CC1101 off</option></select>
  <select name="gps" style="flex:1"><option value="1">GPS on</option><option value="0">GPS off</option></select></div>
  <label>Pet</label><select name="pet"><option value="1">On: grows from what the scanner hears</option><option value="0">Off</option></select>
  <label>Sub-GHz band</label><select name="band"><option value="0">315 MHz</option><option value="1">433 MHz</option><option value="2">868 MHz</option><option value="3">915 MHz</option></select>
  <label>Screen</label><div class="row"><select name="display" style="flex:1"><option value="1">Screen on</option><option value="0">No screen</option></select>
  <select name="flip" style="flex:1"><option value="0">Normal</option><option value="1">Rotated 180°</option></select></div>
  <label>Network</label><select name="web"><option value="0">Off</option><option value="1">Own hotspot</option><option value="2">Home Wi-Fi (falls back to hotspot)</option></select>
  <label>Home Wi-Fi name</label><input name="ssid"><label>Home Wi-Fi password</label><input name="pass" type="password" placeholder="unchanged">
  <label>Hotspot password (8+ chars)</label><input name="appass" type="password" placeholder="unchanged">
  <label>Journal</label><div class="row"><select name="logging" style="flex:1"><option value="1">Write journal</option><option value="0">Do not write</option></select>
  <select name="spec" style="flex:1"><option value="0">No spectrum snapshots</option><option value="1">Spectrum every minute</option></select></div>
  <label>Server (needs Home Wi-Fi)</label><input name="server" placeholder="http://192.168.1.10:8080">
  <label>Server token</label><input name="token" type="password" placeholder="unchanged">
  <label>Send journal to server</label><select name="upload"><option value="0">No</option><option value="1">Yes</option></select>
  <div class="row" style="margin-top:12px"><button class="btn" type="submit">Save</button><button class="btn" type="button" onclick="post('/api/reboot')">Reboot</button><span id="fs" class="muted"></span></div>
 </form></div>
</section>
</main>
)BBHTML" R"BBHTML(<script>
const $=id=>document.getElementById(id);
const TABS=[['live','Spectrum'],['wifi','Wi-Fi'],['ble','BLE'],['pkt','Packets'],['sub','Sub-GHz'],['gps','GPS'],['log','Journal'],['rc','Remote'],['set','Settings']];
const PAGES=['Menu','Spectrum','Hunt','Wi-Fi','Packets','Bluetooth','Sub-GHz','GPS','Stats','Pet','Games','Log','Setup'];
let tab=localStorage.bbTab||'live',S=null,wf=[],sortW='r',sortB='r';
function nav(){$('nav').innerHTML=TABS.filter(t=>avail(t[0])).map(t=>`<button class="${t[0]==tab?'on':''}" onclick="show('${t[0]}')">${t[1]}</button>`).join('');
 document.querySelectorAll('.sec').forEach(s=>s.classList.toggle('on',s.id=='s-'+tab));}
function avail(t){if(!S||!S.mods)return true;const m=S.mods;return !((t=='live'&&!m.nrf&&!S.nrf)||(t=='ble'&&!m.ble)||(t=='pkt'&&!m.pkt)||(t=='sub'&&!m.cc)||(t=='gps'&&!m.gps)||(t=='wifi'&&!m.wifi));}
function show(t){tab=t;try{localStorage.bbTab=t}catch(e){}nav();if(t=='set')loadSet();draw();}
function hex(s){const a=new Uint8Array(s.length/2);for(let i=0;i<a.length;i++)a[i]=parseInt(s.substr(i*2,2),16);return a}
function esc(s){return String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]))}
function fit(c){const r=c.getBoundingClientRect(),d=devicePixelRatio||1;if(c.width!=Math.round(r.width*d)){c.width=Math.round(r.width*d);c.height=Math.round(c.getAttribute('height')*d);c.style.height=c.getAttribute('height')+'px'}return [c.getContext('2d'),c.width,c.height,d]}
function heat(v){const st=[[0,4,6,16],[.12,16,22,84],[.3,22,92,156],[.48,30,168,150],[.64,120,200,76],[.78,230,194,56],[.9,236,124,40],[1,222,48,42]];
 let k=0;while(k<6&&v>st[k+1][0])k++;const a=st[k],b=st[k+1],f=Math.min(1,Math.max(0,(v-a[0])/(b[0]-a[0])));return [a[1]+(b[1]-a[1])*f,a[2]+(b[2]-a[2])*f,a[3]+(b[3]-a[3])*f]}
function cmd(c,p){fetch('/api/cmd?c='+c+(p!=null?'&p='+p:'')).then(()=>setTimeout(poll,150))}
function go(p){cmd('page',p)}
function post(u){fetch(u,{method:'POST'})}
function clearLog(){if(confirm('Delete the journal on the device?'))post('/api/clearlog')}
function kv(k,v){return `<div class="kv"><small>${k}</small><span>${v}</span></div>`}
function ago(s){return s<60?s+'s':s<3600?Math.floor(s/60)+'m':Math.floor(s/3600)+'h'}

function drawSpec(){if(!S||!S.spec)return;const [g,W,H,d]=fit($('cs'));const L=hex(S.spec),P=hex(S.peak),A=hex(S.avg),n=L.length,x0=30*d,w=(W-x0-4*d)/n,h=H-26*d;
 g.fillStyle='#07090d';g.fillRect(0,0,W,H);g.font=10*d+'px system-ui';g.fillStyle='#262c39';
 for(let i=0;i<=4;i++){const y=4*d+h*i/4;g.fillRect(x0,y,W-x0,1)}
 for(const c of [1,6,11]){const m=12+(c-1)*5;g.fillStyle='rgba(72,182,206,.08)';g.fillRect(x0+(m-10)*w,4*d,20*w,h)}
 for(let i=0;i<n;i++){const v=L[i]/255,y=4*d+h*(1-v);const c=heat(.27+v*.73);g.fillStyle=`rgb(${c})`;g.fillRect(x0+i*w,y,Math.max(1,w-.5),h*v+.5)}
 g.strokeStyle='#d6dae2';g.lineWidth=d;g.beginPath();for(let i=0;i<n;i++){const y=4*d+h*(1-P[i]/255);i?g.lineTo(x0+i*w+w/2,y):g.moveTo(x0+w/2,y)}g.stroke();
 g.fillStyle='#4c9ce8';for(let i=0;i<n;i+=2)g.fillRect(x0+i*w,4*d+h*(1-A[i]/255),w,d);
 g.fillStyle='#7b8496';g.textAlign='right';g.fillText('100%',x0-4*d,12*d);g.fillText('0',x0-4*d,4*d+h);g.textAlign='center';
 for(let m=0;m<=120;m+=20)g.fillText(2400+m,x0+m*w,H-4*d);
 g.fillStyle='#b270de';for(const a of [2,26,80])g.fillRect(x0+a*w,4*d+h+1,w,4*d);
 if(S.sigs)for(const s of S.sigs.slice(0,5)){const cx=x0+(s.lo+s.hi)/2*w,y=4*d+h*(1-Math.max(...Array.from(L.slice(s.lo,s.hi+1)))/255)-6*d;g.fillStyle='#eceef2';g.fillText(s.name,cx,Math.max(14*d,y))}
 // водопад
 wf.unshift(L);if(wf.length>140)wf.pop();const [q,W2,H2]=fit($('cw'));const im=q.createImageData(n,wf.length);
 for(let r=0;r<wf.length;r++)for(let i=0;i<n;i++){const c=heat(Math.sqrt(wf[r][i]/255)),o=(r*n+i)*4;im.data[o]=c[0];im.data[o+1]=c[1];im.data[o+2]=c[2];im.data[o+3]=255}
 const tmp=document.createElement('canvas');tmp.width=n;tmp.height=wf.length;tmp.getContext('2d').putImageData(im,0,0);q.imageSmoothingEnabled=false;q.fillStyle='#07090d';q.fillRect(0,0,W2,H2);q.drawImage(tmp,x0,0,W2-x0-4*d,wf.length*H2/140)}

)BBHTML" R"BBHTML(function drawSub(){const u=S&&S.sub;if(!u||!u.on)return;$('subh').textContent=`Sub-GHz ${u.band} MHz`;$('subst').textContent=u.listen?`listening ${u.f.toFixed(3)} MHz, ${u.rssi} dBm`:'sweeping';
 const [g,W,H,d]=fit($('cu'));const L=hex(u.lvl),n=L.length,x0=34*d,h=H-22*d,w=(W-x0-4*d)/(n-1);g.fillStyle='#07090d';g.fillRect(0,0,W,H);
 g.fillStyle='#262c39';for(let db=-110;db<=-30;db+=20){const y=h*(1-(db+120)/90);g.fillRect(x0,y,W-x0,1);g.fillStyle='#7b8496';g.font=10*d+'px system-ui';g.textAlign='right';g.fillText(db,x0-4*d,y+4*d);g.fillStyle='#262c39'}
 g.strokeStyle='#e6825f';g.lineWidth=1.5*d;g.beginPath();for(let i=0;i<n;i++){const v=(L[i]-130+120)/90,y=h*(1-v);i?g.lineTo(x0+i*w,y):g.moveTo(x0,y)}g.stroke();
 g.fillStyle='#7b8496';g.textAlign='center';for(let k=0;k<=4;k++){const f=u.from+(u.to-u.from)*k/4;g.fillText(f.toFixed(1),x0+(W-x0-4*d)*k/4,H-5*d)}
 if(u.bursts){$('bursts').innerHTML=u.bursts.length?u.bursts.map((b,i)=>`<div style="margin-bottom:8px"><div><b style="color:var(--hi)">${b.f.toFixed(3)} MHz</b> ${b.r} dBm · ${b.ms} ms · ${b.n} pulses · <span class="tag a">${esc(b.g)}</span> <span class="muted">${ago(b.age)} ago</span></div><canvas id="bw${i}" height="34"></canvas></div>`).join(''):'nothing yet';
  u.bursts.forEach((b,i)=>wave($('bw'+i),b.p))}}
function wave(c,p){const [g,W,H,d]=fit(c);g.fillStyle='#07090d';g.fillRect(0,0,W,H);const tot=p.reduce((a,b)=>a+Math.min(b,20000),0)||1;let x=2*d,lv=1;g.strokeStyle='#e6825f';g.lineWidth=d;g.beginPath();g.moveTo(x,H-6*d);
 for(const t of p){const w=(W-4*d)*Math.min(t,20000)/tot,y=lv?6*d:H-6*d;g.lineTo(x,y);g.lineTo(x+w,y);x+=w;lv^=1}g.stroke()}

function drawPkt(){const p=S&&S.pkt;if(!p)return;$('pst').textContent=p.on?(p.lock?'locked on ch '+p.ch:'hopping, now ch '+p.ch):'open the Packets page on the device to start';
 const [g,W,H,d]=fit($('cp'));g.fillStyle='#07090d';g.fillRect(0,0,W,H);const cols=['#5c8fd8','#7bb0e8','#5cc4b0','#5cc480','#e25640','#7b8496'];
 let mx=1;p.perch.forEach(c=>mx=Math.max(mx,c.reduce((a,b)=>a+b,0)));const bw=(W-30*d)/13,h=H-20*d;
 p.perch.forEach((c,i)=>{let y=h;c.forEach((v,k)=>{const hh=h*v/mx;g.fillStyle=cols[k];g.fillRect(24*d+i*bw+2*d,y-hh,bw-4*d,hh);y-=hh});g.fillStyle='#7b8496';g.font=10*d+'px system-ui';g.textAlign='center';g.fillText(i+1,24*d+i*bw+bw/2,H-5*d)});
 const [q,W2,H2]=fit($('ch2'));q.fillStyle='#07090d';q.fillRect(0,0,W2,H2);const hc=['#7bb0e8','#5cc480','#e25640'];let m2=1;p.hist.forEach(a=>a.forEach(v=>m2=Math.max(m2,v)));
 p.hist.forEach((a,s)=>{q.strokeStyle=hc[s];q.lineWidth=1.5*d;q.beginPath();a.forEach((v,i)=>{const x=i*W2/59,y=H2-4*d-(H2-8*d)*v/m2;i?q.lineTo(x,y):q.moveTo(x,y)});q.stroke()});
 const n=['beacon','probe','resp','data','deauth','other'];$('psum').innerHTML=n.map((k,i)=>kv(k,p.tot[i])).join('')+kv('transmitters',p.tx)+kv('phones probing',p.probers)}

)BBHTML" R"BBHTML(function drawWifi(){if(!S||!S.wifi)return;const s=S.wsum;$('wsum').innerHTML=kv('networks',S.wifi.length)+kv('seen total',s.ever)+kv('open',s.open)+kv('WEP/WPA',s.weak)+kv('hidden',s.hidden)+kv('WPA3',s.wpa3)+kv('twin names',s.twins);
 const a=S.wifi.slice().sort((x,y)=>typeof x[sortW]=='string'?String(x[sortW]).localeCompare(y[sortW]):(sortW=='r'?y.r-x.r:x[sortW]-y[sortW]));
 $('wt').innerHTML=a.map(n=>`<tr><td>${n.s?esc(n.s):'<span class=muted>hidden</span>'}${n.tw?' <span class="tag w">twin</span>':''}</td><td>${n.ch}</td><td>${n.r}</td><td>${n.sec=='OPEN'||n.sec=='WEP'?'<span class="tag w">'+n.sec+'</span>':n.sec}</td><td>${esc(n.v)}</td><td class=muted>${n.b}</td></tr>`).join('')}

function drawBle(){if(!S||!S.ble)return;const s=S.bsum;$('bsum').innerHTML=kv('nearby',s.now)+kv('seen total',s.ever)+kv('trackers',s.trackers)+kv('new per s',s.newRate);
 const a=S.ble.map(b=>Object.assign({d:Math.pow(10,(-59-b.r)/25)},b)).sort((x,y)=>typeof x[sortB]=='string'?String(x[sortB]).localeCompare(y[sortB]):(sortB=='r'?y.r-x.r:x[sortB]-y[sortB]));
 $('bt').innerHTML=a.map(b=>`<tr><td>${b.n?esc(b.n):'<span class=muted>'+b.a+'</span>'}</td><td>${esc(b.v)}</td><td>${['FindMy','AirTag','SmartTag','Tile'].includes(b.k)?'<span class="tag a">'+b.k+'</span>':b.k}</td><td>${b.r}</td><td>${b.d.toFixed(1)}</td><td>${ago(b.for)}</td></tr>`).join('')}

function drawGps(){const g=S&&S.gps;if(!g)return;$('gsum').innerHTML=kv('fix',g.fix?'yes':'no')+kv('satellites',g.sats+' / '+g.view)+kv('latitude',g.lat.toFixed(6))+kv('longitude',g.lon.toFixed(6))+kv('altitude',g.alt.toFixed(0)+' m')+kv('speed',g.kmh.toFixed(1)+' km/h')+kv('HDOP',g.hdop)+kv('UTC',g.utc?new Date(g.utc*1000).toISOString().substr(11,8):'—');
 $('glink').innerHTML=g.fix?`<a style="color:var(--gps)" href="https://www.openstreetmap.org/?mlat=${g.lat}&mlon=${g.lon}#map=17/${g.lat}/${g.lon}" target="_blank">Open on the map</a>`:(g.seen?'waiting for fix…':'no data from GPS: check TX→RX wire and baud')}

function drawLog(){const l=S&&S.log;if(!l)return;$('lsum').innerHTML=kv('records this run',l.total)+kv('file',(l.size/1024).toFixed(1)+' KB')+kv('sent',(l.sent/1024).toFixed(1)+' KB')+kv('server',l.up==200?'ok':l.up?'error '+l.up:'—');
 $('rows').innerHTML=l.rows.map(r=>`<div class="ev"><i>${ago(r.age)}</i><span class="tag ${r.k=='alert'?'w':''}">${r.k}</span><span>${esc(r.t)}</span></div>`).join('')}

function drawLive(){if(!S)return;if(S.sigs)$('sigs').innerHTML=S.sigs.length?S.sigs.map(s=>`<span class="tag ${s.t=='carrier'||s.t=='wide'||s.t=='oven'?'w':s.t=='hop'?'a':''}">${esc(s.name)}</span>`).join(' '):'quiet';
 if(S.stats){const t=S.stats;$('ch').innerHTML=kv('best Wi-Fi',`ch ${t.best}`)+kv('cleanest',t.clean+' MHz')+kv('best Zigbee',`ch ${t.zigbee}`)+kv('load 1/6/11',t.score.map(v=>Math.round(v*100)).join(' / ')+'%')+kv('hopping',S.hop+'/s')}}

)BBHTML" R"BBHTML(function draw(){if(!S)return;if(tab=='live'){drawSpec();drawLive()}else if(tab=='sub')drawSub();else if(tab=='pkt')drawPkt();else if(tab=='wifi')drawWifi();else if(tab=='ble')drawBle();else if(tab=='gps')drawGps();else if(tab=='log')drawLog()}

let busy=false,lastFull=0;
async function poll(){if(busy)return;busy=true;try{const full=Date.now()-lastFull>2000||!S||!S.mods;const r=await fetch('/api/state'+(full?'':'?lite=1'));const j=await r.json();
 if(full){S=j;lastFull=Date.now();nav();pages()}else if(S)Object.assign(S,j);
 $('nm').textContent=S.name+' · '+S.board;$('st').textContent=`${PAGES[S.page]||''} · ${S.fps} fps${S.paused?' · paused':''} · up ${ago(S.up)}`;
 const al=$('al');if(S.alert){al.style.display='block';al.textContent=S.alert}else al.style.display='none';draw()}catch(e){$('st').textContent='no connection'}busy=false}
function pages(){$('pg').innerHTML=(S.pages||[]).map(p=>`<button class="btn" onclick="go(${p})">${PAGES[p]}</button>`).join('')}
async function loadSet(){const j=await (await fetch('/api/settings')).json();const f=$('f');$('th').innerHTML=j.themes.map((t,i)=>`<option value="${i}">${t}</option>`).join('');
 for(const k of ['name','control','theme','nrf','cc','gps','pet','band','display','flip','web','ssid','logging','spec','server','upload'])if(f[k])f[k].value=j[k];}
$('f').onsubmit=async e=>{e.preventDefault();const r=await fetch('/api/settings',{method:'POST',body:new URLSearchParams(new FormData($('f')))});const j=await r.json();$('fs').textContent=j.reboot?'saved, reboot to apply':'saved'};
document.querySelectorAll('th[data-k]').forEach(th=>th.onclick=()=>{const k=th.dataset.k;if(th.closest('#s-wifi'))sortW=k;else sortB=k;draw()});
nav();poll();setInterval(()=>{if(!document.hidden)poll()},400);
</script></body></html>)BBHTML";
