#pragma once

// The whole page is constant and sent straight from flash. Everything that
// changes comes from /api/status (handleStatus() in web_handlers.cpp).
static const char WEB_PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ESP32 PS/2 Adapter</title>
<style>
:root{--bg:#eef1f4;--panel:#fff;--line:#ccd4dd;--text:#1d2733;--muted:#667487;--accent:#184c9f;--accent2:#0b6f57;--danger:#9b1c1c}
*{box-sizing:border-box}
body{background:var(--bg);font-family:Arial,Helvetica,Sans-Serif;color:var(--text);margin:0 auto;padding:18px;line-height:1.35;max-width:1120px}
h1{font-size:1.55rem;margin:0 0 6px;color:#10233f}
h2{font-size:1.05rem;margin:22px 0 8px;color:#26384d;border-bottom:1px solid var(--line);padding-bottom:4px}
.topbar{display:flex;gap:10px;align-items:center;flex-wrap:wrap;margin:0 0 14px;color:var(--muted)}
.card{background:var(--panel);border:1px solid var(--line);border-radius:6px;padding:12px 14px;margin:8px 10px 8px 0;display:inline-block;min-width:280px;vertical-align:top;box-shadow:0 1px 2px rgba(20,30,45,.06)}
.wide{min-width:min(100%,420px);max-width:760px}
.controls{display:flex;gap:10px;flex-wrap:wrap;align-items:end;margin:10px 0}
label{display:inline-block;font-size:.9rem;color:#344255;font-weight:bold}
input,select,textarea{border:1px solid #aeb8c4;border-radius:5px;padding:6px 7px;font:inherit;background:#fff;color:var(--text)}
textarea{width:100%;max-width:680px}
input.num{width:86px}
button{background:var(--accent);color:#fff;border:none;padding:7px 13px;border-radius:5px;cursor:pointer;font-size:1rem}
button:hover{background:#123d81}
button.reboot{background:var(--danger)}
button.reboot:hover{background:#7f1717}
table{border-collapse:collapse;margin:8px 0;background:#fff;box-shadow:0 1px 2px rgba(20,30,45,.04)}
th,td{border:1px solid var(--line);padding:6px 10px;text-align:left;white-space:nowrap}
th{background:#dbe6f5;color:#10233f;font-weight:bold}
.none{color:var(--danger);font-weight:bold}
.ok{color:var(--accent2);font-weight:bold}
.hot{color:#b45a00;font-weight:bold}
.dim{color:var(--muted);font-size:.9rem;font-weight:normal}
a{color:var(--accent)}
[hidden]{display:none!important}
#rawlog{overflow-x:auto;padding-bottom:4px}
#message{position:sticky;top:0;padding:8px 12px;border-radius:5px;background:var(--danger);color:#fff}
@media(max-width:720px){body{padding:12px}.card{display:block;min-width:0;margin-right:0}.wide{min-width:0}table{font-size:.88rem}h1{font-size:1.3rem}}
</style></head><body>
<h1>ESP32 PS/2 Adapter &mdash; <span id="host"></span></h1>
<div id="message" role="alert" hidden></div>
<div class="topbar"><span>Uptime: <span id="uptime">&hellip;</span></span><a href="/config/">Config</a> <a href="/config/debug.html">Debug</a>
<form method="POST" action="/reboot" data-native onsubmit="return confirm('Reboot device?')"><button class="reboot" type="submit">Reboot</button></form></div>

<h2>USB Device</h2>
<div class="card" id="device"></div>
<table id="interfaces" hidden><thead><tr><th>Interface</th><th>Type</th><th>Class</th><th>Subclass</th><th>Protocol</th></tr></thead><tbody></tbody></table>

<h2>Send to PS/2 Ports</h2>
<div class="card wide"><b>Keyboard</b>
<form class="controls" method="POST" action="/ps2/keyboard/settings">
<label>Keyboard layout set on the PC<br><select name="layout" id="layout"><option value="us">US</option><option value="de">German</option></select></label>
<button type="submit">Save</button></form>
<form method="POST" action="/ps2/keyboard" data-clear>
<label style="width:100%">Text<br><textarea name="text" id="text" rows="3" required></textarea></label><br>
<button type="submit">Type Text</button></form>
<form class="controls" method="POST" action="/ps2/keyboard">
<label>Key<br><select name="key">
<option value="40">Enter</option><option value="41">Escape</option><option value="42">Backspace</option><option value="43">Tab</option><option value="44">Space</option><option value="57">Caps Lock</option>
<option value="82">Arrow Up</option><option value="81">Arrow Down</option><option value="80">Arrow Left</option><option value="79">Arrow Right</option>
<option value="73">Insert</option><option value="76">Delete</option><option value="74">Home</option><option value="77">End</option><option value="75">Page Up</option><option value="78">Page Down</option>
<option value="58">F1</option><option value="59">F2</option><option value="60">F3</option><option value="61">F4</option><option value="62">F5</option><option value="63">F6</option>
<option value="64">F7</option><option value="65">F8</option><option value="66">F9</option><option value="67">F10</option><option value="68">F11</option><option value="69">F12</option>
<option value="224">Left Ctrl</option><option value="225">Left Shift</option><option value="226">Left Alt</option><option value="228">Right Ctrl</option><option value="229">Right Shift</option><option value="230">Right Alt</option>
</select></label>
<label>Action<br><select name="action"><option value="tap">Tap</option><option value="down">Down</option><option value="up">Up</option></select></label>
<button type="submit">Send Key</button></form></div>

<div class="card wide"><b>Mouse</b>
<form class="controls" method="POST" action="/ps2/mouse"><input type="hidden" name="event" value="move">
<label>X<br><input class="num" type="number" name="dx" id="dx" value="0"></label>
<label>Y<br><input class="num" type="number" name="dy" id="dy" value="0"></label>
<label>Wheel<br><input class="num" type="number" name="wheel" id="wheel" value="0"></label>
<button type="submit">Move</button></form>
<div class="controls">
<form method="POST" action="/ps2/mouse"><input type="hidden" name="event" value="move"><input type="hidden" name="dy" value="25"><button type="submit">Up</button></form>
<form method="POST" action="/ps2/mouse"><input type="hidden" name="event" value="move"><input type="hidden" name="dx" value="-25"><button type="submit">Left</button></form>
<form method="POST" action="/ps2/mouse"><input type="hidden" name="event" value="move"><input type="hidden" name="dx" value="25"><button type="submit">Right</button></form>
<form method="POST" action="/ps2/mouse"><input type="hidden" name="event" value="move"><input type="hidden" name="dy" value="-25"><button type="submit">Down</button></form>
</div>
<form class="controls" method="POST" action="/ps2/mouse"><input type="hidden" name="event" value="button">
<label>Button<br><select name="button"><option value="left">Left</option><option value="right">Right</option><option value="middle">Middle</option></select></label>
<label>Action<br><select name="action"><option value="click">Click</option><option value="doubleclick">Double Click</option><option value="down">Down</option><option value="up">Up</option></select></label>
<button type="submit">Send Button</button></form></div>

<h2>Mouse Settings</h2>
<div class="card wide"><b>PS/2 Mouse Calibration</b><br>
<span class="dim" id="settings"></span>
<form class="controls" method="POST" action="/ps2/mouse/settings">
<label>Speed %<br><input class="num" type="number" name="speedPercent" id="speed" required></label>
<label>Clock half us<br><input class="num" type="number" name="clockHalf" id="clock" required></label>
<label>Byte gap us<br><input class="num" type="number" name="byteInterval" id="gap" required></label>
<button type="submit">Save</button></form></div>

<div class="card" style="max-width:800px"><b>Mouse response curve</b>
<p>Drag the points vertically or enter gains below. The curve multiplies Speed %. Wheel movement is unchanged.</p>
<label><input type="checkbox" id="curveEnabled"> Enable curve</label>
<div style="display:flex;gap:8px;flex-wrap:wrap;margin:12px 0">
<button type="button" id="curveLinear">Linear</button><button type="button" id="curveFine">Fine control</button><button type="button" id="curveReset">Reset editor</button></div>
<svg id="curvePlot" viewBox="0 0 700 300" role="img" aria-label="Mouse speed in counts per second versus gain" style="width:100%;background:#f5f8fc;touch-action:none;border-radius:8px"></svg>
<div id="curveInputs" style="display:flex;gap:12px;flex-wrap:wrap"></div>
<p>The speed axis (USB counts/s) uses compressed spacing. Gain is interpolated linearly in speed; above the last point its gain applies.</p>
<button type="button" id="curveTest">Test (RAM)</button> <button type="button" id="curveSave">Save</button>
<p id="curveStatus" role="status">Editor changes apply only after Test or Save. Reset editor restores values from page load.</p></div>

<div id="activity" hidden><h2>Activity</h2>
<div class="card" id="keyboardCard"><b>Keyboard</b><div id="keyboard"></div></div>
<div class="card"><b>PS/2 timing since boot</b><div id="timing"></div>
<span class="dim">Queue excludes the packet currently sending. Times start at PS/2 enqueue; USB and mouse sampling latency are excluded. Total time is recorded after transmission.</span></div>
<div class="card" id="mouseCard"><b>Mouse</b><div id="mouse"></div></div></div>

<h2>USB HID Descriptor</h2>
<p id="descInfo"></p>
<div id="desc" hidden><textarea readonly rows="4" id="descHex" style="max-width:none;font-family:monospace;font-size:.85em"></textarea>
<p class="dim">Paste the hex bytes into <a href="https://eleccelerator.com/usbdescreqparser/" target="_blank" rel="noopener">eleccelerator.com/usbdescreqparser</a> to decode field layout.</p></div>

<h2>USB Mouse Raw Data <label style="font-weight:normal;margin-left:8px"><input type="checkbox" id="rawChk"> Show raw reports</label></h2>
<div id="rawlog" hidden><table><thead><tr><th>Age</th><th>Len</th><th>Data</th><th>lib&nbsp;x</th><th>lib&nbsp;y</th><th>lib&nbsp;w</th><th>lib&nbsp;btn</th><th>decoded&nbsp;btn</th></tr></thead><tbody></tbody></table></div>

<script>
'use strict';
const $=id=>document.getElementById(id);
// Text always goes through textContent: device names come from USB descriptors.
function node(tag,text,cls){const n=document.createElement(tag);n.textContent=text;if(cls)n.className=cls;return n;}
// Each line is a list of plain strings and [text, class] pairs.
function lines(target,list){$(target).replaceChildren(...list.map(parts=>{const d=document.createElement('div');d.append(...parts.map(p=>Array.isArray(p)?node('span',...p):p));return d;}));}
function rows(table,list){$(table).querySelector('tbody').replaceChildren(...list.map(cells=>{const r=document.createElement('tr');r.append(...cells.map(c=>node('td',c)));return r;}));}
const hex=v=>'0x'+v.toString(16).toUpperCase().padStart(2,'0');
const ago=ms=>{const s=Math.floor(ms/1000);return s<60?s+'s ago':s<3600?Math.floor(s/60)+'m '+s%60+'s ago':Math.floor(s/3600)+'h ago';};
function message(text){$('message').textContent=text;$('message').hidden=!text;}

function interfaceType(i){
  if(i.cls===3)return i.proto===1?'HID Keyboard':i.proto===2?'HID Mouse':i.sub===1?'HID Boot Device':'HID Device';
  return {2:'Communications (CDC)',8:'Mass Storage',9:'USB Hub'}[i.cls]||'Class '+hex(i.cls);
}
function showDevice(s){
  const connected=s.connected;
  if(!connected)lines('device',[[['No USB device connected','none']]]);
  else{const d=s.device,l=[];
    if(d.vid)l.push([['0x'+d.vid.toString(16).toUpperCase().padStart(4,'0')+' / 0x'+d.pid.toString(16).toUpperCase().padStart(4,'0'),'ok']]);
    if(d.product)l.push([d.product,...(d.manufacturer?[[' by '+d.manufacturer,'dim']]:[])]);
    if(!l.length)l.push(['Connected']);
    lines('device',l);}
  $('interfaces').hidden=!connected;
  rows('interfaces',s.interfaces.map(i=>[i.number,interfaceType(i),hex(i.cls),hex(i.sub),hex(i.proto)]));
}
function showActivity(s){
  $('activity').hidden=!s.connected;
  $('keyboardCard').hidden=!s.hasKeyboard;$('mouseCard').hidden=!s.hasMouse;
  const k=s.key;
  lines('keyboard',k.age<0?[[['No key press yet','none']]]:[['Last key: ',['keycode '+k.code,'ok'],[' \u2014 '+ago(k.age),'dim']],[['Total presses: '+k.total,'dim']]]);
  lines('timing',[['Keyboard',s.timing.keyboard],['Mouse',s.timing.mouse]].map(([n,t])=>[n+': sent '+t.sent+', dropped '+t.dropped+', queued '+t.pending+', max queue '+(t.maxQueueUs/1000).toFixed(2)+' ms, max enqueue-to-send '+(t.maxTotalUs/1000).toFixed(2)+' ms']));
  const p=s.ps2,m=s.move,b=s.button,l=[];
  if(p.rate)l.push([['PS/2 sample rate: '+p.rate+' Hz ('+p.interval+' ms)','dim']]);
  l.push([['PS/2 click timing: down '+p.clickMs+' ms, double gap '+p.doubleGapMs+' ms','dim']]);
  l.push([['PS/2 resolution: '+(1<<p.resolution)+' count/mm, scaling: '+(p.scale?'2:1':'1:1')+', mode: '+(['remote','stream','wrap'][p.mode]||'?')+', reporting: '+(p.reporting?'on':'off'),'dim']]);
  l.push([['Adapter speed: '+s.settings.speed+'%','dim']]);
  l.push([['PS/2 device ID: '+p.id+' \u2014 wheel mode: '+(p.id?'enabled':'not negotiated'),'dim']]);
  l.push([['USB decoded wheel total (signed): '+m.totalWheel,'dim']]);
  if(m.age<0)l.push([['No movement yet','none']]);
  else l.push(['Move: ',['dx='+m.x+' dy='+m.y+(m.wheel?' wheel='+m.wheel:''),'ok'],[' \u2014 '+ago(m.age),'dim']],
    [['PS/2 sent: dx='+m.ps2X+' dy='+m.ps2Y,'dim']],[['Cumulative: dx='+m.totalX+' dy='+m.totalY,'dim']],
    [['PS/2 cumulative: dx='+m.totalPs2X+' dy='+m.totalPs2Y,'dim']],[['Total moves: '+m.count,'dim']]);
  if(b.age<0)l.push([['No button event yet','none']]);
  else{l.push(['Button: ',[b.text,'ok'],[' \u2014 '+ago(b.age),'dim']],[['Total clicks: '+b.clicks,'dim']]);
    if(b.interval)l.push([['Last same-button click interval: '+b.interval+' ms','dim']]);}
  if(b.doubleAge<0)l.push([['No double-click yet','none']]);
  else l.push(['Double-click: ',[b.doubleText,b.doubleAge<3000?'hot':'ok'],[' \u2014 '+ago(b.doubleAge)+', interval '+b.interval+' ms, total '+b.doubles,'dim']]);
  lines('mouse',l);
}
let descRevision=-1;
function showDescriptor(d){
  $('descInfo').textContent=d.valid?'Interface: '+d.iface+', SubClass: '+hex(d.sub)+', Protocol: '+hex(d.proto)+', Len: '+d.length:'No device connected (or descriptor not yet received).';
  $('desc').hidden=!d.valid;
  if(!d.valid)descRevision=d.revision;
  else if(d.hex!==undefined){$('descHex').value=d.hex.replace(/(..)/g,'$1 ').replace(/((?:.. ){16})/g,'$1\n').replace(/ (\n|$)/g,'$1').trim();descRevision=d.revision;}
}
function showRaw(raw){if(raw)rows('rawlog',raw.map(r=>[ago(r.age),r.length,r.data.replace(/(..)(?=.)/g,'$1 '),r.x,r.y,r.wheel,hex(r.buttons),hex(r.decoded)]));}

function setLimits(limits){
  for(const [id,[min,max]] of Object.entries(limits.inputs)){$(id).min=min;$(id).max=max;}
  $('text').maxLength=limits.textBytes;
}
let loaded=false,wantedRevision=-1;
function show(s){
  $('host').textContent=s.host;
  const u=Math.floor(s.uptime/1000);
  $('uptime').textContent=Math.floor(u/3600)+'h '+Math.floor(u/60)%60+'m '+u%60+'s';
  $('settings').textContent='Current speed: '+s.settings.speed+'%, clock half: '+s.settings.clock+' us, byte gap: '+s.settings.gap+' us';
  // Form fields are only filled once, so that polling never overwrites input.
  if(!loaded){loaded=true;setLimits(s.limits);$('layout').value=s.layout;$('speed').value=s.settings.speed;$('clock').value=s.settings.clock;$('gap').value=s.settings.gap;startCurveEditor(s.curve,s.limits.gain);}
  showDevice(s);showActivity(s);showDescriptor(s.descriptor);showRaw(s.raw);
  wantedRevision=s.descriptor.revision;
}
let polling=false,offline=false;
async function poll(){
  if(polling||document.hidden)return;
  polling=true;
  try{
    const q=new URLSearchParams();
    if(descRevision!==wantedRevision||!loaded)q.set('descriptor','1');
    if($('rawChk').checked)q.set('raw','1');
    const r=await fetch('/api/status?'+q,{signal:AbortSignal.timeout(5000)});
    if(!r.ok)throw Error('HTTP '+r.status);
    show(await r.json());
    if(offline){offline=false;message('');}
  }catch(e){offline=true;message('No connection to the adapter ('+e.message+')');}
  finally{polling=false;}
}

document.addEventListener('submit',async e=>{
  const form=e.target;
  if(e.defaultPrevented||form.hasAttribute('data-native'))return;
  e.preventDefault();
  try{
    // The handlers answer with a redirect to this page; no need to load it.
    const r=await fetch(form.action,{method:'POST',body:new URLSearchParams(new FormData(form)),redirect:'manual'});
    if(r.type!=='opaqueredirect'&&!r.ok)throw Error(await r.text()||'HTTP '+r.status);
    message('');
    if(form.hasAttribute('data-clear'))form.reset();
    poll();
  }catch(err){message('Error: '+err.message);}
});

const rawChk=$('rawChk');
rawChk.checked=localStorage.getItem('rawLog')==='true';
$('rawlog').hidden=!rawChk.checked;
rawChk.onchange=()=>{localStorage.setItem('rawLog',rawChk.checked);$('rawlog').hidden=!rawChk.checked;poll();};

function startCurveEditor(initial,[minGain,maxGain]){
  let gain=initial.gain.slice();const speeds=initial.speeds;
  const plot=$('curvePlot'),enabled=$('curveEnabled'),status=$('curveStatus');enabled.checked=initial.enabled;
  const ns='http://www.w3.org/2000/svg';
  function el(tag,attrs,text){const n=document.createElementNS(ns,tag);Object.entries(attrs).forEach(([k,v])=>n.setAttribute(k,v));if(text)n.textContent=text;plot.appendChild(n);return n;}
  const px=i=>65+i*145,py=g=>250-(g-minGain)/(maxGain-minGain)*220;
  const inputs=speeds.map((speed,i)=>{
    const label=node('label',speed+' counts/s'),input=document.createElement('input');
    input.type='number';input.min=minGain;input.max=maxGain;input.step='.05';input.style.width='90px';input.setAttribute('aria-label','Gain at '+speed+' counts per second');
    label.append(document.createElement('br'),input);$('curveInputs').append(label);
    input.addEventListener('change',()=>{const v=Number(input.value);if(!Number.isFinite(v)||v<minGain||v>maxGain){input.value=gain[i];return;}gain[i]=v;draw();dirty();});
    return input;});
  function dirty(){status.textContent='Changed in editor; press Test or Save to apply.';}
  function draw(){
    plot.replaceChildren();
    [minGain,1,2,maxGain].forEach(g=>{el('line',{x1:65,x2:645,y1:py(g),y2:py(g),stroke:'#cbd5e1'});el('text',{x:10,y:py(g)+5,fill:'#334155'},g+'x');});
    el('text',{x:65,y:18,fill:'#334155'},'Gain');
    speeds.forEach((s,i)=>el('text',{x:px(i),y:278,'text-anchor':'middle',fill:'#334155'},String(s)));
    el('polyline',{points:gain.map((g,i)=>px(i)+','+py(g)).join(' '),fill:'none',stroke:'#2059a5','stroke-width':3});
    gain.forEach((g,i)=>{el('circle',{cx:px(i),cy:py(g),r:9,fill:'#2059a5','data-point':i});inputs[i].value=g.toFixed(2);});
  }
  let drag=-1;
  plot.addEventListener('pointerdown',e=>{if(!e.target.hasAttribute('data-point'))return;drag=Number(e.target.getAttribute('data-point'));plot.setPointerCapture(e.pointerId);});
  plot.addEventListener('pointermove',e=>{if(drag<0)return;const p=new DOMPoint(e.clientX,e.clientY).matrixTransform(plot.getScreenCTM().inverse());gain[drag]=Math.round(Math.max(minGain,Math.min(maxGain,minGain+(250-p.y)*(maxGain-minGain)/220))*100)/100;draw();dirty();});
  ['pointerup','pointercancel','lostpointercapture'].forEach(event=>plot.addEventListener(event,()=>drag=-1));
  const preset=(values,on)=>{gain=values.slice();enabled.checked=on;draw();dirty();};
  $('curveLinear').onclick=()=>preset([1,1,1,1,1],true);
  $('curveFine').onclick=()=>preset([1.4,1.3,1.1,.9,.8],true);
  $('curveReset').onclick=()=>preset(initial.gain,initial.enabled);
  enabled.onchange=dirty;
  async function apply(action){
    const buttons=[$('curveTest'),$('curveSave')];buttons.forEach(b=>b.disabled=true);status.textContent='Applying...';
    try{const body=new URLSearchParams({action,enabled:enabled.checked?'1':'0'});gain.forEach((g,i)=>body.set('g'+i,g.toFixed(3)));
      const response=await fetch('/ps2/mouse/curve',{method:'POST',body});const text=await response.text();if(!response.ok)throw Error(text);status.textContent=text;
    }catch(e){status.textContent='Error: '+e.message;}finally{buttons.forEach(b=>b.disabled=false);}
  }
  $('curveTest').onclick=()=>apply('test');$('curveSave').onclick=()=>apply('save');draw();
}

poll();
setInterval(poll,2000);
document.addEventListener('visibilitychange',poll);
</script></body></html>
)HTML";
