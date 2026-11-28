#pragma once

// The page served at "/". Self-contained: no external scripts or fonts, so it
// works on a LAN without internet (only the Ask tab needs internet).

const char INDEX_HTML[] = R"HTML(<!doctype html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#ffffff">
<title>X4 Pro Terminal</title>
<style>
:root{
 --bg:#fff;--ink:#141414;--mute:#6e6e6e;--faint:#a3a3a3;--line:#e3e3e3;--strong:#c9c9c9;
 --ok:#2e9e4f;--warn:#c48a1a;--bad:#c2412d;--hover:rgba(0,0,0,.035);
 --sans:-apple-system,BlinkMacSystemFont,"Inter","Segoe UI",system-ui,sans-serif;
 --serif:"Iowan Old Style","Charter","Georgia","Times New Roman",serif;
 --mono:ui-monospace,"SF Mono",Menlo,Consolas,monospace;
 --check:url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'%3E%3Cpath d='M3.5 8.5l3 3 6-7' fill='none' stroke='%23fff' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/%3E%3C/svg%3E");
}
@media (prefers-color-scheme:dark){:root{
 --bg:#121212;--ink:#ececec;--mute:#9a9a9a;--faint:#676767;--line:#2a2a2a;--strong:#3d3d3d;--hover:rgba(255,255,255,.04);
 --check:url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'%3E%3Cpath d='M3.5 8.5l3 3 6-7' fill='none' stroke='%23121212' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/%3E%3C/svg%3E");
}}
*{box-sizing:border-box}
html,body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.5 var(--sans);-webkit-font-smoothing:antialiased}
button,input,textarea,select{font:inherit;color:inherit}
button{cursor:pointer}
.hidden{display:none!important}
.wrap{max-width:1120px;margin:0 auto;padding:22px 32px 48px}

/* Header */
header{display:flex;align-items:center;gap:16px;height:44px}
.mark{width:30px;height:22px;flex:none;color:var(--ink)}
h1{font-size:19px;font-weight:650;letter-spacing:-.015em;margin:0;white-space:nowrap}
.host{font:14px var(--mono);color:var(--mute);margin-left:6px}
.status{margin-left:auto;display:flex;align-items:center;gap:14px;color:var(--mute);font-size:14px;white-space:nowrap}
.dot{width:8px;height:8px;border-radius:50%;background:var(--faint)}
.dot.ok{background:var(--ok)}.dot.busy{background:var(--warn)}.dot.bad{background:var(--bad)}
.conn{display:flex;align-items:center;gap:8px}
.sep{width:1px;height:18px;background:var(--strong)}
.bat{display:flex;align-items:center;gap:8px}
.bat svg{width:26px;height:14px}

/* Tabs */
nav{display:flex;gap:34px;border-bottom:1px solid var(--strong);margin-top:22px}
.tab{background:none;border:0;padding:10px 2px 12px;font-size:17px;color:var(--mute);position:relative}
.tab.on{color:var(--ink);font-weight:600}
.tab.on::after{content:"";position:absolute;left:0;right:0;bottom:-1px;height:3px;background:var(--ink)}
.tab:hover{color:var(--ink)}

/* Layout */
.main{display:grid;grid-template-columns:minmax(0,1fr) 360px;align-items:start}
.pane{padding:22px 32px 0 0;min-height:68vh;display:flex;flex-direction:column}
aside{border-left:1px solid var(--line);padding:6px 0 0 32px;min-height:68vh}
@media (max-width:880px){
 .wrap{padding:16px 18px 40px}
 .main{grid-template-columns:1fr}
 .pane{padding-right:0;min-height:56vh}
 aside{border-left:0;border-top:1px solid var(--line);padding:6px 0 0;min-height:0;margin-top:20px}
 .host{display:none}
 h1{font-size:17px}
 #st{display:none}
 .pane{min-height:44vh}
}

/* Writing surfaces */
.editor{flex:1;width:100%;border:0;outline:0;resize:none;background:transparent;font:20px/1.6 var(--serif);padding:2px 0;min-height:52vh}
.editor::placeholder{color:var(--faint)}
.editor.f-sans{font-family:var(--sans);font-size:18px}
.editor.f-mono{font-family:var(--mono);font-size:16px}
.foot{display:flex;align-items:center;gap:14px;border-top:1px solid var(--line);padding:14px 0 0;margin-top:16px;color:var(--mute);font:15px var(--serif)}
.foot .vr{width:1px;height:16px;background:var(--strong)}
.foot .grow{flex:1}
.link{background:none;border:0;padding:0;color:var(--mute);font:inherit}
.link:hover{color:var(--ink)}
.link:disabled{opacity:.4;cursor:default}

