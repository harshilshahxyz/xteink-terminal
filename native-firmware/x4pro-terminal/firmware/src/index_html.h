#pragma once

// The page served at "/". Self-contained: no external scripts or fonts, so it
// works on a LAN without internet (the Claude tab needs internet, the rest doesn't).

const char INDEX_HTML[] = R"HTML(<!doctype html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#f5f3ef">
<title>X4 Pro</title>
<style>
:root{--bg:#f5f3ef;--card:#fff;--ink:#1c1b19;--mute:#76726b;--line:#e3dfd8;--acc:#1c1b19;--ok:#2f7d4f;--bad:#b3412e}
@media (prefers-color-scheme:dark){:root{--bg:#161615;--card:#1f1f1d;--ink:#ecebe7;--mute:#9a968e;--line:#33322f;--acc:#ecebe7}}
*{box-sizing:border-box}
html,body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.45 -apple-system,BlinkMacSystemFont,"Segoe UI",system-ui,sans-serif}
.wrap{max-width:760px;margin:0 auto;padding:18px 16px 40px}
header{display:flex;align-items:center;justify-content:space-between;margin-bottom:14px}
h1{font-size:17px;font-weight:650;margin:0;letter-spacing:-.01em}
.pill{display:inline-flex;align-items:center;gap:6px;font-size:12.5px;color:var(--mute)}
.dot{width:8px;height:8px;border-radius:50%;background:var(--mute)}
.dot.ok{background:var(--ok)}.dot.bad{background:var(--bad)}.dot.busy{background:#c9962b}
.tabs{display:flex;gap:4px;background:var(--line);padding:3px;border-radius:10px;margin-bottom:12px}
.tab{flex:1;border:0;background:transparent;color:var(--mute);font:inherit;font-weight:560;padding:7px 0;border-radius:8px;cursor:pointer}
.tab.on{background:var(--card);color:var(--ink);box-shadow:0 1px 2px rgba(0,0,0,.08)}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:12px}
textarea,input[type=password],input[type=text],select{width:100%;font:inherit;color:var(--ink);background:transparent;border:0;outline:0;resize:none}
#t{min-height:46vh;font-size:17px;line-height:1.5}
#q{min-height:84px}
.bar{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin-top:12px}
.seg{display:inline-flex;border:1px solid var(--line);border-radius:9px;overflow:hidden;background:var(--card)}
.seg button{border:0;background:transparent;color:var(--mute);font:inherit;font-size:13.5px;padding:6px 11px;cursor:pointer;border-right:1px solid var(--line)}
.seg button:last-child{border-right:0}
.seg button.on{background:var(--acc);color:var(--bg)}
.btn{border:1px solid var(--line);background:var(--card);color:var(--ink);font:inherit;font-size:13.5px;padding:6px 12px;border-radius:9px;cursor:pointer}
.btn.primary{background:var(--acc);color:var(--bg);border-color:var(--acc);font-weight:600}
.btn:disabled{opacity:.5;cursor:default}
.tog{display:inline-flex;align-items:center;gap:6px;font-size:13.5px;color:var(--mute);cursor:pointer;user-select:none}
.tog input{accent-color:var(--acc)}
.spacer{flex:1}
.hint{font-size:12.5px;color:var(--mute);margin-top:10px}
#a{white-space:pre-wrap;min-height:60px;margin-top:12px;font-size:16px}
#a:empty::before{content:"The answer appears here and on the reader.";color:var(--mute)}
details{margin-top:12px}
summary{cursor:pointer;color:var(--mute);font-size:13.5px}
.field{display:flex;flex-direction:column;gap:4px;margin-top:10px}
.field label{font-size:12.5px;color:var(--mute)}
.field input,.field select{border:1px solid var(--line);border-radius:8px;padding:7px 9px}
.hidden{display:none}
kbd{font:12px ui-monospace,Menlo,monospace;border:1px solid var(--line);border-radius:4px;padding:0 4px}
</style></head><body><div class="wrap">

<header><h1>X4 Pro Terminal</h1><span class="pill"><span class="dot" id="dot"></span><span id="st">connecting</span></span></header>

<div class="tabs"><button class="tab on" data-tab="write">Write</button><button class="tab" data-tab="ask">Ask Claude</button></div>

<section id="write">
 <div class="card"><textarea id="t" autofocus placeholder="Start typing. It shows up on the reader."></textarea></div>
</section>

<section id="ask" class="hidden">
 <div class="card">
  <textarea id="q" placeholder="Ask anything. The answer goes to the reader."></textarea>
  <div class="bar" style="margin-top:6px">
   <label class="tog"><input type="checkbox" id="ctx"> Include my notes</label>
   <label class="tog"><input type="checkbox" id="web"> Web search</label>
   <span class="spacer"></span>
   <button class="btn" id="keep" disabled>Keep in notes</button>
   <button class="btn primary" id="go">Ask <kbd>⌘↵</kbd></button>
  </div>
  <div id="a"></div>
 </div>
 <details id="cfg"><summary>API key &amp; model</summary>
  <div class="field"><label for="key">Anthropic API key (stays in this browser, sent only to api.anthropic.com)</label><input type="password" id="key" placeholder="sk-ant-..." autocomplete="off"></div>
  <div class="field"><label for="model">Model</label>
   <select id="model">
    <option value="claude-haiku-5-5">Claude Haiku 5.5 (fastest)</option>
    <option value="claude-sonnet-5-5">Claude Sonnet 5.5</option>
    <option value="claude-opus-5-5">Claude Opus 5.5</option>
   </select></div>
  <div class="field"><label for="city">Your city, for local answers like weather (optional)</label><input type="text" id="city" placeholder="Apex, NC"></div>
  <p class="hint">Web search costs about $0.01 per search on top of normal API usage. Turn it off for questions that don't need current info.</p>
 </details>
</section>

<div class="bar">
 <div class="seg" id="font"><button data-v="sans">Sans</button><button data-v="serif">Serif</button><button data-v="mono">Mono</button></div>
 <div class="seg" id="size"><button data-v="s">S</button><button data-v="m">M</button><button data-v="l">L</button><button data-v="xl">XL</button><button data-v="huge">Huge</button></div>
 <label class="tog"><input type="checkbox" id="center"> Center</label>
 <label class="tog"><input type="checkbox" id="invert"> Invert</label>
 <span class="spacer"></span>
 <button class="btn" id="clr">Clear</button>
 <button class="btn" id="full" title="Full refresh clears ghosting">Refresh</button>
</div>
<p class="hint">Text updates as you type. Huge + Center makes a good sign. If you see ghosting, press Refresh or the reader's right button.</p>

</div><script>
const $=s=>document.querySelector(s);
const t=$('#t'),q=$('#q'),a=$('#a'),st=$('#st'),dot=$('#dot');
const ls={get:k=>{try{return localStorage.getItem(k)}catch(e){return null}},set:(k,v)=>{try{localStorage.setItem(k,v)}catch(e){}}};
function status(text,kind){st.textContent=text;dot.className='dot '+(kind||'')}

// Send the latest text, never more than one request in flight. Whatever is
// newest when the previous request returns is what goes next: no fixed delay.
const TAIL=4000; // only the end matters; the reader keeps the newest lines
let inflight=false,pending=null;
function push(body){pending=body;if(!inflight)pump()}
async function pump(){
 if(pending===null)return;
 const body=pending;pending=null;inflight=true;status('sending','busy');
 try{const r=await fetch('/text',{method:'POST',headers:{'Content-Type':'text/plain'},body:body.slice(-TAIL)});
  status(r.ok?'on reader':'reader error '+r.status,r.ok?'ok':'bad')}
 catch(e){status('reader unreachable','bad')}
 inflight=false;if(pending!==null)pump();
}

// Write tab
t.value=ls.get('x4text')||'';
t.addEventListener('input',()=>{ls.set('x4text',t.value);push(t.value)});

// Tabs
let tab='write';
document.querySelectorAll('.tab').forEach(b=>b.onclick=()=>{
 tab=b.dataset.tab;
 document.querySelectorAll('.tab').forEach(x=>x.classList.toggle('on',x===b));
 $('#write').classList.toggle('hidden',tab!=='write');$('#ask').classList.toggle('hidden',tab!=='ask');
 if(tab==='write'){t.focus();push(t.value)}else{q.focus();if(!ls.get('x4key'))$('#cfg').open=true}
});

// Style controls
function paint(s){
 document.querySelectorAll('#font button').forEach(b=>b.classList.toggle('on',b.dataset.v===s.font));
 document.querySelectorAll('#size button').forEach(b=>b.classList.toggle('on',b.dataset.v===s.size));
 $('#center').checked=!!s.center;$('#invert').checked=!!s.invert;
}
async function setStyle(patch){
 try{const r=await fetch('/style',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(patch)});paint(await r.json())}
 catch(e){status('reader unreachable','bad')}
}
document.querySelectorAll('#font button').forEach(b=>b.onclick=()=>setStyle({font:b.dataset.v}));
document.querySelectorAll('#size button').forEach(b=>b.onclick=()=>setStyle({size:b.dataset.v}));
$('#center').onchange=e=>setStyle({center:e.target.checked});
$('#invert').onchange=e=>setStyle({invert:e.target.checked});
$('#full').onclick=()=>fetch('/refresh',{method:'POST'});
$('#clr').onclick=()=>{if(tab==='write'){t.value='';ls.set('x4text','');push('');t.focus()}else{q.value='';a.textContent='';push('');q.focus()}};

// Claude tab: browser-direct call with the user's own key.
const key=$('#key'),model=$('#model');
key.value=ls.get('x4key')||'';model.value=ls.get('x4model')||'claude-haiku-5-5';
key.onchange=()=>ls.set('x4key',key.value.trim());model.onchange=()=>ls.set('x4model',model.value);
const web=$('#web'),city=$('#city');
web.checked=ls.get('x4web')!=='0';city.value=ls.get('x4city')||'';
web.onchange=()=>ls.set('x4web',web.checked?'1':'0');city.onchange=()=>ls.set('x4city',city.value.trim());
const TZ=(()=>{try{return Intl.DateTimeFormat().resolvedOptions().timeZone}catch(e){return ''}})();
function systemPrompt(){
 const now=new Date().toLocaleString(undefined,{weekday:'long',year:'numeric',month:'long',day:'numeric',hour:'numeric',minute:'2-digit'});
 let s=SYSTEM+' The current date and time is '+now+(TZ?' ('+TZ+')':'')+'.';
 if(city.value.trim())s+=' The user is in '+city.value.trim()+'.';
 if(web.checked)s+=' Use web search for anything current: weather, news, prices, scores, hours. Do not mention that you searched; just answer.';
 return s;
}
const SYSTEM='You are answering on a small 4.3-inch black-and-white e-ink screen. Reply in plain text only: no markdown, no headings, no bullet symbols other than "-", no emoji. Be brief and direct; aim for under 90 words unless the user asks for more.';
function plain(s){return s.replace(/\*\*|__|`+/g,'').replace(/^#{1,6}\s*/gm,'').replace(/^\s*[*•]\s+/gm,'- ')}
let asking=false,answer='',question='';
function requestBody(content){
 const b={model:model.value,max_tokens:1024,stream:true,system:systemPrompt(),messages:[{role:'user',content}]};
 if(web.checked){
  const tool={type:'web_search_20250305',name:'web_search',max_uses:3};
  const loc={type:'approximate'};
  if(TZ)loc.timezone=TZ;
  const c=city.value.trim();
  if(c){const parts=c.split(',').map(x=>x.trim());loc.city=parts[0];if(parts[1]&&parts[1].length===2)loc.region=parts[1].toUpperCase();}
  if(loc.timezone||loc.city)tool.user_location=loc;
  b.tools=[tool];
 }
 return b;
}
async function ask(){
 const k=key.value.trim();
 if(!k){$('#cfg').open=true;key.focus();return}
 if(asking||!q.value.trim())return;
 asking=true;answer='';question=q.value.trim();a.textContent='';$('#go').disabled=true;$('#keep').disabled=true;
 let content=question;
 if($('#ctx').checked&&t.value.trim())content='My notes:\n'+t.value.slice(-6000)+'\n\nQuestion: '+question;
 const show=()=>push('Q: '+question+'\n\n'+plain(answer));
 push('Q: '+question+'\n\nThinking...');
 let last=0;
 try{
  const r=await fetch('https://api.anthropic.com/v1/messages',{method:'POST',headers:{
   'content-type':'application/json','x-api-key':k,'anthropic-version':'2023-06-01',
   'anthropic-dangerous-direct-browser-access':'true'},
   body:JSON.stringify(requestBody(content))});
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
     // Drop "let me search" preamble; only the answer after the search should show.
     answer='';a.textContent='Searching the web...';push('Q: '+question+'\n\nSearching the web...');
    }else if(ev.type==='content_block_delta'&&ev.delta&&ev.delta.type==='text_delta'){
     answer+=ev.delta.text;a.textContent=plain(answer);
     const now=Date.now();if(now-last>250){last=now;show()}
    }else if(ev.type==='error'){throw new Error(ev.error&&ev.error.message||'stream error')}
   }
  }
  show();$('#keep').disabled=false;
 }catch(e){a.textContent='Error: '+e.message;push('Q: '+question+'\n\nError: '+e.message)}
 asking=false;$('#go').disabled=false;
}
$('#go').onclick=ask;
q.addEventListener('keydown',e=>{if(e.key==='Enter'&&(e.metaKey||e.ctrlKey)){e.preventDefault();ask()}});
$('#keep').onclick=()=>{t.value=(t.value?t.value.replace(/\s*$/,'')+'\n\n':'')+'Q: '+question+'\n'+plain(answer)+'\n';ls.set('x4text',t.value)};

// Initial state
fetch('/status').then(r=>r.json()).then(s=>{paint(s);status('connected','ok');if(t.value)push(t.value)}).catch(()=>status('reader unreachable','bad'));
</script></body></html>)HTML";
