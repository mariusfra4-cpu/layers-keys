'use strict';
// Écoute : les parties du chant (intro, couplet, refrain, pont…). Le premier accord d'une partie porte son nom, dans c.p.
const epName=(c,n)=>{if(n)c.p=n;else delete c.p};
const epIdx=x=>x.ch.flatMap((c,i)=>c.p?[i]:[]),epEnd=(x,i)=>{for(let j=i+1;j<x.ch.length;j++)if(x.ch[j].p)return j-1;return x.ch.length-1};
// une partie peut commencer au milieu d'un accord tenu : l'accord est alors rejoué au début de la partie
function epSet(ch,P){for(const p of[...P].reverse()){const c=ch[p.i];if(!c)continue;if(p.t-c.t>.6&&c.e-p.t>.6){ch.splice(p.i+1,0,{...c,t:+p.t.toFixed(2),p:p.n});c.e=+p.t.toFixed(2)}else c.p=p.n}epFix({ch})}
// le premier accord du chant ouvre toujours la première partie
function epFix(x){if(!x.ch.length||x.ch[0].p)return;const i=x.ch.findIndex(c=>c.p);if(i>0){x.ch[0].p=x.ch[i].p;delete x.ch[i].p}}
const epWhole=(x,a,b)=>!!x.ch[a]?.p&&(b+1>=x.ch.length||!!x.ch[b+1].p);
function epCopy(x,a,b){const w=epWhole(x,a,b);return x.ch.slice(a,b+1).map(c=>{const q={...c};if(!w)delete q.p;return q})}
// enlever des accords : si la partie perd son premier accord, le suivant prend son nom
function epTake(x,a,n){const w=epWhole(x,a,a+n-1),L=x.ch.splice(a,n);if(!w){const l=L.filter(c=>c.p).at(-1),z=x.ch[a];if(l&&z&&!z.p)z.p=l.p;L.forEach(c=>delete c.p)}return L}
function epPut(x,at,L){const z=x.ch[at];if(L[0]?.p){if(z&&!z.p&&at)z.p=x.ch.slice(0,at).filter(c=>c.p).at(-1)?.p||'Partie'}else if(!at&&z?.p){L[0].p=z.p;delete z.p}x.ch.splice(at,0,...L)}
// ---------- montrer ----------
const epHead=(x,i)=>{const c=x.ch[i];if(!c.p)return'';const n=epEnd(x,i)-i+1;return`<div class="eph" data-ep="${i}"><button data-epp="${i}">${esc(c.p)}</button><span>${c.t!==undefined?mmss(c.t)+' · ':''}${n} accord${n>1?'s':''}</span><button data-epe="${i}">Modifier</button></div>`};
const epWave=x=>{const L=epIdx(x).filter(i=>x.ch[i].t!==undefined).map(i=>[i,Math.min(1,x.ch[i].t/x.dur)]).sort((a,b)=>a[1]-b[1]);return L.length?`<div class="epw">${L.map(([i,f],k)=>`<button data-ep="${i}" data-epp="${i}" style="left:${(f*100).toFixed(2)}%;width:${(((L[k+1]?.[1]??1)-f)*100).toFixed(2)}%">${esc(x.ch[i].p)}</button>`).join('')}</div>`:''};
// ---------- changer ----------
function epSel(i){const x=ec();Ec.a=i;Ec.b=epEnd(x,i);Ec.swap=false;draw();document.querySelector(`.eph[data-ep="${i}"]`)?.scrollIntoView({block:'start'})}
function epPlay(i){epSel(i);ePart(Ec.a,Ec.b)}
function epDlg(i){const x=ec(),c=x.ch[i],nw=!c.p;dialog(`<h2>${nw?'Commencer une partie ici':'Modifier la partie'}</h2><form><div class="chips epn">${['Intro','Couplet','Pré-refrain','Refrain','Pont','Tag','Fin'].map(n=>`<button type="button" data-n="${n}">${n}</button>`).join('')}</div><p><label for="epi">Nom de la partie</label><input id="epi" maxlength="40" required value="${esc(c.p||'')}"></p><div class="foot">${!nw&&i?'<button type="button" id="epm">Réunir avec la partie d\'avant</button>':''}<button type="button" data-x>Annuler</button><button class="pri">Valider</button></div></form>`);
 const f=$('epi');f.focus();f.select();dlg.querySelectorAll('[data-n]').forEach(b=>b.onclick=()=>{f.value=b.dataset.n;f.focus()});if($('epm'))$('epm').onclick=()=>{close();epJoin(i)};dlg.querySelector('form').onsubmit=e=>{e.preventDefault();const n=f.value.trim();if(!n)return;close();eEdit(q=>{if(i&&!q.ch.some(c=>c.p))q.ch[0].p='Intro';q.ch[i].p=n})}}
function epJoin(i){eEdit(q=>{delete q.ch[i].p});toast('Les deux parties sont réunies. Ctrl+Z pour annuler.')}
const epMenu=i=>[['Écouter cette partie',()=>epPlay(i)],['Renommer',()=>epDlg(i)],i>0&&['Réunir avec la partie d\'avant',()=>epJoin(i)],['Copier la partie',()=>{epSel(i);EA.copy()}],['Garder comme progression',()=>keepTech(i,epEnd(ec(),i))],['Supprimer la partie',()=>{epSel(i);EA.del();toast('Partie supprimée. Ctrl+Z pour annuler.')},'warn']];
document.addEventListener('click',e=>{const b=e.target.closest('[data-epp],[data-epe]');if(!b)return;b.blur();b.dataset.epe?epDlg(+b.dataset.epe):epPlay(+b.dataset.epp)});
// ---------- en live : les mêmes parties, dans le même ordre ----------
function epSections(x){const I=epIdx(x);if(!I.length)return null;return I.flatMap(i=>{const c=x.ch.slice(i,epEnd(x,i)+1).map(c=>relC(c.c,x.key)),L=c.map(parse),n=c.length;let l=2;for(;l<n;l++)if(n%l==0&&n/l<=32&&L.every((q,k)=>same(q,L[k%l])))break;if(l>=n)l=n;if(l<=100)return[{name:x.ch[i].p,reps:n/l,chords:c.slice(0,l)}];const o=[];for(let k=0;k<n;k+=64)o.push({name:x.ch[i].p+(k?' (suite)':''),reps:1,chords:c.slice(k,k+64)});return o})}