/* Tasks */
.add{display:flex;align-items:center;gap:12px;border-bottom:1px solid var(--line);padding-bottom:10px}
.add input{flex:1;border:0;outline:0;background:transparent;font:20px var(--serif);padding:4px 0}
.add input::placeholder{color:var(--faint)}
ul.tasks{list-style:none;margin:0;padding:0}
.task{display:flex;align-items:center;gap:14px;padding:11px 0;border-bottom:1px solid var(--line)}
.task.drag{opacity:.35}
.task .grip{width:10px;color:var(--faint);cursor:grab;opacity:0;font-size:13px;letter-spacing:-2px;user-select:none}
.task:hover .grip{opacity:1}
.task .t{flex:1;min-width:0;border:0;outline:0;background:transparent;font:18px var(--serif);padding:0}
.task.done .t{color:var(--faint);text-decoration:line-through;text-decoration-thickness:1px}
.task .x{background:none;border:0;color:var(--faint);font-size:20px;line-height:1;padding:0 2px;opacity:0}
.task:hover .x,.task:focus-within .x{opacity:1}
.task .x:hover{color:var(--bad)}
@media (hover:none){.task .x,.task .grip{opacity:1}}
.empty{color:var(--faint);font:18px var(--serif);padding:22px 0}

/* Ask */
.ask-q{min-height:96px;flex:none;border-bottom:1px solid var(--line);padding-bottom:12px}
.ask-row{display:flex;align-items:center;gap:22px;flex-wrap:wrap;padding:14px 0}
.ask-row .grow{flex:1}
.answer{font:19px/1.6 var(--serif);white-space:pre-wrap;padding-top:6px;flex:1}
.answer:empty::before{content:"The answer appears here and on the reader.";color:var(--faint)}
kbd{font:12px var(--mono);color:inherit;opacity:.65;margin-left:6px}

