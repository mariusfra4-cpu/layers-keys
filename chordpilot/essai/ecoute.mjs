// donne un MP3 à l'onglet Écoute dans la vraie fenêtre WebView2 et compare les accords trouvés à ceux qui sont joués
import fs from 'node:fs';
const b64=fs.readFileSync(new URL('ecoute.mp3',import.meta.url)).toString('base64');
const[,,U,K]=process.argv,api=async(m,p,b)=>(await fetch(U+p,{method:m,headers:{'X-Token':K},body:b===undefined?undefined:JSON.stringify(b)})).json();
const code=`(async()=>{ACT.ear();const t=performance.now();await hearFile(new File([Uint8Array.from(atob('${b64}'),c=>c.charCodeAt(0))],'essai.mp3'));const x=ec();if(!x)return'rien : '+$('toast').textContent;const s=Math.round(performance.now()-t);SON.muted=true;await ePlay(0);await new Promise(r=>setTimeout(r,1200));const son=Ec.on&&SON.currentTime>.3;eStop();return KEYS[x.key]+' '+x.ch.map(c=>relC(c.c,x.key)).join(' ')+' | son '+son+' | '+s+' ms'})()`;
await api('POST','/api/test/eval',`${code}.catch(e=>'erreur '+e).then(r=>api('POST','/api/test/out',r))`);
let r='';for(let i=0;i<120&&!r;i++){await new Promise(a=>setTimeout(a,500));r=await api('GET','/api/test/out')}
console.log(r||'pas de réponse');
