'use strict';
// L'écran de la licence : copier le code, coller la clé, ou essayer 3 jours.
const $=i=>document.getElementById(i),T=location.hash.slice(1);
const api=async(m,u,b)=>{const r=await fetch(u,{method:m,headers:{'X-Token':T},body:b===undefined?undefined:JSON.stringify(b)});if(!r.ok)throw Error((await r.text()).trim());return r.json()};
const say=(t,ok)=>{$('msg').textContent=t;$('msg').className=ok?'ok':'no'},go=()=>setTimeout(()=>location.reload(),900);
api('GET','/api/licence').then(l=>{$('code').textContent=l.code;if(l.used){$('ess').hidden=true;$('es2').textContent='L\'essai de 3 jours est terminé sur cet ordinateur.'}}).catch(e=>say(e.message));
$('cop').onclick=async()=>{try{await navigator.clipboard.writeText($('code').textContent)}catch{const s=getSelection(),r=document.createRange();r.selectNodeContents($('code'));s.removeAllRanges();s.addRange(r);document.execCommand('copy')}say('Code copié. Envoie-le à JB Praise.',true)};
$('act').onclick=async()=>{try{await api('POST','/api/licence',$('cle').value);say('Logiciel activé. Merci !',true);go()}catch(e){say(e.message)}};
$('cle').onkeydown=e=>{if(e.key=='Enter'){e.preventDefault();$('act').click()}};
$('ess').onclick=async()=>{try{await api('POST','/api/licence/essai');say('C\'est parti pour 3 jours.',true);go()}catch(e){say(e.message)}};
