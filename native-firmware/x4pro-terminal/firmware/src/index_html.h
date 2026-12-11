#pragma once

// The page served at "/". Self-contained: no external scripts or fonts, so it
// works on a LAN without internet (only the Ask tab needs internet).

const char INDEX_HTML[] = R"HTML(<!doctype html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<link rel="icon" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 64'%3E%3Crect width='64' height='64' rx='14' fill='%23111'/%3E%3Crect x='6' y='13' width='52' height='38' rx='6' fill='%23fff'/%3E%3Crect x='12' y='20' width='10' height='10' rx='2' fill='%23111'/%3E%3Cpath d='M14.5 25l2.2 2.2 3.6-4.6' fill='none' stroke='%23fff' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/%3E%3Crect x='25' y='23.5' width='27' height='4' rx='2' fill='%23111'/%3E%3Crect x='12' y='36' width='20' height='4' rx='2' fill='%23111'/%3E%3Crect x='35' y='33' width='2.5' height='10' fill='%23111'/%3E%3C/svg%3E">
<title>X4 Pro Terminal</title>
<script>try{const t=localStorage.getItem('x4theme');if(t)document.documentElement.dataset.theme=t}catch(e){}</script>
<style>
@font-face{font-family:'JetBrains Mono';src:url(/jbm.woff2) format('woff2');font-weight:100 800;font-display:swap}
:root{
 --bg:#fff;--panel:#fff;--ink:#111;--mute:#6b6b6b;--faint:#a0a0a0;--line:#e4e4e4;--strong:#cfcfcf;--paper:#f3f3f1;
 --ok:#1fa45b;--warn:#c48a1a;--bad:#c2412d;--hover:rgba(0,0,0,.035);
 --sans:-apple-system,BlinkMacSystemFont,"Inter","Helvetica Neue","Segoe UI",system-ui,sans-serif;
 --serif:"Iowan Old Style","Charter","Georgia","Times New Roman",serif;
 --mono:"JetBrains Mono",ui-monospace,"SF Mono",Menlo,monospace;
 --check:url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'%3E%3Cpath d='M3.5 8.5l3 3 6-7' fill='none' stroke='%23fff' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/%3E%3C/svg%3E");
 color-scheme:light;
}
:root[data-theme=dark]{
 --bg:#111;--panel:#151515;--ink:#ececec;--mute:#9a9a9a;--faint:#666;--line:#262626;--strong:#383838;--paper:#e9e9e6;--hover:rgba(255,255,255,.045);
 --check:url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'%3E%3Cpath d='M3.5 8.5l3 3 6-7' fill='none' stroke='%23111' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/%3E%3C/svg%3E");
 color-scheme:dark;
}
@media (prefers-color-scheme:dark){:root:not([data-theme=light]){
 --bg:#111;--panel:#151515;--ink:#ececec;--mute:#9a9a9a;--faint:#666;--line:#262626;--strong:#383838;--paper:#e9e9e6;--hover:rgba(255,255,255,.045);
 --check:url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'%3E%3Cpath d='M3.5 8.5l3 3 6-7' fill='none' stroke='%23111' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/%3E%3C/svg%3E");
 color-scheme:dark;
}}
*{box-sizing:border-box}
html,body{margin:0;height:100%;background:var(--bg);color:var(--ink);font:15px/1.5 var(--sans);-webkit-font-smoothing:antialiased}
button,input,textarea,select{font:inherit;color:inherit}
button{cursor:pointer}
.hidden{display:none!important}
.app{min-height:100%;display:grid;grid-template-rows:auto 1fr}

/* Header */
header{display:flex;align-items:center;gap:14px;height:64px;padding:0 30px;border-bottom:1px solid var(--line)}
.mark{width:30px;height:30px;flex:none}
h1{font-size:20px;font-weight:600;letter-spacing:-.015em;margin:0;white-space:nowrap}
.host{font:13px var(--mono);color:var(--mute)}
.vsep{width:1px;height:26px;background:var(--line)}
.icon-btn{background:none;border:0;padding:6px;border-radius:6px;color:var(--mute);display:flex}
.icon-btn:hover{background:var(--hover);color:var(--ink)}
.icon-btn svg{width:18px;height:18px}
.status{margin-left:auto;display:flex;align-items:center;gap:16px;font-size:16px;white-space:nowrap}
.conn{display:flex;align-items:center;gap:10px}
.dot{width:8px;height:8px;border-radius:50%;background:var(--faint)}
.dot.ok{background:var(--ok)}.dot.busy{background:var(--warn)}.dot.bad{background:var(--bad)}
.bat{display:flex;align-items:center;gap:6px;font-size:15px}
.bat svg{width:32px;height:16px}

/* Body */
.main{display:grid;grid-template-columns:minmax(0,1fr) 480px;min-height:0}
.left{display:flex;flex-direction:column;min-width:0}
nav{display:flex;gap:36px;overflow-x:auto;padding:0 30px;border-bottom:1px solid var(--line)}
.tab{background:none;border:0;padding:18px 0 16px;font-size:17px;color:var(--mute);position:relative}
.tab.on{color:var(--ink);font-weight:600}
.tab:focus-visible{outline:2px solid var(--ink);outline-offset:4px}
.tab.on::after{content:"";position:absolute;left:0;right:0;bottom:-1px;height:2px;background:var(--ink)}
.tab:hover{color:var(--ink)}
.pane{flex:1;display:flex;flex-direction:column;padding:28px 30px 26px}
aside{border-left:1px solid var(--line);background:var(--panel)}