/* Controls */
.btn{border:1px solid var(--strong);background:transparent;border-radius:6px;padding:7px 14px;font-size:14px}
.btn:hover{background:var(--hover)}
.btn.solid{background:var(--ink);border-color:var(--ink);color:var(--bg);font-weight:600}
.btn.solid:hover{opacity:.88}
.btn.danger{color:var(--bad);border-color:var(--line)}
.btn.armed{background:var(--bad);border-color:var(--bad);color:#fff}
.btn:disabled{opacity:.4;cursor:default}
.seg{display:inline-flex;border:1px solid var(--strong);border-radius:6px;overflow:hidden}
.seg button{background:transparent;border:0;border-left:1px solid var(--strong);padding:8px 18px;font-size:16px;color:var(--ink)}
.seg button:first-child{border-left:0}
.seg button:hover{background:var(--hover)}
.seg button.on{background:var(--ink);color:var(--bg)}
.check{display:flex;align-items:center;gap:14px;font-size:16px;cursor:pointer;user-select:none}
input[type=checkbox]{appearance:none;-webkit-appearance:none;width:22px;height:22px;margin:0;border:1.5px solid var(--ink);border-radius:3px;flex:none;cursor:pointer;background:transparent center/16px no-repeat}
input[type=checkbox]:checked{background-color:var(--ink);background-image:var(--check)}
.task input[type=checkbox]{width:20px;height:20px}
.ask-row .check{font-size:14.5px;color:var(--mute);gap:10px}
.ask-row input[type=checkbox]{width:18px;height:18px;background-size:13px;border-color:var(--mute)}

/* Sidebar sections */
details{border-bottom:1px solid var(--line)}
summary{list-style:none;display:flex;align-items:center;justify-content:space-between;padding:20px 0;font-size:19px;font-weight:600;cursor:pointer}
summary::-webkit-details-marker{display:none}
summary svg{width:16px;height:16px;transition:transform .15s;color:var(--ink)}
details[open] summary svg{transform:rotate(180deg)}
.sec{display:flex;flex-direction:column;gap:18px;padding:0 0 24px}
.lbl{font-size:15px;color:var(--mute);margin-bottom:8px}
.field input,.field select{width:100%;border:1px solid var(--strong);border-radius:6px;padding:9px 11px;background:transparent;font-size:14.5px}
.field .lbl{font-size:13.5px;margin-bottom:6px}
.note{font-size:13px;color:var(--mute);line-height:1.5}
.kv{display:grid;grid-template-columns:auto 1fr;gap:6px 18px;font-size:14px}
.kv span:nth-child(odd){color:var(--mute)}
.kv span:nth-child(even){overflow-wrap:anywhere}
.btns{display:flex;flex-wrap:wrap;gap:8px}

/* Off overlay */
#off{position:fixed;inset:0;background:var(--bg);display:flex;flex-direction:column;align-items:center;justify-content:center;gap:12px;text-align:center;padding:24px;z-index:9}
#off h2{margin:0;font:28px var(--serif)}
#off p{margin:0;color:var(--mute)}
</style></head><body>
<div class="wrap">

<header>
 <svg class="mark" viewBox="0 0 30 22" fill="none" stroke="currentColor" stroke-width="2"><rect x="1" y="1" width="28" height="20" rx="4"/><path d="M8 8h14M8 12h14M8 16h9" stroke-linecap="round"/></svg>
 <h1>X4 Pro Terminal</h1>
 <span class="host" id="host">x4pro.local</span>
 <div class="status">
  <span class="conn"><span class="dot" id="dot"></span><span id="st">Connecting</span></span>
  <span class="sep hidden" id="batSep"></span>
  <span class="bat hidden" id="bat">
   <svg viewBox="0 0 26 14" fill="none" stroke="currentColor"><rect x="0.75" y="0.75" width="22" height="12.5" rx="2.5" stroke-width="1.5"/><rect x="23.5" y="4.5" width="2" height="5" rx="1" fill="currentColor" stroke="none"/><rect id="batFill" x="3" y="3" width="0" height="8" rx="1" fill="currentColor" stroke="none"/><path id="batBolt" class="hidden" d="M12.8 2.5L8.6 7.6h3.2l-1.2 3.9 4.4-5.4h-3.3l1.1-3.6z" fill="currentColor" stroke="none"/></svg>
   <span id="batPct"></span>
  </span>
 </div>
</header>

<nav>
 <button class="tab on" data-tab="notes">Notes</button>
 <button class="tab" data-tab="tasks">Tasks</button>
 <button class="tab" data-tab="ask">Ask</button>
</nav>

<div class="main">
 <div>
  <section id="v-notes" class="pane">
   <textarea id="notes" class="editor" placeholder="Write a note…"></textarea>
   <div class="foot"><span id="notesWords">0 words</span><span class="vr"></span><span>Saved on reader</span><span class="grow"></span><button class="link" id="notesClear">Clear</button></div>
  </section>

  <section id="v-tasks" class="pane hidden">
   <form class="add" id="addForm"><input id="newTask" maxlength="160" placeholder="Add a task…" autocomplete="off"><button class="link" type="submit">Add</button></form>
   <ul class="tasks" id="tasks"></ul>
   <div class="empty hidden" id="tasksEmpty">Nothing here yet.</div>
   <div class="grow" style="flex:1"></div>
   <div class="foot"><span id="tasksInfo">0 tasks</span><span class="vr"></span><span>Saved on reader</span><span class="grow"></span><button class="link" id="clearDone">Clear completed</button></div>
  </section>

  <section id="v-ask" class="pane hidden">
   <textarea id="q" class="editor ask-q" placeholder="Ask anything…"></textarea>
   <div class="ask-row">
    <label class="check"><input type="checkbox" id="ctx">Include notes &amp; tasks</label>
    <label class="check"><input type="checkbox" id="web">Web search</label>
    <span class="grow"></span>
    <button class="btn" id="keep" disabled>Save to notes</button>
    <button class="btn solid" id="go">Ask<kbd>⌘↵</kbd></button>
   </div>
   <div class="answer" id="a"></div>
  </section>
 </div>

 <aside>
  <details id="pDisplay" open>
   <summary>Display<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6"><path d="M3.5 6l4.5 4.5L12.5 6"/></svg></summary>
   <div class="sec">
    <div><div class="lbl">Font</div><div class="seg" id="font"><button data-v="sans">Sans</button><button data-v="serif">Serif</button><button data-v="mono">Mono</button></div></div>
    <div><div class="lbl">Size</div><div class="seg" id="size"><button data-v="s">S</button><button data-v="m">M</button><button data-v="l">L</button><button data-v="xl">XL</button><button data-v="huge">Huge</button></div></div>
    <label class="check"><input type="checkbox" id="statusBar">Clock &amp; battery bar</label>
    <label class="check"><input type="checkbox" id="center">Center text</label>
    <label class="check"><input type="checkbox" id="invert">Invert display</label>
   </div>
  </details>

  <details id="pAsk">
   <summary>Claude settings<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6"><path d="M3.5 6l4.5 4.5L12.5 6"/></svg></summary>
   <div class="sec">
    <div class="field"><div class="lbl">API key</div><input type="password" id="key" placeholder="sk-ant-…" autocomplete="off"></div>
    <div class="field"><div class="lbl">Model</div>
     <select id="model">
      <option value="claude-haiku-5-5">Claude Haiku 5.5</option>
      <option value="claude-sonnet-5-5">Claude Sonnet 5.5</option>
      <option value="claude-opus-5-5">Claude Opus 5.5</option>
     </select></div>
    <div class="field"><div class="lbl">City, for local answers</div><input type="text" id="city" placeholder="Apex, NC"></div>
    <p class="note">Your key stays in this browser and is only sent to api.anthropic.com. Web search costs about $0.01 per search.</p>
   </div>
  </details>

  <details id="pDevice">
   <summary>Device<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6"><path d="M3.5 6l4.5 4.5L12.5 6"/></svg></summary>
   <div class="sec">
    <div class="kv" id="info"><span>Status</span><span>-</span></div>
    <div class="btns">
     <button class="btn" id="full">Full refresh</button>
     <button class="btn" id="infoScreen">Show address</button>
    </div>
    <div class="btns">
     <button class="btn danger" id="off2">Turn off</button>
     <button class="btn danger" id="wifi">Reset Wi-Fi</button>
    </div>
    <p class="note">When it's off, the screen keeps showing your tasks or notes. Press the power button to wake it.</p>
   </div>
  </details>
 </aside>
</div>
</div>

<div id="off" class="hidden">
 <h2>The reader is off.</h2>
 <p>Press its power button to wake it, then reload this page.</p>
 <button class="btn" onclick="location.reload()">Reload</button>
</div>

<script>
const $=s=>document.querySelector(s), $$=s=>[...document.querySelectorAll(s)];
const ls={get:k=>{try{return localStorage.getItem(k)}catch(e){return null}},set:(k,v)=>{try{localStorage.setItem(k,v)}catch(e){}}};
const st=$('#st'),dot=$('#dot');
function status(text,kind){st.textContent=text;dot.className='dot '+(kind||'')}
async function api(path,opts){const r=await fetch(path,opts);if(!r.ok)throw new Error(path+' '+r.status);return r}
const json=(path,body)=>api(path,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});

