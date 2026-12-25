'use strict';
// Jeu libre : chaque accord joué est retenu, la gamme est reconnue, la progression se garde.
// D.free.hist : les accords, notés par rapport à Do ; HK : la gamme de chacun.
const FR=()=>D.free||={auto:true,key:0,hist:[]},Hist=()=>FR().hist,progs=()=>D.progs||=[];let HK=[],lastRet=null,svh;
const cleanProgs=a=>(Array.isArray(a)?a:[]).slice(0,300).map(q=>({n:txt(q?.n,60,'Progression'),t:'',mine:true,k:int(q?.k,0,11,0),c:(Array.isArray(q?.c)?q.c:[]).filter(okChord).slice(0,64)})).filter(q=>q.c.length>1);
const cleanFree=f=>({auto:f?.auto!==false,key:int(f?.key,0,11,0),hist:(Array.isArray(f?.hist)?f.hist:[]).filter(okChord).slice(-300)});
const mvName=m=>m.mine?m.n:m.n+', '+m.t;
function reKey(){const H=Hist();if(!FR().auto){HK=H.map(()=>FR().key);return}HK=keysOf(H);if(HK.length)free.key=FR().key=HK.at(-1)}
// un accord qui se pose doigt après doigt, ou qui s'enrichit, compte pour un seul
function retain(d,n){const H=Hist(),t=performance.now(),abs=absC(str(d),free.key),set=[...new Set(n)],l=lastRet;if(d.x?.length||new Set(n.map(x=>x%12)).size<3)return;
 const grow=l&&H.length&&(t-l.t<320||l.n.every(x=>set.includes(x)))&&set.length>=l.n.length;
 if(grow)H[H.length-1]=abs;else if(H.at(-1)==abs){if(l)l.n=set;return}else if(l&&t-l.t<320&&set.length<l.n.length)return;else H.push(abs);
 if(H.length>1&&H.at(-1)==H.at(-2))H.pop();while(H.length>300){H.shift();if(Rec.h0)Rec.h0--}
 lastRet={t:grow?l.t:t,n:set};reKey();clearTimeout(svh);svh=setTimeout(save,2500)}
// gamme de la partition : celle qui revient le plus depuis le début de l'écriture
function recKey(){if(!FR().auto)return Rec.key;const c=HK.slice(Rec.h0);if(!c.length)return Rec.key;const n=new Map();for(const k of c)n.set(k,(n.get(k)||0)+1);return[...n].sort((a,b)=>b[1]-a[1])[0][0]}
const relH=()=>Hist().map((c,i)=>relC(c,HK[i]));
function histPanel(p){const R=relH(),C=R.map(parse),n=C.length;let end=0;const from=Math.max(0,n-64),h=[];for(let i=0;i<n;i++){const same=j=>HK[j]==HK[i],m=i>=end&&moveAt(C.map((c,j)=>same(j)?c:null),i);if(m)end=i+m.c.length-1;if(i<from)continue;if(i>from&&HK[i]!=HK[i-1])h.push(`<span class="hk">${keyName(HK[i],p)}</span>`);h.push(`<button class="hc ${i==n-1?'on':''}" data-h="${i}"><small>${m?esc(mvName(m)):''}</small><b>${degShort(C[i],p)}</b><span>${cname(C[i],HK[i],p)}</span></button>`)}
 return`<div class="glass hist"><div class="r"><b class="h f">${n?`Ta progression en ${keyName(free.key,p)}${n>1?` <span class="m">${n} accords retenus</span>`:''}`:'Ta progression'}</b><button data-hx="play" ${n?'':'disabled'}>Écouter</button><button data-hx="clear" ${n?'':'disabled'}>Effacer</button><button class="pri" data-hx="keep" ${n>1?'':'disabled'}>Garder</button></div><div class="hs" id="hs">${h.join('')||'<p class="m">Joue : chaque accord est retenu ici, avec son degré et sa gamme.</p>'}</div></div>`}
function histBind(){const e=$('hs');if(!e)return;e.scrollTop=e.scrollHeight;e.onclick=x=>{const b=x.target.closest('[data-h]');if(b){const i=+b.dataset.h;ring(relC(Hist()[i],HK[i]),HK[i])}};
 document.querySelectorAll('[data-hx]').forEach(b=>b.onclick=()=>{b.blur();const a=b.dataset.hx;if(a=='play'){const[s,l]=pickRange();playAbs(s,l)}else if(a=='clear'){const old=[...Hist()];FR().hist=[];lastRet=null;free.got=null;reKey();save();draw();toast('Effacé')}else keepDlg()})}