/* Writing surfaces */
.editor{flex:1;width:100%;border:0;outline:0;resize:none;background:transparent;font:30px/1.45 var(--serif);padding:0;min-height:50vh}
.editor::placeholder{color:var(--faint)}
.editor.f-sans{font-family:var(--sans);font-size:26px}
.editor.f-mono{font-family:var(--mono);font-size:22px}
.foot{display:flex;align-items:center;gap:14px;border-top:1px solid var(--line);padding-top:18px;margin-top:18px;color:var(--mute);font-size:14.5px}
.foot .vr{width:1px;height:14px;background:var(--strong)}
.foot .grow{flex:1}
.link{background:none;border:0;padding:0;color:var(--mute);font:inherit}
.link:hover{color:var(--ink)}
.link:disabled{opacity:.4;cursor:default}
.saved{margin-top:18px;border-top:1px solid var(--line);font-size:14.5px}
.saved-row{display:flex;align-items:center;gap:14px;padding:11px 0;border-bottom:1px solid var(--line);color:var(--mute)}
.saved-row .t{flex:1;min-width:0;text-align:left;color:var(--ink);overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.saved-row.on .t{font-weight:600}

/* Tasks */
.add{display:flex;align-items:center;gap:12px;border-bottom:1px solid var(--line);padding-bottom:14px}
.add input{flex:1;border:0;outline:0;background:transparent;font:26px var(--serif);padding:0}
.add input::placeholder{color:var(--faint)}
ul.tasks{list-style:none;margin:0;padding:0}
.task{display:flex;align-items:center;gap:16px;padding:14px 0;border-bottom:1px solid var(--line)}
.task.drag{opacity:.35}
.task .grip{width:10px;color:var(--faint);cursor:grab;opacity:0;font-size:13px;letter-spacing:-2px;user-select:none}
.task:hover .grip{opacity:1}
.task .t{flex:1;min-width:0;border:0;outline:0;background:transparent;font:20px var(--serif);padding:0}
.task.done .t{color:var(--faint);text-decoration:line-through;text-decoration-thickness:1px}
.task .x{background:none;border:0;color:var(--faint);font-size:22px;line-height:1;padding:0 2px;opacity:0}
.task:hover .x,.task:focus-within .x{opacity:1}
.task .x:hover{color:var(--bad)}
@media (hover:none){.task .x,.task .grip{opacity:1}}
.empty{color:var(--faint);font:20px var(--serif);padding:24px 0}

/* Ask */
.ask-q{flex:none;min-height:120px;border-bottom:1px solid var(--line);padding-bottom:14px}
.ask-row{display:flex;align-items:center;gap:22px;flex-wrap:wrap;padding:16px 0}
.ask-row .grow{flex:1}
.answer{font:22px/1.55 var(--serif);white-space:pre-wrap;flex:1;padding-top:6px}
.answer:empty::before{content:"The answer appears here and on the reader.";color:var(--faint)}
kbd{font:12px var(--mono);opacity:.6;margin-left:8px}

/* Timer */
.timer-face{font:600 96px/1 var(--sans);letter-spacing:-.03em;font-variant-numeric:tabular-nums;padding:18px 0 6px}
.timer-label{font:20px var(--serif);color:var(--mute);min-height:30px}
.timer-bar{height:6px;background:var(--line);margin:18px 0 6px;max-width:560px}
.timer-bar b{display:block;height:100%;background:var(--ink);width:0;transition:width .4s linear}
.timer-sub{color:var(--mute);font-size:14.5px;min-height:22px}
.presets{display:flex;flex-wrap:wrap;gap:8px;margin-top:26px}
.presets .btn{min-width:72px}
.timer-form{display:flex;flex-wrap:wrap;gap:10px;align-items:center;margin-top:16px}
.timer-form input{border:1px solid var(--strong);background:transparent;padding:8px 10px;font-size:14px}
.timer-form #tMin{width:90px}.timer-form #tLabel{width:200px}
.timer-ctl{display:flex;gap:8px;margin-top:26px}

/* Python */
.code-wrap{position:relative;flex:none}
.code{display:block;position:relative;z-index:1;width:100%;min-height:190px;font:16px/1.55 var(--mono);border:1px solid var(--line);padding:14px 16px;tab-size:4;outline:0;background:transparent;white-space:pre;overflow:auto;resize:vertical}
.code:focus{border-color:var(--strong)}
/* Indent guides: a copy of the code behind the editor, with each 4-space level marked */
.guides{position:absolute;inset:0;margin:0;font:16px/1.55 var(--mono);border:1px solid transparent;padding:14px 16px;white-space:pre;overflow:hidden;color:transparent;pointer-events:none;tab-size:4}
.guides i{font-style:normal;box-shadow:inset 1px 0 0 var(--strong)}
.code,.guides,.out{font-variant-ligatures:none;font-feature-settings:"liga" 0,"calt" 0}
.out{flex:1;margin:0;padding:14px 0 0;font:15px/1.55 var(--mono);white-space:pre-wrap;color:var(--ink);overflow:auto}
.out:empty::before{content:"Output appears here and on the reader.";color:var(--faint)}
.out .err{color:var(--bad)}

/* Controls */
.btn{border:1px solid var(--strong);background:transparent;padding:8px 14px;font-size:14px}
.btn:hover{background:var(--hover)}
.btn.solid{background:var(--ink);border-color:var(--ink);color:var(--bg);font-weight:600}
.btn.solid:hover{opacity:.88}
.btn.danger{color:var(--bad)}
.btn.armed{background:var(--bad);border-color:var(--bad);color:#fff}
.btn:disabled{opacity:.4;cursor:default}
.seg{display:grid;grid-auto-flow:column;grid-auto-columns:1fr;border:1px solid var(--strong)}
.seg button{background:transparent;border:0;padding:9px 0;font-size:17px;color:var(--ink)}
.seg button:hover{background:var(--hover)}
.seg button.on{background:var(--ink);color:var(--bg)}
.chips{display:flex;flex-wrap:wrap;gap:8px}
.chips button{border:1px solid var(--strong);background:transparent;padding:7px 12px;font-size:14px;color:var(--ink)}
.chips button:hover{background:var(--hover)}
.chips button.on{background:var(--ink);border-color:var(--ink);color:var(--bg)}
#font button[data-v=sans]{font-family:var(--sans)}
#font button[data-v=serif]{font-family:var(--serif)}
#font button[data-v=mono]{font-family:var(--mono);font-size:15px;letter-spacing:.04em}
.check{display:flex;align-items:center;gap:14px;font-size:16.5px;cursor:pointer;user-select:none}
input[type=checkbox]{appearance:none;-webkit-appearance:none;width:20px;height:20px;margin:0;border:1.5px solid var(--strong);border-radius:2px;flex:none;cursor:pointer;background:transparent center/15px no-repeat}
input[type=checkbox]:checked{background-color:var(--ink);border-color:var(--ink);background-image:var(--check)}
.ask-row .check{font-size:15px;color:var(--mute);gap:10px}
.ask-row input[type=checkbox]{width:18px;height:18px;background-size:13px}

/* Sidebar */
.block{padding:26px 25px;border-bottom:1px solid var(--line)}
.mirror-head{display:flex;align-items:center;justify-content:space-between;margin-bottom:12px}
.eyebrow{font:12px var(--mono);letter-spacing:.12em;text-transform:uppercase;color:var(--mute)}
.tag{font:11px var(--mono);letter-spacing:.1em;text-transform:uppercase;color:var(--mute);border:1px solid var(--strong);padding:3px 7px}
.screen{position:relative;aspect-ratio:800/480;background:var(--paper);border:1px solid var(--strong);box-shadow:inset 0 0 0 4px var(--paper),inset 0 0 0 5px rgba(0,0,0,.06);overflow:hidden}
.screen img{position:absolute;inset:0;width:100%;height:100%;display:block;transition:opacity .2s}
.screen .wait{position:absolute;inset:0;display:flex;align-items:center;justify-content:center;font:12px var(--mono);color:#888}
details{border-bottom:1px solid var(--line)}
summary{list-style:none;display:flex;align-items:center;justify-content:space-between;padding:24px 25px;font-size:19px;font-weight:600;cursor:pointer}
summary::-webkit-details-marker{display:none}
summary svg{width:16px;height:16px;transition:transform .15s}
details[open] summary svg{transform:rotate(180deg)}
.sec{display:flex;flex-direction:column;gap:20px;padding:0 25px 28px}
.lbl{font-size:14.5px;color:var(--mute);margin-bottom:10px}
.slider .lbl{display:flex;justify-content:space-between;margin-bottom:6px}
.slider .lbl b{font-weight:500;color:var(--ink)}
.slider input{width:100%;margin:0;accent-color:var(--ink);height:28px;cursor:pointer}
.slider .ends{display:flex;justify-content:space-between;font-size:12.5px;color:var(--faint);margin-top:-2px}
#touchBox:not(.hidden){display:flex;flex-direction:column;gap:14px;padding-top:6px}
#touchBox .lbl{margin-bottom:0}
.checks{display:flex;flex-direction:column;gap:16px;padding-top:4px}
.field input,.field select{width:100%;border:1px solid var(--strong);padding:10px 12px;background:transparent;font-size:15px;border-radius:0}
.field .lbl{margin-bottom:8px}
.note{font-size:13px;color:var(--mute);line-height:1.5;margin:0}
.kv{display:grid;grid-template-columns:auto 1fr;gap:7px 20px;font-size:14px}
.kv span:nth-child(odd){color:var(--mute)}
.kv span:nth-child(even){overflow-wrap:anywhere}
.btns{display:flex;flex-wrap:wrap;gap:8px}

@media (max-width:980px){.main{grid-template-columns:minmax(0,1fr) 380px}}
@media (max-width:760px){
 header{padding:0 16px;height:56px;gap:10px}
 h1{font-size:17px}
 .host,.vsep,#st{display:none}
 .main{grid-template-columns:1fr}
 nav{padding:0 16px;gap:28px}
 .pane{padding:20px 16px;min-height:52vh}
 .editor{font-size:24px;min-height:40vh}
 aside{border-left:0;border-top:1px solid var(--line)}
 .block,summary{padding-left:16px;padding-right:16px}
 .sec{padding:0 16px 24px}
}

/* Off overlay */
#off{position:fixed;inset:0;background:var(--bg);display:flex;flex-direction:column;align-items:center;justify-content:center;gap:12px;text-align:center;padding:24px;z-index:9}
#off h2{margin:0;font:30px var(--serif);font-weight:400}
#off p{margin:0;color:var(--mute)}
</style></head><body>
<div class="app">

<header>
 <svg class="mark" viewBox="0 0 64 64" aria-hidden="true"><rect width='64' height='64' rx='14' fill='#111'/><rect x='6' y='13' width='52' height='38' rx='6' fill='#fff'/><rect x='12' y='20' width='10' height='10' rx='2' fill='#111'/><path d='M14.5 25l2.2 2.2 3.6-4.6' fill='none' stroke='#fff' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/><rect x='25' y='23.5' width='27' height='4' rx='2' fill='#111'/><rect x='12' y='36' width='20' height='4' rx='2' fill='#111'/><rect x='35' y='33' width='2.5' height='10' fill='#111'/></svg>
 <h1>X4 Pro Terminal</h1>
 <span class="host" id="host">x4pro.local</span>
 <span class="vsep"></span>
 <button class="icon-btn" id="theme" title="Toggle dark mode" aria-label="Toggle dark mode"><svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.6"><path d="M16.5 12.2A7 7 0 0 1 7.8 3.5a7 7 0 1 0 8.7 8.7z" stroke-linejoin="round"/></svg></button>
 <div class="status">
  <span class="conn"><span class="dot" id="dot"></span><span id="st">Connecting</span></span>
  <span class="vsep hidden" id="batSep" style="height:20px"></span>
  <span class="bat hidden" id="bat">
   <svg viewBox="0 0 32 16" fill="none" stroke="currentColor"><rect x="0.75" y="0.75" width="27.5" height="14.5" rx="2" stroke-width="1.5"/><rect x="29" y="5" width="2.5" height="6" rx="1" fill="currentColor" stroke="none"/><rect id="batFill" x="3" y="3" width="0" height="10" rx="0.5" fill="currentColor" stroke="none"/><path id="batBolt" class="hidden" d="M15.6 2.6L10.4 8.6h4l-1.4 4.8 5.6-6.4h-4.1l1.1-4.4z" fill="currentColor" stroke="none"/></svg>
   <span id="batPct"></span>
  </span>
 </div>
</header>

<div class="main">
 <div class="left">
  <nav>
   <button class="tab on" data-tab="notes">Notes</button>
   <button class="tab" data-tab="tasks">Tasks</button>
   <button class="tab" data-tab="timer">Timer</button>
   <button class="tab" data-tab="python">Python</button>
   <button class="tab" data-tab="ask">Ask</button>
  </nav>

  <section id="v-notes" class="pane">
   <textarea id="notes" class="editor" placeholder="Write a note..."></textarea>
   <div class="foot"><span id="notesWords">0 words</span><span class="vr"></span><span id="noteState">On the reader</span><span class="grow"></span><button class="link" id="noteSave">Save</button><button class="link" id="noteNew">New note</button><button class="link" id="notesClear">Clear</button></div>
   <div id="savedNotes" class="saved hidden"></div>
  </section>

  <section id="v-tasks" class="pane hidden">
   <form class="add" id="addForm"><input id="newTask" maxlength="160" placeholder="Add a task..." autocomplete="off"><button class="link" type="submit">Add</button></form>
   <ul class="tasks" id="tasks"></ul>
   <div class="empty hidden" id="tasksEmpty">Nothing here yet.</div>
   <div style="flex:1"></div>
   <div class="foot"><span id="tasksInfo">0 tasks</span><span class="vr"></span><span>Saved on reader</span><span class="grow"></span><button class="link" id="clearDone">Clear completed</button></div>
  </section>

  <section id="v-timer" class="pane hidden">
   <div class="timer-label" id="tShowLabel">No timer running</div>
   <div class="timer-face" id="tFace">0:00</div>
   <div class="timer-bar"><b id="tBar"></b></div>
   <div class="timer-sub" id="tSub">Pick a length. It counts down on the reader, even if you close this page.</div>
   <div class="timer-ctl hidden" id="tCtl">
    <button class="btn solid" id="tPause">Pause</button>
    <button class="btn" id="tAdd">+1 min</button>
    <button class="btn danger" id="tCancel">Cancel</button>
   </div>
   <div id="tStart">
    <div class="presets"><button class="btn" data-m="5">5 min</button><button class="btn" data-m="15">15 min</button><button class="btn" data-m="25">25 min</button><button class="btn" data-m="50">50 min</button></div>
    <form class="timer-form" id="tForm">
     <input id="tMin" type="number" min="1" max="1440" step="1" placeholder="Minutes" required>
     <input id="tLabel" maxlength="40" placeholder="Label (optional)">
     <button class="btn solid" type="submit">Start</button>
    </form>
   </div>
   <div style="flex:1"></div>
   <div class="foot"><span>On the reader: Right pauses, hold Left to cancel</span></div>
  </section>

  <section id="v-python" class="pane hidden">
   <div class="code-wrap"><pre class="guides" id="codeGuides" aria-hidden="true"></pre><textarea id="code" class="code" wrap="off" spellcheck="false" autocapitalize="off" autocorrect="off" placeholder="print('hello from the e-ink screen')"></textarea></div>
   <div class="ask-row">
    <span class="note" id="pyStatus">Python runs in this browser. The first run downloads it (about 10 MB, needs internet).</span>
    <span class="grow"></span>
    <button class="btn" id="pyClear">Clear</button>
    <button class="btn solid" id="pyRun">Run<kbd>⌘↵</kbd></button>
   </div>
   <pre class="out" id="pyOut"></pre>
  </section>

  <section id="v-ask" class="pane hidden">
   <textarea id="q" class="editor ask-q" placeholder="Ask anything..."></textarea>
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
  <div class="block">
   <div class="mirror-head"><span class="eyebrow">Reader mirror (800×480)</span><span class="tag" id="mirrorMode">-</span></div>
   <div class="screen"><span class="wait" id="mirrorWait">Loading…</span><img id="mirror" alt="What the reader is showing right now"></div>
  </div>

  <details id="pDisplay" open>
   <summary>Display<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6"><path d="M3.5 6l4.5 4.5L12.5 6"/></svg></summary>
   <div class="sec">
    <div><div class="lbl">Font</div><div class="seg" id="font"><button data-v="sans">Sans</button><button data-v="serif">Serif</button><button data-v="mono">Mono</button></div></div>
    <div><div class="lbl">Size</div><div class="seg" id="size"><button data-v="s">S</button><button data-v="m">M</button><button data-v="l">L</button><button data-v="xl">XL</button><button data-v="huge">Huge</button></div></div>
    <div class="checks">
     <label class="check"><input type="checkbox" id="statusBar">Clock &amp; battery bar</label>
     <label class="check"><input type="checkbox" id="center">Center text</label>
     <label class="check"><input type="checkbox" id="invert">Invert display</label>
     <label class="check hidden" id="navRow"><input type="checkbox" id="nav">Touch buttons on the reader</label>
     <label class="check"><input type="checkbox" id="quick">Quick refresh for small changes</label>
    </div>
    <div class="hidden" id="layoutBox">
     <div class="lbl">Tab bar on the reader</div>
     <div class="chips" id="tabsSel"></div>
     <div class="lbl" style="margin-top:14px">Menu on the reader</div>
     <div class="chips" id="menuSel"></div>
     <p class="note" style="margin-top:10px">Click to add or remove. Menu is always on the tab bar. On the reader: Menu, then Edit.</p>
    </div>
   </div>
  </details>

  <details id="pLight" class="hidden" open>
   <summary>Light<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6"><path d="M3.5 6l4.5 4.5L12.5 6"/></svg></summary>
   <div class="sec checks">
    <label class="check"><input type="checkbox" id="lon">Frontlight on</label>
    <div class="slider"><div class="lbl"><span>Brightness</span><b id="lbriV">30%</b></div><input type="range" id="lbri" min="1" max="100" value="30"></div>
    <div class="slider"><div class="lbl"><span>Warmth</span><b id="lwarmV">Neutral</b></div><input type="range" id="lwarm" min="0" max="100" value="50"><div class="ends"><span>Cool</span><span>Warm</span></div></div>
    <p class="note">You can also hold the Home key on the reader to switch it on or off, or use Menu &gt; Light. It goes off when the reader turns off.</p>
   </div>
  </details>

  <details id="pAsk">
   <summary>AI settings<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6"><path d="M3.5 6l4.5 4.5L12.5 6"/></svg></summary>
   <div class="sec">
    <div class="field"><div class="lbl">Provider</div>
     <div class="seg" id="provider"><button data-v="anthropic">Claude</button><button data-v="openrouter">OpenRouter</button></div></div>
    <div class="field"><div class="lbl">API key</div><input type="password" id="key" placeholder="sk-ant-..." autocomplete="off"></div>
    <div class="field" id="modelA"><div class="lbl">Model</div>
     <select id="model">
      <option value="claude-haiku-5-5">Claude Haiku 5.5</option>
      <option value="claude-sonnet-5-5">Claude Sonnet 5.5</option>
      <option value="claude-opus-5-5">Claude Opus 5.5</option>
     </select></div>
    <div class="field hidden" id="modelO"><div class="lbl">Model</div>
     <input type="text" id="orModel" list="orModels" placeholder="openrouter/auto" autocomplete="off" spellcheck="false">
     <datalist id="orModels"></datalist></div>
    <div class="field"><div class="lbl">City, for local answers</div><input type="text" id="city" placeholder="Apex, NC"></div>
    <p class="note" id="aiNote"></p>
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
    <p class="note">When it's off, the screen keeps showing your tasks, notes or drawing. Press the power button to wake it.</p>
    <div id="touchBox" class="hidden">
     <div class="lbl">Touchscreen</div>
     <label class="check"><input type="checkbox" id="twake">Tap the screen to wake</label>
     <div class="btns"><button class="btn" id="ttest">Touch test</button></div>
     <p class="note">On the reader, use the buttons along the bottom: Notes, Tasks, Timer, Draw and Menu, plus arrows when there's more to scroll. Tap a task to check it off. Swiping left, right, up or down and the Home key work as shortcuts. Tap to wake keeps the touch controller on while the reader is off, so it uses more battery.</p>
     <div class="lbl">Drawing</div>
     <div class="btns">
      <button class="btn" id="dOpen">Draw on the reader</button>
      <button class="btn" id="dSave">Save as picture</button>
      <button class="btn danger" id="dClear">Clear drawing</button>
     </div>
     <p class="note">Draw works with a capacitive stylus (a soft or mesh tip, or a battery-powered pen made for any touchscreen) or a finger. Put the pen down before you rest your hand. Clear, here or on the reader, can be taken back with Undo on the reader.</p>
    </div>
    <div id="bleBox" class="hidden">
     <div class="lbl">Bluetooth</div>
     <label class="check"><input type="checkbox" id="ble">Show text sent over Bluetooth</label>
     <p class="note"><span id="bleState"></span>A phone can send text and live captions straight to the reader, like the Ask tab does. Try it from the <a href="https://harshilshahxyz.github.io/xteink-terminal/ble.html" target="_blank" rel="noopener">Bluetooth test page</a> in Chrome. Uses a little more battery while it's on.</p>
    </div>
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

// ---------- Theme ----------
$('#theme').onclick=()=>{
 const root=document.documentElement;
 const dark=root.dataset.theme?root.dataset.theme==='dark':matchMedia('(prefers-color-scheme: dark)').matches;
 root.dataset.theme=dark?'light':'dark';ls.set('x4theme',root.dataset.theme);
};

// ---------- Reader mirror: the exact frame the reader drew ----------
// The reader's web server answers one request at a time, and the mirror is a
// 48 KB download. So the mirror never runs while text is being sent: a send
// cancels any download in progress, and the mirror waits until typing pauses.
const mirror=$('#mirror');let mirrorTimers=[],mirrorCtl=null,sending=0,lastSend=0;
function stopMirror(){if(mirrorCtl){mirrorCtl.abort();mirrorCtl=null}}
function loadMirror(){
 if(sending)return;  // the send will schedule a fresh look when it finishes
 stopMirror();
 const ctl=mirrorCtl=new AbortController();
 fetch('/screen.bmp?t='+Date.now(),{signal:ctl.signal,cache:'no-store'})
  .then(r=>r.ok?r.blob():Promise.reject())
  .then(b=>{const old=mirror.src;mirror.src=URL.createObjectURL(b);if(old.startsWith('blob:'))URL.revokeObjectURL(old);$('#mirrorWait').classList.add('hidden')})
  .catch(()=>{})
  .finally(()=>{if(mirrorCtl===ctl)mirrorCtl=null});
}
// Look once typing pauses, and again after a full e-ink refresh would finish.
function refreshMirror(){mirrorTimers.forEach(clearTimeout);mirrorTimers=[setTimeout(loadMirror,700),setTimeout(loadMirror,2200)]}

// One request in flight per channel; whatever is newest when it returns goes next.
function channel(send){
 let inflight=false,pending;
 const pump=async()=>{
  if(pending===undefined)return;
  const v=pending;pending=undefined;inflight=true;status('Syncing','busy');
  sending++;lastSend=Date.now();stopMirror();
  try{await send(v);status('Connected','ok');refreshMirror()}catch(e){status('Offline','bad')}
  sending--;lastSend=Date.now();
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
 ['notes','tasks','timer','python','ask'].forEach(n=>$('#v-'+n).classList.toggle('hidden',n!==name));
 if(!tell)return;
 if(name==='notes'){pushNotes(notes.value);notes.focus()}
 if(name==='tasks'){pushTasks(tasks);$('#newTask').focus()}
 if(name==='ask'){q.focus();if(!key.value)$('#pAsk').open=true}
 if(name==='python'){code.focus();if(pyLast)pushPy(pyLast)}
}
$$('.tab').forEach(b=>b.onclick=()=>showTab(b.dataset.tab,true));

// ---------- Notes ----------
const notes=$('#notes');
function wordCount(){const n=notes.value.trim()?notes.value.trim().split(/\s+/).length:0;$('#notesWords').textContent=n+(n===1?' word':' words')}
notes.addEventListener('input',()=>{ls.set('x4notes',notes.value);pushNotes(notes.value);wordCount()});
$('#notesClear').onclick=()=>{notes.value='';ls.set('x4notes','');pushNotes('');wordCount();notes.focus()};

// ---------- Saved notes ----------
// Save keeps the page in the reader's saved notes; a saved note that is open
// keeps following the page. New note and opening another one keep the page first.
let noteRev=null,noteSig=null;
function paintSaved(d){
 const list=d.notes||[],box=$('#savedNotes');
 $('#noteState').textContent=d.current?(d.saved?'In saved notes':'Saving'):'Not in saved notes';
 $('#noteSave').disabled=!!d.current;
 box.classList.toggle('hidden',!list.length);
 box.innerHTML=list.map(n=>'<div class="saved-row'+(n.id===d.current?' on':'')+'"><button class="link t" data-open="'+n.id+'">'+esc(n.title||'Empty note')+'</button><span>'+(n.id===d.current?'Open now':n.updated?new Date(n.updated*1000).toLocaleDateString(undefined,{month:'short',day:'numeric'}):'')+'</span><button class="link" data-del="'+n.id+'">Delete</button></div>').join('');
}
async function pullNote(){try{notes.value=await (await api('/text')).text();ls.set('x4notes',notes.value);wordCount()}catch(e){}}
async function pullSaved(){try{paintSaved(await (await api('/notes')).json())}catch(e){}}
async function noteCmd(path){
 try{const d=await (await api(path,{method:'POST'})).json();noteRev=d.rev;await pullNote();paintSaved(d);refreshMirror()}
 catch(e){status(/ 507$/.test(e.message)?'Saved notes are full':'Offline','bad')}
}
$('#noteSave').onclick=()=>noteCmd('/notes/save');
$('#noteNew').onclick=()=>noteCmd('/notes/new').then(()=>notes.focus());
$('#savedNotes').onclick=e=>{
 const b=e.target.closest('button');if(!b)return;
 if(b.dataset.open){noteCmd('/notes/open?id='+b.dataset.open);return}
 if(b.dataset.armed){noteCmd('/notes/delete?id='+b.dataset.del);return}
 b.dataset.armed='1';b.textContent='Confirm';
 setTimeout(()=>{if(b.isConnected){delete b.dataset.armed;b.textContent='Delete'}},3500);
};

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
// What the reader's tab bar and menu hold. Each list is sent whole.
const ITEMS=[['notes','Notes'],['tasks','Tasks'],['timer','Timer'],['draw','Draw',s=>s.touch&&s.touch.present],['light','Light',s=>s.light&&s.light.present],
 ['size','Text size'],['refresh','Full refresh'],['address','Address'],['touchtest','Touch test',s=>s.touch&&s.touch.present],['off','Turn off']];
const VIEWS=['notes','tasks','timer','draw'];
let layout={tabs:[],menu:[]};
function paintLayout(s){
 layout={tabs:s.tabs||[],menu:s.menu||[]};
 const fill=(el,key,only)=>{el.innerHTML='';ITEMS.filter(([k,,ok])=>(!only||only.includes(k))&&(!ok||ok(s))).forEach(([k,label])=>{
  const b=document.createElement('button');b.type='button';b.textContent=label;b.classList.toggle('on',layout[key].includes(k));
  b.setAttribute('aria-pressed',layout[key].includes(k));
  b.onclick=()=>{const l=layout[key].includes(k)?layout[key].filter(x=>x!==k):[...layout[key],k];setStyle({[key]:l})};
  el.appendChild(b)})};
 fill($('#tabsSel'),'tabs',VIEWS);fill($('#menuSel'),'menu');
}
function paint(s){
 $$('#font button').forEach(b=>b.classList.toggle('on',b.dataset.v===s.font));
 $$('#size button').forEach(b=>b.classList.toggle('on',b.dataset.v===s.size));
 $('#center').checked=!!s.center;$('#invert').checked=!!s.invert;$('#statusBar').checked=s.statusBar!==false;$('#nav').checked=s.nav!==false;$('#quick').checked=s.quick!==false;
 $('#navRow').classList.toggle('hidden',!(s.touch&&s.touch.present));
 $('#layoutBox').classList.toggle('hidden',!(s.touch&&s.touch.present&&Array.isArray(s.menu)));
 if(Array.isArray(s.menu))paintLayout(s);
 // The writing area previews the reader's font family.
 [notes,q].forEach(el=>{el.classList.toggle('f-sans',s.font==='sans');el.classList.toggle('f-mono',s.font==='mono')});
}
async function setStyle(patch){try{const r=await json('/style',patch);showStatus(await r.json());refreshMirror()}catch(e){status('Offline','bad')}}
$$('#font button').forEach(b=>b.onclick=()=>setStyle({font:b.dataset.v}));
$$('#size button').forEach(b=>b.onclick=()=>setStyle({size:b.dataset.v}));
['center','invert','statusBar','nav','quick'].forEach(id=>$('#'+id).onchange=e=>setStyle({[id]:e.target.checked}));

// ---------- Device ----------
function confirmBtn(btn,label,action){
 let timer;
 btn.onclick=()=>{
  if(btn.classList.contains('armed')){clearTimeout(timer);btn.classList.remove('armed');btn.textContent=label;action();return}
  btn.classList.add('armed');btn.textContent='Confirm';
  timer=setTimeout(()=>{btn.classList.remove('armed');btn.textContent=label},3500);
 };
}
$('#full').onclick=()=>api('/refresh',{method:'POST'}).then(refreshMirror).catch(()=>status('Offline','bad'));
$('#infoScreen').onclick=()=>json('/view',{view:'info'}).then(refreshMirror).catch(()=>{});
// Frontlight
const warmName=w=>w<=15?'Cool':w>=85?'Warm':w<45?'Cool-ish':w>55?'Warm-ish':'Neutral';
const pushLight=channel(o=>json('/light',o).then(r=>r.json()).then(showStatus));
$('#lon').onchange=e=>pushLight({on:e.target.checked});
$('#lbri').oninput=e=>{$('#lbriV').textContent=e.target.value+'%';$('#lon').checked=true;pushLight({brightness:+e.target.value})};
$('#lwarm').oninput=e=>{$('#lwarmV').textContent=warmName(+e.target.value);pushLight({warmth:+e.target.value})};
function paintLight(L){
 $('#pLight').classList.toggle('hidden',!L.present);
 if(!L.present)return;
 $('#lon').checked=!!L.on;
 if(document.activeElement!==$('#lbri')){$('#lbri').value=L.brightness;$('#lbriV').textContent=L.on?L.brightness+'%':'Off'}
 if(document.activeElement!==$('#lwarm')){$('#lwarm').value=L.warmth;$('#lwarmV').textContent=warmName(L.warmth)}
}
$('#ble').onchange=e=>json('/ble',{on:e.target.checked}).then(r=>r.json()).then(showStatus).catch(()=>status('Offline','bad'));
$('#twake').onchange=e=>json('/touch',{wake:e.target.checked}).then(r=>r.json()).then(showStatus).catch(()=>status('Offline','bad'));
$('#ttest').onclick=()=>json('/touch',{test:true}).then(refreshMirror).catch(()=>status('Offline','bad'));
// Drawing: open it on the reader, save it as a PNG, or clear it (Undo on the reader brings it back).
const sketchCmd=o=>json('/sketch',o).then(r=>r.json()).then(s=>{showStatus(s);refreshMirror()}).catch(()=>status('Offline','bad'));
$('#dOpen').onclick=()=>sketchCmd({open:true});
$('#dSave').onclick=async()=>{
 try{
  const url=URL.createObjectURL(await (await api('/sketch.bmp',{cache:'no-store'})).blob());
  const img=new Image();await new Promise((ok,bad)=>{img.onload=ok;img.onerror=bad;img.src=url});
  const c=document.createElement('canvas');c.width=img.naturalWidth;c.height=img.naturalHeight;c.getContext('2d').drawImage(img,0,0);
  URL.revokeObjectURL(url);
  c.toBlob(p=>{const a=document.createElement('a');a.href=URL.createObjectURL(p);a.download='x4pro-drawing.png';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),5000)},'image/png');
 }catch(e){status('Offline','bad')}
};
confirmBtn($('#dClear'),'Clear drawing',()=>sketchCmd({clear:true}));
confirmBtn($('#off2'),'Turn off',async()=>{try{await api('/power/off',{method:'POST'})}catch(e){}$('#off').classList.remove('hidden')});
confirmBtn($('#wifi'),'Reset Wi-Fi',async()=>{try{await api('/reset-wifi')}catch(e){}status('Restarting','busy')});

const MODE={notes:'Notes',todo:'Tasks',answer:'Answer',terminal:'Terminal',waiting:'Info',timer:'Timer',menu:'Menu',touchtest:'Touch test',light:'Light',notelist:'All notes',sketch:'Draw',menuedit:'Edit menu'};
// Changes made by touching the reader: pull them into the page.
let lastRev=null,lastTodosRev=null;
async function pullTasks(){
 if(list.contains(document.activeElement)){setTimeout(pullTasks,2000);return}
 try{const d=await (await api('/todos')).json();if(Array.isArray(d)){tasks=d;ls.set('x4tasks',JSON.stringify(tasks));renderTasks()}}catch(e){}
}
function esc(v){return String(v).replace(/&/g,'&amp;').replace(/</g,'&lt;')}
function showStatus(s){
 paint(s);
 if(lastTodosRev!==null&&s.todosRev!==lastTodosRev)pullTasks();
 if(lastRev!==null&&s.rev!==lastRev)refreshMirror();
 lastRev=s.rev;lastTodosRev=s.todosRev;
 // The page was swapped for another note on the reader or from the phone: follow it.
 const nt=s.note||{},nsig=[nt.id,nt.rev,nt.saved,nt.count].join();
 if(nsig!==noteSig){if(noteRev!==null&&nt.rev!==noteRev)pullNote();noteRev=nt.rev;noteSig=nsig;pullSaved()}
 paintLight(s.light||{});
 const t=s.touch||{};
 $('#touchBox').classList.toggle('hidden',!t.present);
 $('#twake').checked=!!t.wake;
 const bl=s.ble||{};
 $('#bleBox').classList.toggle('hidden',!bl.available);
 $('#ble').checked=!!bl.on;
 $('#bleState').textContent=bl.on?(bl.connected?'Connected. ':'On, waiting for a phone. '):'';
 $('#host').textContent=s.host||'x4pro.local';
 $('#mirrorMode').textContent=MODE[s.mode]||s.mode||'-';
 setTimerState(s.timer);
 const b=s.battery||{};
 if(b.known){
  $('#bat').classList.remove('hidden');$('#batSep').classList.remove('hidden');
  $('#batFill').setAttribute('width',(23*b.pct/100).toFixed(1));
  $('#batFill').classList.toggle('hidden',!!b.charging);
  $('#batBolt').classList.toggle('hidden',!b.charging);
  $('#batPct').textContent=b.pct+'%';
 }
 const sig=s.rssi>-60?'Strong':s.rssi>-72?'Good':'Weak';
 const rows=[
  ['Address','http://'+s.host+' · '+s.ip],
  ['Battery',b.known?(b.pct+'%'+(b.charging?', charging':'')):'Unknown'],
  ['Wi-Fi',sig+' ('+s.rssi+' dBm)'],
  ['Screen',s.controller+(t.present?', touch':'')],
  ['Clock',s.time&&s.time.valid?'Set':'Not set'],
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

// ---------- Ask: Claude or OpenRouter (browser-direct, user's own key) ----------
const q=$('#q'),a=$('#a'),key=$('#key'),model=$('#model'),web=$('#web'),city=$('#city'),orModel=$('#orModel');
let provider=ls.get('x4provider')==='openrouter'?'openrouter':'anthropic';
const KEYS={anthropic:'x4key',openrouter:'x4orkey'};
const NOTES={
 anthropic:'Your key stays in this browser and is only sent to api.anthropic.com. Web search costs about $0.01 per search.',
 openrouter:'Your key stays in this browser and is only sent to openrouter.ai. Pick any model on OpenRouter; web search is billed by OpenRouter per search.'};
let orLoaded=false;
async function loadOrModels(){
 // Public list, so the box can suggest every model OpenRouter has.
 if(orLoaded)return;orLoaded=true;
 try{const d=await (await fetch('https://openrouter.ai/api/v1/models')).json();
  const dl=$('#orModels');dl.innerHTML='';
  (d.data||[]).map(m=>m.id).sort().forEach(id=>{const o=document.createElement('option');o.value=id;dl.appendChild(o)});
 }catch(e){orLoaded=false}
}
function paintProvider(){
 $$('#provider button').forEach(b=>b.classList.toggle('on',b.dataset.v===provider));
 $('#modelA').classList.toggle('hidden',provider!=='anthropic');
 $('#modelO').classList.toggle('hidden',provider!=='openrouter');
 key.value=ls.get(KEYS[provider])||'';
 key.placeholder=provider==='openrouter'?'sk-or-...':'sk-ant-...';
 $('#aiNote').textContent=NOTES[provider];
 q.placeholder=provider==='openrouter'?'Ask anything (via OpenRouter)...':'Ask Claude anything...';
 if(provider==='openrouter')loadOrModels();
}
$$('#provider button').forEach(b=>b.onclick=()=>{provider=b.dataset.v;ls.set('x4provider',provider);paintProvider()});
orModel.value=ls.get('x4ormodel')||'openrouter/auto';
orModel.onchange=()=>ls.set('x4ormodel',orModel.value.trim()||'openrouter/auto');
key.value=ls.get('x4key')||'';model.value=ls.get('x4model')||'claude-haiku-5-5';
web.checked=ls.get('x4web')!=='0';city.value=ls.get('x4city')||'';
key.onchange=()=>ls.set(KEYS[provider],key.value.trim());model.onchange=()=>ls.set('x4model',model.value);
paintProvider();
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
// OpenRouter: OpenAI-style chat completions; web search is its openrouter:web_search server tool.
function orBody(content){
 const b={model:orModel.value.trim()||'openrouter/auto',max_tokens:1024,stream:true,
  messages:[{role:'system',content:systemPrompt()},{role:'user',content}]};
 if(web.checked){
  const p={max_results:3,max_uses:3},loc={type:'approximate'};
  if(TZ)loc.timezone=TZ;
  const c=city.value.trim();
  if(c){const x=c.split(',').map(y=>y.trim());loc.city=x[0];if(x[1]&&x[1].length===2)loc.region=x[1].toUpperCase()}
  if(loc.timezone||loc.city)p.user_location=loc;
  b.tools=[{type:'openrouter:web_search',parameters:p}];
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
  const or=provider==='openrouter';
  const orFetch=body=>fetch('https://openrouter.ai/api/v1/chat/completions',{method:'POST',headers:{
     'Content-Type':'application/json','Authorization':'Bearer '+k},body:JSON.stringify(body)});
  let r=or
   ?await orFetch(orBody(content))
   :await fetch('https://api.anthropic.com/v1/messages',{method:'POST',headers:{
     'content-type':'application/json','x-api-key':k,'anthropic-version':'2023-06-01',
     'anthropic-dangerous-direct-browser-access':'true'},body:JSON.stringify(requestBody(content))});
  if(or&&!r.ok&&web.checked){
   // Some OpenRouter models can't use tools: try once more without web search.
   let m='';try{m=(await r.clone().json()).error.message||''}catch(e){}
   if(/tool/i.test(m)){const b=orBody(content);delete b.tools;r=await orFetch(b)}
  }
  if(!r.ok){let m=r.status+'';try{m=(await r.json()).error.message}catch(e){};throw new Error(m)}
  const rd=r.body.getReader(),dec=new TextDecoder();let buf='';
  while(true){
   const {done,value}=await rd.read();if(done)break;
   buf+=dec.decode(value,{stream:true});
   let i;while((i=buf.indexOf('\n'))>=0){
    const line=buf.slice(0,i).trim();buf=buf.slice(i+1);
    if(!line.startsWith('data:'))continue;  // also skips OpenRouter's ': OPENROUTER PROCESSING' keep-alives
    const data=line.slice(5).trim();
    if(data==='[DONE]')continue;
    let ev;try{ev=JSON.parse(data)}catch(e){continue}
    if(or){
     if(ev.error)throw new Error(ev.error.message||'stream error');
     const d=ev.choices&&ev.choices[0]&&ev.choices[0].delta;
     if(d&&d.content){
      answer+=d.content;a.textContent=plain(answer);
      const now=Date.now();if(now-last>250){last=now;show()}
     }
     continue;
    }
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

// ---------- Timer (runs on the reader) ----------
let tState=null,tAt=0;
const fmt=ms=>{let s=Math.ceil(ms/1000);const h=Math.floor(s/3600);s%=3600;const m=Math.floor(s/60),x=s%60;return (h?h+':'+String(m).padStart(2,'0'):m)+':'+String(x).padStart(2,'0')};
function timerLeft(){if(!tState||!tState.active)return 0;return tState.running?Math.max(0,tState.remainingMs-(Date.now()-tAt)):tState.remainingMs}
function paintTimer(){
 const t=tState,active=t&&t.active;
 $('#tCtl').classList.toggle('hidden',!active||t.finished);
 $('#tStart').classList.toggle('hidden',!!active&&!t.finished);
 if(!active){$('#tFace').textContent='0:00';$('#tBar').style.width='0';$('#tShowLabel').textContent='No timer running';$('#tSub').textContent='Pick a length. It counts down on the reader, even if you close this page.';return}
 const left=timerLeft();
 $('#tShowLabel').textContent=t.label||'Timer';
 $('#tFace').textContent=t.finished?"Time's up":fmt(left);
 $('#tBar').style.width=(t.totalMs?100*(t.totalMs-left)/t.totalMs:0)+'%';
 $('#tPause').textContent=t.running?'Pause':'Resume';
 $('#tSub').textContent=t.finished?'Done. Start another or press Right on the reader.':t.running?'Ends at '+new Date(Date.now()+left).toLocaleTimeString([], {hour:'numeric',minute:'2-digit'}):'Paused';
}
function setTimerState(t){tState=t||null;tAt=Date.now();paintTimer()}
async function timerCmd(body){try{const r=await json('/timer',body);showStatus(await r.json());refreshMirror()}catch(e){status('Offline','bad')}}
$$('.presets .btn').forEach(b=>b.onclick=()=>timerCmd({action:'start',seconds:b.dataset.m*60,label:$('#tLabel').value.trim()}));
$('#tForm').onsubmit=e=>{e.preventDefault();const m=parseFloat($('#tMin').value);if(m>0)timerCmd({action:'start',seconds:Math.round(m*60),label:$('#tLabel').value.trim()})};
$('#tPause').onclick=()=>timerCmd({action:tState&&tState.running?'pause':'resume'});
$('#tAdd').onclick=()=>timerCmd({action:'add',seconds:60});
$('#tCancel').onclick=()=>timerCmd({action:'cancel'});
setInterval(()=>{if(tState&&tState.active&&tState.running)paintTimer();if(tState&&tState.running&&timerLeft()===0)setTimeout(refreshStatus,800)},250);

// ---------- Python (Pyodide in this browser; output mirrored to the reader) ----------
const code=$('#code'),pyOut=$('#pyOut');let py=null,pyLoading=null,pyLast='';
code.value=ls.get('x4code')||"# Runs in your browser, shows on the reader\nfor i in range(1, 6):\n    print(i, '*' * i)";
// Editing that understands Python indentation (4 spaces per level).
const guides=$('#codeGuides');
function expandTabs(s,n){return s.split('\n').map(l=>{let o='';for(const ch of l)o+=ch==='\t'?' '.repeat(n-o.length%n):ch;return o}).join('\n')}
function paintGuides(){
 guides.innerHTML=code.value.split('\n').map(l=>{const lv=Math.floor(l.match(/^ */)[0].length/4);return '<i>    </i>'.repeat(lv)+esc(l.slice(lv*4))}).join('\n')+'\n ';
 guides.scrollTop=code.scrollTop;guides.scrollLeft=code.scrollLeft;
}
const lineStart=p=>code.value.lastIndexOf('\n',p-1)+1;
// Replace the selection, keeping the browser's undo history where it can.
function edit(t){
 const ok=t?document.execCommand('insertText',false,t):document.execCommand('delete');
 if(!ok){code.setRangeText(t,code.selectionStart,code.selectionEnd,'end');code.dispatchEvent(new Event('input'))}
}
function shiftLines(dir){
 const v=code.value,a=code.selectionStart,b=code.selectionEnd,s=lineStart(a);
 let e=b;if(e>a&&v[e-1]==='\n')e--;
 const nl=v.indexOf('\n',e),end=nl<0?v.length:nl;
 const rows=v.slice(s,end).split('\n');let first=0,total=0;
 const out=rows.map((l,i)=>{
  if(dir>0){if(!l.trim()&&rows.length>1)return l;if(!i)first=4;total+=4;return '    '+l}
  const n=Math.min(4,l.match(/^ */)[0].length);if(!i)first=-n;total-=n;return l.slice(n)});
 code.selectionStart=s;code.selectionEnd=end;edit(out.join('\n'));
 code.selectionStart=Math.max(s,a+first);code.selectionEnd=Math.max(s,b+total);
}
code.addEventListener('input',()=>{ls.set('x4code',code.value);paintGuides()});
code.addEventListener('scroll',()=>{guides.scrollTop=code.scrollTop;guides.scrollLeft=code.scrollLeft});
code.addEventListener('paste',e=>{const t=e.clipboardData&&e.clipboardData.getData('text');if(t&&t.includes('\t')){e.preventDefault();edit(expandTabs(t,4))}});
code.addEventListener('keydown',e=>{
 if(e.key==='Enter'&&(e.metaKey||e.ctrlKey)){e.preventDefault();runPy();return}
 if(e.isComposing||e.altKey)return;
 const v=code.value,a=code.selectionStart,b=code.selectionEnd;
 if(e.key==='Tab'){
  e.preventDefault();
  if(e.shiftKey||v.slice(a,b).includes('\n')){shiftLines(e.shiftKey?-1:1);return}
  edit(' '.repeat(4-(a-lineStart(a))%4));return;
 }
 if(e.key==='Enter'&&!e.shiftKey){
  // Keep the indentation, go one level in after a colon, and one out after return/pass/etc.
  e.preventDefault();
  const before=v.slice(lineStart(a),a);let ind=before.match(/^ */)[0].length;
  if(before.replace(/#.*$/,'').trimEnd().endsWith(':'))ind+=4;
  else if(/^\s*(return|pass|break|continue|raise)\b/.test(before))ind=Math.max(0,ind-4);
  edit('\n'+' '.repeat(ind));return;
 }
 if(e.key==='Backspace'&&a===b){
  // In the indentation, Backspace removes a whole level.
  const before=v.slice(lineStart(a),a);
  if(before.length>1&&/^ +$/.test(before)){e.preventDefault();code.selectionStart=a-((before.length-1)%4+1);edit('')}
 }
});
paintGuides();
// Like the Python prompt: >>> starts each top-level statement, ... continues one.
function echoCode(src){
 let depth=0,cont=false,deco=false;
 return expandTabs(src.replace(/\s+$/,''),4).split('\n').map((l,i)=>{
  const t=l.trim();
  const top=!i||(t&&!/^\s/.test(l)&&depth<=0&&!cont&&!deco&&!/^(else|elif|except|finally)\b|^[)\]}]/.test(t));
  const bare=t.replace(/(["'])(?:\\.|(?!\1).)*\1/g,'').replace(/#.*$/,'');
  for(const c of bare){if('([{'.includes(c))depth++;else if(')]}'.includes(c))depth--}
  cont=/\\$/.test(bare);if(t)deco=!/^\s/.test(l)&&t[0]==='@';
  return (top?'>>> ':'... ')+l}).join('\n');
}
const pushPy=channel(t=>api('/text?save=0&mono=1',{method:'POST',headers:{'Content-Type':'text/plain'},body:t.slice(-TAIL)}));
function loadPy(){
 if(pyLoading)return pyLoading;
 $('#pyStatus').textContent='Loading Python...';
 pyLoading=new Promise((res,rej)=>{
  const sc=document.createElement('script');
  sc.src='https://cdn.jsdelivr.net/pyodide/v0.26.4/full/pyodide.js';
  sc.onload=async()=>{try{py=await loadPyodide({indexURL:'https://cdn.jsdelivr.net/pyodide/v0.26.4/full/'});$('#pyStatus').textContent='Python '+py.version+' ready';res(py)}catch(e){rej(e)}};
  sc.onerror=()=>rej(new Error('Could not download Python. This tab needs internet.'));
  document.head.appendChild(sc);
 }).catch(e=>{pyLoading=null;$('#pyStatus').textContent=e.message;throw e});
 return pyLoading;
}
async function runPy(){
 const src=code.value;if(!src.trim())return;
 $('#pyRun').disabled=true;pyOut.textContent='';
 const echo=echoCode(src);
 let out='';
 try{
  await loadPy();
  py.setStdout({batched:s=>{out+=s+'\n'}});py.setStderr({batched:s=>{out+=s+'\n'}});
  const t0=performance.now();
  const r=await py.runPythonAsync(src);
  if(r!==undefined&&r!==null){out+=(r&&r.toString?r.toString():String(r))+'\n';if(r.destroy)r.destroy()}
  pyOut.textContent=out||'(no output)';
  $('#pyStatus').textContent='Ran in '+Math.round(performance.now()-t0)+' ms';
 }catch(e){
  const msg=String(e.message||e).trim().split('\n').slice(-3).join('\n');
  out+=msg+'\n';pyOut.innerHTML='';pyOut.append(out.slice(0,-msg.length-1));const sp=document.createElement('span');sp.className='err';sp.textContent=msg;pyOut.append(sp);
 }
 pyLast=echo+'\n'+(out?expandTabs(out,8):'(no output)\n');
 pushPy(pyLast);
 $('#pyRun').disabled=false;
}
$('#pyRun').onclick=runPy;
$('#pyClear').onclick=()=>{pyOut.textContent='';pyLast='';code.focus()};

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
 loadMirror();
 setInterval(loadMirror,30000);
 // Poll often enough that taps on the reader show up here within a few seconds.
 // Skip it while you're typing, so it never delays a send.
 setInterval(()=>{if(!document.hidden&&!sending&&Date.now()-lastSend>2000)refreshStatus()},3000);
})();
</script></body></html>)HTML";