// One request in flight per channel; whatever is newest when it returns goes next.
function channel(send){
 let inflight=false,pending;
 const pump=async()=>{
  if(pending===undefined)return;
  const v=pending;pending=undefined;inflight=true;status('Syncing','busy');
  try{await send(v);status('Connected','ok')}catch(e){status('Offline','bad')}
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
function wordCount(){const n=notes.value.trim()?notes.value.trim().split(/\s+/).length:0;$('#notesWords').textContent=n+(n===1?' word':' words')}
notes.addEventListener('input',()=>{ls.set('x4notes',notes.value);pushNotes(notes.value);wordCount()});
$('#notesClear').onclick=()=>{notes.value='';ls.set('x4notes','');pushNotes('');wordCount();notes.focus()};

// ---------- Tasks ----------
let tasks=[];
const list=$('#tasks');
function saveTasks(){ls.set('x4tasks',JSON.stringify(tasks));pushTasks(tasks);renderTasks()}
function renderTasks(){
 list.innerHTML='';
 tasks.forEach((t,i)=>{
  const li=document.createElement('li');li.className='task'+(t.d?' done':'');li.draggable=true;
  li.innerHTML='<span class="grip" title="Drag to reorder">⋮⋮</span><input type="checkbox"><input class="t" maxlength="160"><button class="x" title="Delete" aria-label="Delete">×</button>';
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
 $('#tasksInfo').textContent=tasks.length?(left?left+' left':'All done')+' of '+tasks.length:'0 tasks';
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
 // The writing area previews the reader's font family.
 [notes,q].forEach(el=>{el.classList.toggle('f-sans',s.font==='sans');el.classList.toggle('f-mono',s.font==='mono')});
}
async function setStyle(patch){try{const r=await json('/style',patch);showStatus(await r.json())}catch(e){status('Offline','bad')}}
$$('#font button').forEach(b=>b.onclick=()=>setStyle({font:b.dataset.v}));
$$('#size button').forEach(b=>b.onclick=()=>setStyle({size:b.dataset.v}));
['center','invert','statusBar'].forEach(id=>$('#'+id).onchange=e=>setStyle({[id]:e.target.checked}));

// ---------- Device ----------
function confirmBtn(btn,label,action){
 let timer;
 btn.onclick=()=>{
  if(btn.classList.contains('armed')){clearTimeout(timer);btn.classList.remove('armed');btn.textContent=label;action();return}
  btn.classList.add('armed');btn.textContent='Confirm';
  timer=setTimeout(()=>{btn.classList.remove('armed');btn.textContent=label},3500);
 };
}
$('#full').onclick=()=>api('/refresh',{method:'POST'}).catch(()=>status('Offline','bad'));
$('#infoScreen').onclick=()=>json('/view',{view:'info'}).catch(()=>{});
confirmBtn($('#off2'),'Turn off',async()=>{try{await api('/power/off',{method:'POST'})}catch(e){}$('#off').classList.remove('hidden')});
confirmBtn($('#wifi'),'Reset Wi-Fi',async()=>{try{await api('/reset-wifi')}catch(e){}status('Restarting','busy')});

const MODE={notes:'Notes',todo:'Tasks',answer:'Claude answer',terminal:'Terminal',waiting:'Connection info'};
function esc(v){return String(v).replace(/&/g,'&amp;').replace(/</g,'&lt;')}
function showStatus(s){
 paint(s);
 $('#host').textContent=s.host||'x4pro.local';
 const b=s.battery||{};
 if(b.known){
  $('#bat').classList.remove('hidden');$('#batSep').classList.remove('hidden');
  $('#batFill').setAttribute('width',(18*b.pct/100).toFixed(1));
  $('#batFill').classList.toggle('hidden',!!b.charging);
  $('#batBolt').classList.toggle('hidden',!b.charging);
  $('#batPct').textContent=b.pct+'%';
 }
 const sig=s.rssi>-60?'Strong':s.rssi>-72?'Good':'Weak';
 const rows=[
  ['Address','http://'+s.host+' · '+s.ip],
  ['Battery',b.known?(b.pct+'%'+(b.charging?', charging':'')):'Unknown'],
  ['Wi-Fi',sig+' ('+s.rssi+' dBm)'],
  ['Screen',s.controller],
  ['Clock',s.time&&s.time.valid?'Set':'Not set'],
  ['Showing',MODE[s.mode]||s.mode],
  ['Uptime',fmtUptime(s.uptimeS)]];
 $('#info').innerHTML=rows.map(r=>'<span>'+esc(r[0])+'</span><span>'+esc(r[1])+'</span>').join('');
}
function fmtUptime(sec){sec=sec|0;const h=Math.floor(sec/3600),m=Math.floor(sec%3600/60);return h?h+'h '+m+'m':m+'m'}
async function refreshStatus(){
 try{const r=await api('/status');showStatus(await r.json());if(st.textContent!=='Syncing')status('Connected','ok')}
 catch(e){status('Offline','bad')}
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
     answer='';a.textContent='Searching the web…';pushAnswer('Q: '+question+'\n\nSearching the web...');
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
$('#keep').onclick=()=>{notes.value=(notes.value?notes.value.replace(/\s*$/,'')+'\n\n':'')+'Q: '+question+'\n'+plain(answer)+'\n';ls.set('x4notes',notes.value);wordCount();showTab('notes',true)};

// ---------- Start ----------
(async()=>{
 notes.value=ls.get('x4notes')||'';
 try{tasks=JSON.parse(ls.get('x4tasks')||'[]')}catch(e){tasks=[]}
 // The reader is the source of truth: load what it has saved.
 try{const t=await (await api('/text')).text();if(t||!notes.value)notes.value=t}catch(e){}
 try{const d=await (await api('/todos')).json();if(Array.isArray(d))tasks=d}catch(e){}
 wordCount();renderTasks();
 showTab(tab,false);
 await syncTime();
 await refreshStatus();
 setInterval(refreshStatus,30000);
})();
</script></body></html>)HTML";
