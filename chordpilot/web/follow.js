'use strict';
const $=i=>document.getElementById(i);let P={fr:false,rom:false},S=null,seen=Date.now(),es;
try{Object.assign(P,JSON.parse(localStorage.jbcp||'{}'))}catch{}
function draw(){let h;try{h=stageHTML(S,P)}catch{h=stageHTML(null,P)}$('stage').innerHTML=h;for(const i of['rom','fr']){$(i).className=P[i]?'on':'';$(i).setAttribute('aria-pressed',P[i])}}
for(const i of['rom','fr'])$(i).onclick=()=>{P[i]=!P[i];try{localStorage.jbcp=JSON.stringify(P)}catch{}draw()};
function link(){if(es)es.close();es=new EventSource('events');es.onmessage=e=>{seen=Date.now();$('off').hidden=true;const m=JSON.parse(e.data);if(m.t=='live'){S=m.v;draw()}};es.onerror=()=>{$('off').hidden=false}}
// téléphone sorti de veille ou Wi-Fi coupé : on se reconnecte sans attendre
setInterval(()=>{if(Date.now()-seen>9000){$('off').hidden=false;seen=Date.now();link()}},1000);
document.addEventListener('visibilitychange',()=>{if(!document.hidden)link()});
link();draw();
