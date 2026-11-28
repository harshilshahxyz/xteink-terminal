#pragma once

// The page served at "/". Self-contained: no external scripts or fonts, so it
// works on a LAN without internet (only the Ask tab needs internet).

const char INDEX_HTML[] = R"HTML(<!doctype html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#f4f1ea">
<title>X4 Pro</title>
<style>
:root{--bg:#f4f1ea;--card:#fffdf8;--ink:#1d1c1a;--mute:#7a756c;--faint:#a9a399;--line:#e4dfd4;--acc:#1d1c1a;--accInk:#fffdf8;--ok:#2f7d4f;--warn:#b7791f;--bad:#b3412e;--sel:rgba(0,0,0,.05)}
@media (prefers-color-scheme:dark){:root{--bg:#141413;--card:#1d1d1b;--ink:#eceae4;--mute:#9b968c;--faint:#6d6961;--line:#302f2c;--acc:#eceae4;--accInk:#141413;--sel:rgba(255,255,255,.05)}}
*{box-sizing:border-box}
html,body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.45 -apple-system,BlinkMacSystemFont,"Segoe UI",system-ui,sans-serif;-webkit-font-smoothing:antialiased}
button,input,textarea,select{font:inherit;color:inherit}
.wrap{max-width:780px;margin:0 auto;padding:20px 16px 48px}
header{display:flex;align-items:center;justify-content:space-between;gap:12px;margin-bottom:16px}
.brand{display:flex;align-items:center;gap:10px}
.logo{width:30px;height:22px;border:2px solid var(--ink);border-radius:5px;position:relative}
.logo::after{content:"";position:absolute;left:5px;right:5px;top:5px;height:2px;background:var(--ink);box-shadow:0 5px 0 var(--ink)}
h1{font-size:16px;font-weight:650;margin:0;letter-spacing:-.01em}
.sub{font-size:12px;color:var(--mute)}
.chip{display:flex;align-items:center;gap:10px;font-size:12.5px;color:var(--mute);background:var(--card);border:1px solid var(--line);border-radius:999px;padding:5px 11px;white-space:nowrap}
.dot{width:7px;height:7px;border-radius:50%;background:var(--faint);flex:none}
.dot.ok{background:var(--ok)}.dot.busy{background:var(--warn)}.dot.bad{background:var(--bad)}
.bat{display:inline-flex;align-items:center;gap:5px}
.bat i{display:inline-block;width:20px;height:10px;border:1.5px solid currentColor;border-radius:2px;position:relative}
.bat i::after{content:"";position:absolute;right:-4px;top:2px;width:2px;height:4px;background:currentColor;border-radius:0 1px 1px 0}
.bat b{position:absolute;left:1px;top:1px;bottom:1px;background:currentColor;border-radius:1px}
.tabs{display:grid;grid-template-columns:repeat(3,1fr);gap:4px;background:var(--line);padding:3px;border-radius:11px;margin-bottom:12px}
.tab{border:0;background:transparent;color:var(--mute);font-weight:560;padding:8px 0;border-radius:8px;cursor:pointer}
.tab.on{background:var(--card);color:var(--ink);box-shadow:0 1px 2px rgba(0,0,0,.08)}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:14px}
.hidden{display:none!important}
textarea{width:100%;background:transparent;border:0;outline:0;resize:none}
#notes{min-height:44vh;font-size:17px;line-height:1.55}
#q{min-height:80px}
.row{display:flex;align-items:center;gap:8px;flex-wrap:wrap}
.spacer{flex:1}
.btn{border:1px solid var(--line);background:var(--card);padding:6px 12px;border-radius:9px;cursor:pointer;font-size:13.5px}
.btn:hover{background:var(--sel)}
.btn.primary{background:var(--acc);color:var(--accInk);border-color:var(--acc);font-weight:600}
.btn.danger{color:var(--bad)}
.btn.armed{background:var(--bad);border-color:var(--bad);color:#fff}
.btn:disabled{opacity:.45;cursor:default}
.seg{display:inline-flex;border:1px solid var(--line);border-radius:9px;overflow:hidden;background:var(--card)}
.seg button{border:0;background:transparent;color:var(--mute);font-size:13.5px;padding:6px 11px;cursor:pointer;border-right:1px solid var(--line)}
.seg button:last-child{border-right:0}
.seg button.on{background:var(--acc);color:var(--accInk)}
.tog{display:inline-flex;align-items:center;gap:6px;font-size:13.5px;color:var(--mute);cursor:pointer;user-select:none}
.tog input{accent-color:var(--acc)}
.foot{font-size:12.5px;color:var(--mute);margin-top:8px}
/* Tasks */
.add{display:flex;gap:8px;margin-bottom:6px}
.add input{flex:1;border:1px solid var(--line);background:transparent;border-radius:10px;padding:9px 12px;outline:0}
.add input:focus{border-color:var(--mute)}
ul.tasks{list-style:none;margin:6px 0 0;padding:0}
.task{display:flex;align-items:center;gap:10px;padding:7px 4px;border-radius:9px}
.task:hover{background:var(--sel)}
.task.drag{opacity:.4}
.task .grip{cursor:grab;color:var(--faint);font-size:14px;width:12px;text-align:center;user-select:none}
.task input[type=checkbox]{width:18px;height:18px;accent-color:var(--acc);flex:none;cursor:pointer}
.task input.t{flex:1;border:0;background:transparent;outline:0;padding:2px 0;min-width:0}
.task.done input.t{color:var(--faint);text-decoration:line-through}
.task .x{border:0;background:transparent;color:var(--faint);cursor:pointer;font-size:18px;line-height:1;padding:0 4px;opacity:0}
.task:hover .x,.task:focus-within .x{opacity:1}
@media (hover:none){.task .x{opacity:1}}
.empty{color:var(--mute);text-align:center;padding:26px 0 18px;font-size:14px}
/* Ask */
#a{white-space:pre-wrap;min-height:56px;margin-top:12px;font-size:16px;border-top:1px solid var(--line);padding-top:12px}
#a:empty::before{content:"The answer appears here and on the reader.";color:var(--mute)}
kbd{font:11.5px ui-monospace,Menlo,monospace;border:1px solid currentColor;border-radius:4px;padding:0 4px;opacity:.7}
/* Panels */
details.panel{margin-top:12px;background:var(--card);border:1px solid var(--line);border-radius:14px}
details.panel>summary{cursor:pointer;list-style:none;padding:12px 14px;font-weight:600;font-size:14px;display:flex;align-items:center;gap:8px}
details.panel>summary::-webkit-details-marker{display:none}
details.panel>summary::after{content:"";margin-left:auto;width:7px;height:7px;border-right:1.5px solid var(--mute);border-bottom:1.5px solid var(--mute);transform:rotate(45deg);transition:transform .15s}
details.panel[open]>summary::after{transform:rotate(-135deg)}
.pbody{padding:0 14px 14px;display:flex;flex-direction:column;gap:12px}
.lbl{font-size:12px;color:var(--mute);margin-bottom:5px}
.kv{display:grid;grid-template-columns:auto 1fr;gap:4px 14px;font-size:13px}
.kv span:nth-child(odd){color:var(--mute)}
.field{display:flex;flex-direction:column;gap:4px}
.field input,.field select{border:1px solid var(--line);border-radius:8px;padding:7px 9px;background:transparent}
/* Off overlay */
#off{position:fixed;inset:0;background:var(--bg);display:flex;align-items:center;justify-content:center;flex-direction:column;gap:10px;text-align:center;padding:24px;z-index:9}
#off h2{margin:0;font-size:20px}
#off p{margin:0;color:var(--mute)}
@media (max-width:560px){#notes{min-height:50vh}}
</style></head><body>
<div class="wrap">

<header>
 <div class="brand"><div class="logo"></div><div><h1>X4 Pro Terminal</h1><div class="sub" id="host">x4pro.local</div></div></div>
 <div class="chip" title="Reader status">
  <span class="dot" id="dot"></span><span id="st">connecting</span>
  <span class="bat hidden" id="bat"><i><b id="batFill"></b></i><span id="batPct"></span></span>
 </div>
</header>

<nav class="tabs">
 <button class="tab on" data-tab="notes">Notes</button>
 <button class="tab" data-tab="tasks">Tasks</button>
 <button class="tab" data-tab="ask">Ask</button>
</nav>

<section id="v-notes" class="card">
 <textarea id="notes" placeholder="Start typing. It shows up on the reader and is saved there."></textarea>
 <div class="row foot"><span id="notesInfo">Saved on the reader</span><span class="spacer"></span><button class="btn" id="notesClear">Clear</button></div>
</section>

<section id="v-tasks" class="card hidden">
 <form class="add" id="addForm"><input id="newTask" maxlength="160" placeholder="Add a task and press Enter" autocomplete="off"><button class="btn primary" type="submit">Add</button></form>
 <ul class="tasks" id="tasks"></ul>
 <div class="empty hidden" id="tasksEmpty">No tasks yet. Add one above. It appears on the reader as a checklist.</div>
 <div class="row foot"><span id="tasksInfo"></span><span class="spacer"></span><button class="btn" id="clearDone">Clear completed</button></div>
</section>

<section id="v-ask" class="card hidden">
 <textarea id="q" placeholder="Ask anything. The answer goes to the reader."></textarea>
 <div class="row">
  <label class="tog"><input type="checkbox" id="ctx"> Include notes &amp; tasks</label>
  <label class="tog"><input type="checkbox" id="web"> Web search</label>
  <span class="spacer"></span>
  <button class="btn" id="keep" disabled>Save to notes</button>
  <button class="btn primary" id="go">Ask <kbd>⌘↵</kbd></button>
 </div>
 <div id="a"></div>
</section>

<details class="panel" id="pDisplay">
 <summary>Display</summary>
 <div class="pbody">
  <div><div class="lbl">Font</div><div class="seg" id="font"><button data-v="sans">Sans</button><button data-v="serif">Serif</button><button data-v="mono">Mono</button></div></div>
  <div><div class="lbl">Size</div><div class="seg" id="size"><button data-v="s">S</button><button data-v="m">M</button><button data-v="l">L</button><button data-v="xl">XL</button><button data-v="huge">Huge</button></div></div>
  <div class="row">
   <label class="tog"><input type="checkbox" id="statusBar"> Clock &amp; battery bar</label>
   <label class="tog"><input type="checkbox" id="center"> Center (sign mode)</label>
   <label class="tog"><input type="checkbox" id="invert"> Invert</label>
  </div>
 </div>
</details>

<details class="panel" id="pAsk">
 <summary>Claude settings</summary>
 <div class="pbody">
  <div class="field"><label class="lbl" for="key">Anthropic API key. It stays in this browser and is only sent to api.anthropic.com</label><input type="password" id="key" placeholder="sk-ant-..." autocomplete="off"></div>
  <div class="field"><label class="lbl" for="model">Model</label>
   <select id="model">
    <option value="claude-haiku-5-5">Claude Haiku 5.5 (fastest)</option>
    <option value="claude-sonnet-5-5">Claude Sonnet 5.5</option>
    <option value="claude-opus-5-5">Claude Opus 5.5</option>
   </select></div>
  <div class="field"><label class="lbl" for="city">Your city, for local answers like weather (optional)</label><input type="text" id="city" placeholder="Apex, NC"></div>
  <div class="foot">Web search costs about $0.01 per search on top of normal API usage.</div>
 </div>
</details>

<details class="panel" id="pDevice">
 <summary>Device</summary>
 <div class="pbody">
  <div class="kv" id="info"><span>Status</span><span>-</span></div>
  <div class="row">
   <button class="btn" id="full" title="Clears ghosting">Full refresh</button>
   <button class="btn" id="infoScreen">Show address on reader</button>
   <span class="spacer"></span>
   <button class="btn danger" id="wifi">Reset Wi-Fi</button>
   <button class="btn danger" id="off2">Turn off</button>
  </div>
  <div class="foot">Turning off leaves your tasks or notes on screen. E-ink needs no power to show them. Press the reader's power button to wake it, or hold it for 1.5 s to turn it off.</div>
 </div>
</details>

</div>

<div id="off" class="hidden">
 <div class="logo" style="width:46px;height:34px;border-width:3px"></div>
 <h2>Reader is off</h2>
 <p>Press the power button on the reader to wake it, then reload this page.</p>
 <button class="btn" onclick="location.reload()">Reload</button>
</div>

<script>
const $=s=>document.querySelector(s), $$=s=>[...document.querySelectorAll(s)];
const ls={get:k=>{try{return localStorage.getItem(k)}catch(e){return null}},set:(k,v)=>{try{localStorage.setItem(k,v)}catch(e){}}};
const st=$('#st'),dot=$('#dot');
function status(text,kind){st.textContent=text;dot.className='dot '+(kind||'')}
async function api(path,opts){
 const r=await fetch(path,opts);
 if(!r.ok)throw new Error(path+' '+r.status);
 return r;
}
const json=(path,body)=>api(path,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});

// One request in flight per channel; whatever is newest when it returns goes next.
function channel(send){
 let inflight=false,pending;
 const pump=async()=>{
  if(pending===undefined)return;
  const v=pending;pending=undefined;inflight=true;status('syncing','busy');
  try{await send(v);status('on reader','ok')}catch(e){status('reader unreachable','bad')}
  inflight=false;if(pending!==undefined)pump();
 };
 return v=>{pending=v;if(!inflight)pump()};
}
const TAIL=3800;
const pushNotes=channel(t=>api('/text',{method:'POST',headers:{'Content-Type':'text/plain'},body:t.slice(-TAIL)}));
const pushAnswer=channel(t=>api('/text?save=0',{method:'POST',headers:{'Content-Type':'text/plain'},body:t.slice(-TAIL)}));
const pushTasks=channel(list=>json('/todos',list));

// ---------- Tabs ----------
let tab=ls.get('x4tab')||'notes';
function showTab(name,tell){
 tab=name;ls.set('x4tab',name);
 $$('.tab').forEach(b=>b.classList.toggle('on',b.dataset.tab===name));
 ['notes','tasks','ask'].forEach(n=>$('#v-'+n).classList.toggle('hidden',n!==name));
 if(!tell)return;
 if(name==='notes'){pushNotes(notes.value);notes.focus()}
 if(name==='tasks'){pushTasks(tasks);$('#newTask').focus()}
 if(name==='ask'){q.focus();if(!key.value)$('#pAsk').open=true}
}
$$('.tab').forEach(b=>b.onclick=()=>showTab(b.dataset.tab,true));

// ---------- Notes ----------
const notes=$('#notes');
notes.addEventListener('input',()=>{ls.set('x4notes',notes.value);pushNotes(notes.value);notesInfo()});
function notesInfo(){const n=notes.value.trim()?notes.value.trim().split(/\s+/).length:0;$('#notesInfo').textContent=n+' word'+(n===1?'':'s')+' · saved on the reader'}
$('#notesClear').onclick=()=>{notes.value='';ls.set('x4notes','');pushNotes('');notesInfo();notes.focus()};

// ---------- Tasks ----------
let tasks=[];
const list=$('#tasks');
function saveTasks(){ls.set('x4tasks',JSON.stringify(tasks));pushTasks(tasks);renderTasks()}
function renderTasks(){
 list.innerHTML='';
 tasks.forEach((t,i)=>{
  const li=document.createElement('li');li.className='task'+(t.d?' done':'');li.draggable=true;
  li.innerHTML='<span class="grip" title="Drag to reorder">⋮⋮</span><input type="checkbox"><input class="t" maxlength="160"><button class="x" title="Delete">×</button>';
  const cb=li.children[1],tx=li.children[2];
  cb.checked=!!t.d;tx.value=t.t;
  cb.onchange=()=>{t.d=cb.checked;saveTasks()};
  tx.onchange=()=>{const v=tx.value.trim();if(v){t.t=v}else{tasks.splice(i,1)}saveTasks()};
  tx.onkeydown=e=>{if(e.key==='Enter')tx.blur()};
  li.children[3].onclick=()=>{tasks.splice(i,1);saveTasks()};
  li.ondragstart=e=>{li.classList.add('drag');e.dataTransfer.effectAllowed='move';e.dataTransfer.setData('text/plain',String(i))};
  li.ondragend=()=>li.classList.remove('drag');
  li.ondragover=e=>e.preventDefault();
  li.ondrop=e=>{e.preventDefault();const from=parseInt(e.dataTransfer.getData('text/plain'),10);if(isNaN(from)||from===i)return;const m=tasks.splice(from,1)[0];tasks.splice(i,0,m);saveTasks()};
  list.appendChild(li);
 });
 const left=tasks.filter(t=>!t.d).length;
 $('#tasksEmpty').classList.toggle('hidden',tasks.length>0);
 $('#tasksInfo').textContent=tasks.length?(left?left+' left':'All done')+' · '+tasks.length+' total':'';
 $('#clearDone').disabled=!tasks.some(t=>t.d);
}
$('#addForm').onsubmit=e=>{
 e.preventDefault();const v=$('#newTask').value.trim();
 if(!v)return;
 if(tasks.length>=40){status('40 tasks max','bad');return}
 tasks.push({t:v,d:false});$('#newTask').value='';saveTasks();
};
$('#clearDone').onclick=()=>{tasks=tasks.filter(t=>!t.d);saveTasks()};

// ---------- Display settings ----------
function paint(s){
 $$('#font button').forEach(b=>b.classList.toggle('on',b.dataset.v===s.font));
 $$('#size button').forEach(b=>b.classList.toggle('on',b.dataset.v===s.size));
 $('#center').checked=!!s.center;$('#invert').checked=!!s.invert;$('#statusBar').checked=s.statusBar!==false;
}
async function setStyle(patch){try{const r=await json('/style',patch);showStatus(await r.json())}catch(e){status('reader unreachable','bad')}}
$$('#font button').forEach(b=>b.onclick=()=>setStyle({font:b.dataset.v}));
$$('#size button').forEach(b=>b.onclick=()=>setStyle({size:b.dataset.v}));
['center','invert','statusBar'].forEach(id=>$('#'+id).onchange=e=>setStyle({[id]:e.target.checked}));

// ---------- Device ----------
function confirmBtn(btn,label,action){
 let timer;
 btn.onclick=()=>{
  if(btn.classList.contains('armed')){clearTimeout(timer);btn.classList.remove('armed');btn.textContent=label;action();return}
  btn.classList.add('armed');btn.textContent='Tap again to confirm';
  timer=setTimeout(()=>{btn.classList.remove('armed');btn.textContent=label},3500);
 };
}
$('#full').onclick=()=>api('/refresh',{method:'POST'}).catch(()=>status('reader unreachable','bad'));
$('#infoScreen').onclick=()=>json('/view',{view:'info'}).catch(()=>{});
confirmBtn($('#off2'),'Turn off',async()=>{try{await api('/power/off',{method:'POST'})}catch(e){}$('#off').classList.remove('hidden')});
confirmBtn($('#wifi'),'Reset Wi-Fi',async()=>{try{await api('/reset-wifi')}catch(e){}status('rebooting into Wi-Fi setup','busy')});

function esc(v){return String(v).replace(/&/g,'&amp;').replace(/</g,'&lt;')}
function showStatus(s){
 paint(s);
 $('#host').textContent=s.host||'x4pro.local';
 const b=s.battery||{};
 if(b.known){
  $('#bat').classList.remove('hidden');$('#batFill').style.width=Math.max(2,Math.round(b.pct*16/100))+'px';
  $('#batPct').textContent=b.pct+'%'+(b.charging?' ⚡':'');
 }
 const sig=s.rssi>-60?'strong':s.rssi>-72?'good':'weak';
 const rows=[
  ['Address','http://'+s.host+'  ·  '+s.ip],
  ['Battery',b.known?(b.pct+'%'+(b.charging?', charging':'')):'unknown'],
  ['Wi-Fi',sig+' ('+s.rssi+' dBm)'],
  ['Screen',s.controller],
  ['Clock',s.time&&s.time.valid?('set'+(s.time.rtc?', kept by the RTC while off':'')):'not set yet'],
  ['Showing',{notes:'Notes',todo:'Tasks',answer:'Claude answer',terminal:'Terminal',waiting:'Connection info'}[s.mode]||s.mode],
  ['Up for',fmtUptime(s.uptimeS)]];
 $('#info').innerHTML=rows.map(r=>'<span>'+esc(r[0])+'</span><span>'+esc(r[1])+'</span>').join('');
}
function fmtUptime(sec){sec=sec|0;const h=Math.floor(sec/3600),m=Math.floor(sec%3600/60);return h?h+'h '+m+'m':m+'m'}
async function refreshStatus(){
 try{const r=await api('/status');showStatus(await r.json());if(st.textContent==='reader unreachable'||st.textContent==='connecting')status('connected','ok')}
 catch(e){status('reader unreachable','bad')}
}
function syncTime(){
 const hc=(()=>{try{return new Intl.DateTimeFormat(undefined,{hour:'numeric'}).resolvedOptions().hourCycle}catch(e){return 'h12'}})();
 return json('/time',{epoch:Math.floor(Date.now()/1000),offset:-new Date().getTimezoneOffset(),clock24:hc==='h23'||hc==='h24'}).catch(()=>{});
}

// ---------- Ask Claude (browser-direct, user's own key) ----------
const q=$('#q'),a=$('#a'),key=$('#key'),model=$('#model'),web=$('#web'),city=$('#city');
key.value=ls.get('x4key')||'';model.value=ls.get('x4model')||'claude-haiku-5-5';
web.checked=ls.get('x4web')!=='0';city.value=ls.get('x4city')||'';
key.onchange=()=>ls.set('x4key',key.value.trim());model.onchange=()=>ls.set('x4model',model.value);
web.onchange=()=>ls.set('x4web',web.checked?'1':'0');city.onchange=()=>ls.set('x4city',city.value.trim());
const TZ=(()=>{try{return Intl.DateTimeFormat().resolvedOptions().timeZone}catch(e){return ''}})();
const SYSTEM='You are answering on a small 4.3-inch black-and-white e-ink screen. Reply in plain text only: no markdown, no headings, no bullet symbols other than "-", no emoji. Be brief and direct; aim for under 90 words unless the user asks for more.';
function systemPrompt(){
 const now=new Date().toLocaleString(undefined,{weekday:'long',year:'numeric',month:'long',day:'numeric',hour:'numeric',minute:'2-digit'});
 let s=SYSTEM+' The current date and time is '+now+(TZ?' ('+TZ+')':'')+'.';
 if(city.value.trim())s+=' The user is in '+city.value.trim()+'.';
 if(web.checked)s+=' Use web search for anything current: weather, news, prices, scores, hours. Do not mention that you searched; just answer.';
 return s;
}
function requestBody(content){
 const b={model:model.value,max_tokens:1024,stream:true,system:systemPrompt(),messages:[{role:'user',content}]};
 if(web.checked){
  const tool={type:'web_search_20250305',name:'web_search',max_uses:3},loc={type:'approximate'};
  if(TZ)loc.timezone=TZ;
  const c=city.value.trim();
  if(c){const p=c.split(',').map(x=>x.trim());loc.city=p[0];if(p[1]&&p[1].length===2)loc.region=p[1].toUpperCase()}
  if(loc.timezone||loc.city)tool.user_location=loc;
  b.tools=[tool];
 }
 return b;
}
function plain(s){return s.replace(/\*\*|__|`+/g,'').replace(/^#{1,6}\s*/gm,'').replace(/^\s*[*•]\s+/gm,'- ')}
let asking=false,answer='',question='';
async function ask(){
 const k=key.value.trim();
 if(!k){$('#pAsk').open=true;key.focus();return}
 if(asking||!q.value.trim())return;
 asking=true;answer='';question=q.value.trim();a.textContent='';$('#go').disabled=true;$('#keep').disabled=true;
 let content=question;
 if($('#ctx').checked){
  const ctx=[];
  if(notes.value.trim())ctx.push('My notes:\n'+notes.value.slice(-5000));
  if(tasks.length)ctx.push('My tasks:\n'+tasks.map(t=>(t.d?'[x] ':'[ ] ')+t.t).join('\n'));
  if(ctx.length)content=ctx.join('\n\n')+'\n\nQuestion: '+question;
 }
 const show=()=>pushAnswer('Q: '+question+'\n\n'+plain(answer));
 pushAnswer('Q: '+question+'\n\nThinking...');
 let last=0;
 try{
  const r=await fetch('https://api.anthropic.com/v1/messages',{method:'POST',headers:{
   'content-type':'application/json','x-api-key':k,'anthropic-version':'2023-06-01',
   'anthropic-dangerous-direct-browser-access':'true'},body:JSON.stringify(requestBody(content))});
  if(!r.ok){let m=r.status+'';try{m=(await r.json()).error.message}catch(e){};throw new Error(m)}
  const rd=r.body.getReader(),dec=new TextDecoder();let buf='';
  while(true){
   const {done,value}=await rd.read();if(done)break;
   buf+=dec.decode(value,{stream:true});
   let i;while((i=buf.indexOf('\n'))>=0){
    const line=buf.slice(0,i).trim();buf=buf.slice(i+1);
    if(!line.startsWith('data:'))continue;
    let ev;try{ev=JSON.parse(line.slice(5))}catch(e){continue}
    if(ev.type==='content_block_start'&&ev.content_block&&ev.content_block.type==='server_tool_use'){
     answer='';a.textContent='Searching the web...';pushAnswer('Q: '+question+'\n\nSearching the web...');
    }else if(ev.type==='content_block_delta'&&ev.delta&&ev.delta.type==='text_delta'){
     answer+=ev.delta.text;a.textContent=plain(answer);
     const now=Date.now();if(now-last>250){last=now;show()}
    }else if(ev.type==='error'){throw new Error(ev.error&&ev.error.message||'stream error')}
   }
  }
  show();$('#keep').disabled=false;
 }catch(e){a.textContent='Error: '+e.message;pushAnswer('Q: '+question+'\n\nError: '+e.message)}
 asking=false;$('#go').disabled=false;
}
$('#go').onclick=ask;
q.addEventListener('keydown',e=>{if(e.key==='Enter'&&(e.metaKey||e.ctrlKey)){e.preventDefault();ask()}});
$('#keep').onclick=()=>{notes.value=(notes.value?notes.value.replace(/\s*$/,'')+'\n\n':'')+'Q: '+question+'\n'+plain(answer)+'\n';ls.set('x4notes',notes.value);notesInfo();showTab('notes',true)};

// ---------- Start ----------
(async()=>{
 notes.value=ls.get('x4notes')||'';
 try{tasks=JSON.parse(ls.get('x4tasks')||'[]')}catch(e){tasks=[]}
 // The reader is the source of truth: load what it has saved.
 try{const t=await (await api('/text')).text();if(t||!notes.value)notes.value=t}catch(e){}
 try{const d=await (await api('/todos')).json();if(Array.isArray(d))tasks=d}catch(e){}
 notesInfo();renderTasks();
 showTab(tab,false);
 await syncTime();
 await refreshStatus();
 setInterval(refreshStatus,30000);
})();
</script></body></html>)HTML";
