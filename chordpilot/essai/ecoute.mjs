// donne un MP3 à l'onglet Écoute dans la vraie fenêtre WebView2 et compare les accords trouvés à ceux qui sont joués
import fs from 'node:fs';
const b64=fs.readFileSync(new URL('ecoute.mp3',import.meta.url)).toString('base64');
let T;for(let i=0;i<20&&!T;i++){try{T=(await(await fetch('http://127.0.0.1:9333/json')).json()).find(x=>x.type=='page')}catch{}if(!T)await new Promise(r=>setTimeout(r,500))}
if(!T)throw Error('fenêtre introuvable');
const w=new WebSocket(T.webSocketDebuggerUrl);await new Promise((a,b)=>{w.onopen=a;w.onerror=b});
const code=`(async()=>{ACT.ear();const t=performance.now();await hearFile(new File([Uint8Array.from(atob('${b64}'),c=>c.charCodeAt(0))],'essai.mp3'));const x=ec();if(!x)return'rien : '+$('toast').textContent;const s=Math.round(performance.now()-t);await ePlay(0);await new Promise(r=>setTimeout(r,1200));const son=Ec.on&&SON.currentTime>.3;eStop();return KEYS[x.key]+' '+x.ch.map(c=>relC(c.c,x.key)).join(' ')+' | son '+son+' | '+s+' ms'})()`;
const r=await new Promise(a=>{w.onmessage=m=>a(JSON.parse(m.data));w.send(JSON.stringify({id:1,method:'Runtime.evaluate',params:{expression:code,awaitPromise:true,returnByValue:true}}))});
console.log(r.result?.result?.value??JSON.stringify(r).slice(0,500));w.close();
