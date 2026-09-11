#pragma once

void handleMouseCurve(AsyncWebServerRequest *request) {
    const String action = postValue(request, "action");
    if (action != "test" && action != "save") {
        request->send(400, "text/plain", "Invalid action"); return;
    }
    MouseCurve curve;
    curve.enabled = postValue(request, "enabled") == "1";
    for (int i = 0; i < 5; ++i) {
        String name = "g" + String(i);
        String input = postValue(request, name.c_str());
        char *end = nullptr;
        float value = strtof(input.c_str(), &end);
        if (input.isEmpty() || end == input.c_str() || *end || !isfinite(value) || value < 0.25f || value > 3.0f) {
            request->send(400, "text/plain", "Gain must be between 0.25 and 3.00"); return;
        }
        curve.gain[i] = value;
    }
    MyEspUsbHost.SetMouseCurve(curve);
    if (action == "save" && !MyEspUsbHost.SaveMouseSettings()) {
        request->send(500, "text/plain", "Active in RAM, but saving failed"); return;
    }
    request->send(200, "text/plain", action == "save" ? "Saved and active" : "Active until restart; not saved");
}

String mouseCurveEditor() {
    const auto curve = MyEspUsbHost.GetMouseCurve();
    String html = R"CURVE(<div class='card' style='max-width:800px'><b>Mouse response curve</b>
<p>Drag the points vertically or enter gains below. The curve multiplies Speed %. Wheel movement is unchanged.</p>
<label><input type='checkbox' id='curveEnabled'> Enable curve</label>
<div style='display:flex;gap:8px;flex-wrap:wrap;margin:12px 0'>
<button type='button' id='curveLinear'>Linear</button><button type='button' id='curveFine'>Fine control</button>
<button type='button' id='curveReset'>Reset editor</button></div>
<svg id='curvePlot' viewBox='0 0 700 300' role='img' aria-label='Mouse speed in counts per second versus gain' style='width:100%;background:#f5f8fc;touch-action:none;border-radius:8px'></svg>
<div id='curveInputs' style='display:flex;gap:12px;flex-wrap:wrap'></div>
<p>Speed axis uses compressed spacing: 0, 100, 300, 1000, 3000 USB counts/s. Gain is interpolated linearly in speed; above 3000 the last gain applies.</p>
<button type='button' id='curveTest'>Test (RAM)</button> <button type='button' id='curveSave'>Save</button>
<p id='curveStatus' role='status'>Editor changes apply only after Test or Save. Reset editor restores values from page load.</p>
</div><script>(()=>{const initial=)CURVE";
    html += "{enabled:" + String(curve.enabled ? "true" : "false") + ",gain:[";
    for (int i = 0; i < 5; ++i) { if(i) html += ","; html += String(curve.gain[i], 3); }
    html += R"CURVE(]};let gain=initial.gain.slice();const speeds=[0,100,300,1000,3000];
const plot=document.getElementById('curvePlot'),enabled=document.getElementById('curveEnabled'),status=document.getElementById('curveStatus');enabled.checked=initial.enabled;
const ns='http://www.w3.org/2000/svg';function el(tag,attrs,text){const n=document.createElementNS(ns,tag);Object.entries(attrs).forEach(([k,v])=>n.setAttribute(k,v));if(text)n.textContent=text;plot.appendChild(n);return n;}
const px=i=>65+i*145,py=g=>250-(g-.25)/2.75*220;
const inputs=speeds.map((speed,i)=>{const label=document.createElement('label');label.textContent=speed+' counts/s';const input=document.createElement('input');input.type='number';input.min='.25';input.max='3';input.step='.05';input.style.width='90px';input.setAttribute('aria-label','Gain at '+speed+' counts per second');label.appendChild(document.createElement('br'));label.appendChild(input);document.getElementById('curveInputs').appendChild(label);input.addEventListener('change',()=>{const v=Number(input.value);if(!Number.isFinite(v)||v<.25||v>3){input.value=gain[i];return;}gain[i]=v;draw();dirty();});return input;});
function dirty(){status.textContent='Changed in editor; press Test or Save to apply.';}
function draw(){plot.replaceChildren();[.25,1,2,3].forEach(g=>{el('line',{x1:65,x2:645,y1:py(g),y2:py(g),stroke:'#cbd5e1'});el('text',{x:10,y:py(g)+5,fill:'#334155'},g+'x');});el('text',{x:65,y:18,fill:'#334155'},'Gain');speeds.forEach((s,i)=>el('text',{x:px(i),y:278,'text-anchor':'middle',fill:'#334155'},String(s)));el('polyline',{points:gain.map((g,i)=>px(i)+','+py(g)).join(' '),fill:'none',stroke:'#2059a5','stroke-width':3});gain.forEach((g,i)=>{el('circle',{cx:px(i),cy:py(g),r:9,fill:'#2059a5','data-point':i});inputs[i].value=g.toFixed(2);});}
let drag=-1;plot.addEventListener('pointerdown',e=>{if(!e.target.hasAttribute('data-point'))return;drag=Number(e.target.getAttribute('data-point'));plot.setPointerCapture(e.pointerId);});plot.addEventListener('pointermove',e=>{if(drag<0)return;const p=new DOMPoint(e.clientX,e.clientY).matrixTransform(plot.getScreenCTM().inverse());gain[drag]=Math.round(Math.max(.25,Math.min(3,.25+(250-p.y)*2.75/220))*100)/100;draw();dirty();});['pointerup','pointercancel','lostpointercapture'].forEach(event=>plot.addEventListener(event,()=>drag=-1));
document.getElementById('curveLinear').onclick=()=>{gain=[1,1,1,1,1];enabled.checked=true;draw();dirty();};document.getElementById('curveFine').onclick=()=>{gain=[1.4,1.3,1.1,.9,.8];enabled.checked=true;draw();dirty();};document.getElementById('curveReset').onclick=()=>{gain=initial.gain.slice();enabled.checked=initial.enabled;draw();dirty();};enabled.onchange=dirty;
async function apply(action){const buttons=['curveTest','curveSave'].map(id=>document.getElementById(id));buttons.forEach(b=>b.disabled=true);status.textContent='Applying...';try{const body=new URLSearchParams({action,enabled:enabled.checked?'1':'0'});gain.forEach((g,i)=>body.set('g'+i,g.toFixed(3)));const response=await fetch('/ps2/mouse/curve',{method:'POST',body});const message=await response.text();if(!response.ok)throw Error(message);status.textContent=message;}catch(e){status.textContent='Error: '+e.message;}finally{buttons.forEach(b=>b.disabled=false);}}
document.getElementById('curveTest').onclick=()=>apply('test');document.getElementById('curveSave').onclick=()=>apply('save');draw();})();</script>)CURVE";
    return html;
}