// ce qui vaut la peine d'être gardé : la boucle si ça tourne, sinon les derniers accords
function pickRange(){const H=Hist(),l=loopOf(H);return l||[Math.max(0,H.length-16),Math.min(16,H.length)]}
function playAbs(s,l){ringSeq(Hist().slice(s,s+l),0,i=>document.querySelectorAll('.hc').forEach(e=>e.classList.toggle('lit',i>=0&&+e.dataset.h==s+i)))}
function keepDlg(){const H=Hist(),p=P(),a=Math.max(0,H.length-48),[s,l]=pickRange(),on=new Set(Array.from({length:l},(_,i)=>s+i)),R=relH(),C=R.map(parse),loop=!!loopOf(H);let nm=null;for(let i=s;i<s+l&&!nm;i++){const m=moveAt(C,i);if(m&&!m.mine)nm=m.t}
 dialog(`<h2>Garder la progression en ${keyName(HK[s],p)}</h2><p class="m">${loop?'J\'ai reconnu la suite que tu répètes. ':''}Clique sur un accord pour l'enlever ou le remettre.</p><div class="hs kp">${H.slice(a).map((_,k)=>{const i=a+k;return`<button class="hc ${on.has(i)?'on':''}" data-k="${i}"><b>${degShort(C[i],p)}</b><span>${cname(C[i],HK[i],p)}</span></button>`}).join('')}</div><form><p><label for="kn">Nom</label><input id="kn" maxlength="60" required value="${esc(nm||'Ma progression '+(progs().length+1))}"></p><div class="foot"><button type="button" data-x>Annuler</button><button class="pri">Garder</button></div></form>`);
 dlg.querySelectorAll('[data-k]').forEach(b=>b.onclick=()=>{const i=+b.dataset.k;on.has(i)?on.delete(i):on.add(i);b.classList.toggle('on')});$('kn').select();
 dlg.querySelector('form').onsubmit=e=>{e.preventDefault();const I=[...on].sort((x,y)=>x-y);if(I.length<2)return toast('Choisis au moins deux accords.');
  // tous les degrés sont relus dans la gamme du premier accord gardé
  const k=HK[I[0]];progs().unshift({n:$('kn').value.trim()||'Ma progression',t:'',mine:true,k,c:I.map(i=>relC(H[i],k))});close();save();draw();toast('Gardée. Tu la retrouves dans Préparer, « Mes progressions ».')}}
const myProgs=(p,s)=>progs().length?`<h2>Mes progressions</h2>${progs().map((q,i)=>`<div class="mp"><button data-mp="${i}">${progTxt(q,p)}<small>${esc(q.n)}, jouée en ${keyName(q.k,p)}</small></button><button class="mx" data-md="${i}" aria-label="Supprimer ${esc(q.n)}">×</button></div>`).join('')}<div style="height:18px"></div>`:'';
function delProg(i){const q=progs()[i];dialog(`<h2>Supprimer « ${esc(q.n)} » ?</h2><div class="foot"><button data-x>Annuler</button><button class="warn" id="ok">Supprimer</button></div>`);$('ok').onclick=()=>{close();progs().splice(i,1);save();draw()}}
// ---------- le guide en jeu libre : seulement d'après ce que le musicien a planifié ----------
// on cherche dans ses chants et ses progressions gardées la suite la plus longue qui colle à ce qu'il vient de jouer
function planned(g){const R=relH().slice(-12).map(parse);if(!R.length||!same(R.at(-1),g))R.push(g);let best=null,bm=0;const see=(c,n,loop)=>{for(let j=0;j<c.length;j++){const x=j+1<c.length?c[j+1]:loop?c[0]:null;if(!x)continue;let m=0;while(m<R.length&&m<c.length){const i=j-m;if(i<0&&!loop)break;if(!same(parse(c[mod2(i,c.length)]),R[R.length-1-m]))break;m++}if(m>bm&&(m>1||j==0)){bm=m;best={x:parse(x),n}}}};
 for(const q of progs())see(q.c,q.n,true);for(const s of prof()?.songs||[])for(const x of s.sections)if(x.chords.length>1)see(x.chords,s.name+', '+x.name,x.reps>1);return best}
const mod2=(a,n)=>((a%n)+n)%n;
function sugTxt(o,g,k,p){const q=passages(g,o.x)[0];return`<span class="m">Ensuite, dans « ${esc(o.n)} »</span><div class="sg"><b>${degShort(o.x,p)}</b> ${cname(o.x,k,p)}</div>${q?`<span class="m">Passage possible avant</span><div class="sg pg">${q[2].map(c=>`<b>${degShort(parse(c),p)}</b> ${cname(parse(c),k,p)}`).join(' <span class="m">→</span> ')}</div>`:''}`}
