'use strict';
const $=i=>document.getElementById(i),TOKEN=location.hash.slice(1),uid=()=>Math.random().toString(36).slice(2,12);
async function api(m,u,b){const r=await fetch(u,{method:m,headers:{'X-Token':TOKEN},body:b===undefined?undefined:JSON.stringify(b)});if(!r.ok)throw Error((await r.text()).trim());return r.json()}
let tt;function toast(s){const t=$('toast');t.textContent=s;t.hidden=false;clearTimeout(tt);tt=setTimeout(()=>t.hidden=true,4500)}
const oops=e=>toast(e.message||String(e));
// ---------- Bibliothèque ----------
// Rien n'est proposé tant que le musicien n'a rien planifié : on commence vide.
const vide=()=>({id:uid(),name:'Mon setup',author:'',songs:[]});
// les deux chants d'exemple des premières installations, retirés seulement si personne n'y a touché
const EX=['{"name":"Chant exemple","key":8,"sections":[{"name":"Couplet","reps":2,"chords":["1:maj9","4:maj9","6:m9","5:9sus"]},{"name":"Refrain","reps":2,"chords":["1:maj9","3:m7","6:7#5#9","2:m9","5:13","1:6/9"]},{"name":"Pont","reps":2,"chords":["4:maj9","#4:dim7","1/5","6:7#5#9","2:m9","5:9sus"]}]}','{"name":"Louange exemple","key":5,"sections":[{"name":"Couplet","reps":4,"chords":["1:9","4:9","1:9","5:9"]},{"name":"Final","reps":1,"chords":["b6","b7","1"]}]}'];
let D={v:1,prefs:{fr:false,rom:false,noBass:false,name:'',out:''},active:'',profiles:[]},mode='prep',si=0,sel=0,undo=[];
const P=()=>D.prefs,prof=()=>D.profiles.find(p=>p.id==D.active)||D.profiles[0],song=()=>prof().songs[si];
let sv,dirty=false;function save(){dirty=true;clearTimeout(sv);sv=setTimeout(flush,350)}
async function flush(){if(!dirty)return;dirty=false;try{await api('PUT','/api/library',D)}catch(e){dirty=true;toast('Enregistrement impossible : '+e.message)}}
function change(f){pick='';undo.push(JSON.stringify([D.profiles,D.active]));if(undo.length>60)undo.shift();f();save();draw()}
function back(){const u=undo.pop();if(!u)return;[D.profiles,D.active]=JSON.parse(u);si=Math.max(0,Math.min(si,prof().songs.length-1));sel=0;save();draw()}
// Un fichier reçu vient de quelqu'un d'autre : on ne garde que ce qu'on connaît.
const txt=(s,n,d)=>typeof s=='string'&&s.trim()?s.trim().slice(0,n):d,int=(n,a,b,d)=>Number.isInteger(n)&&n>=a&&n<=b?n:d;
function clean(p){if(!p||!Array.isArray(p.songs))throw Error('Ce fichier n\'est pas un setup JB ChordPilot.');
 return{id:txt(p.id,40,uid()),name:txt(p.name,80,'Setup'),author:txt(p.author,80,''),songs:p.songs.slice(0,500).map(s=>({name:txt(s?.name,100,'Chant'),key:int(s?.key,0,11,0),sections:(Array.isArray(s?.sections)?s.sections:[]).slice(0,60).map(x=>({name:txt(x?.name,60,'Partie'),reps:int(x?.reps,1,32,1),chords:(Array.isArray(x?.chords)?x.chords:[]).filter(okChord).map(fixOld).slice(0,200)}))}))}}
function readFile(t){let j;try{j=JSON.parse(t)}catch{throw Error('Fichier illisible. Demande qu\'on te le renvoie.')}
 if(j?.format!='jb-chordpilot')throw Error('Ce fichier n\'est pas un setup JB ChordPilot.');if(!(j.version<=1))throw Error('Ce fichier vient d\'une version plus récente. Mets JB ChordPilot à jour.');return clean(j.profile)}
function receive(t){let p;try{p=readFile(t)}catch(e){return oops(e)}
 const old=D.profiles.find(x=>x.id==p.id),n=p.songs.length;
 const add=x=>{mode='prep';si=sel=0;stopLive();change(()=>{D.profiles.push(x);D.active=x.id});toast('Setup « '+x.name+' » ajouté')};
 dialog(`<h2>Ajouter « ${esc(p.name)} » ?</h2><p>${n} chant${n>1?'s':''}${p.author?', partagé par <b>'+esc(p.author)+'</b>':''}</p><p class="m">${p.songs.slice(0,8).map(s=>esc(s.name)).join(', ')}${n>8?'…':''}</p>${old?'<p>Tu as déjà ce setup. « Mettre à jour » remplace ta version par celle du fichier.</p>':''}<div class="foot"><button data-x>Annuler</button>${old?'<button id="copy">Garder les deux</button>':''}<button class="pri" id="ok">${old?'Mettre à jour':'Ajouter'}</button></div>`);
 if(old)$('copy').onclick=()=>{close();p.id=uid();p.name+=' (reçu)';add(p)};
 $('ok').onclick=()=>{close();if(!old)return add(p);mode='prep';si=sel=0;stopLive();change(()=>{D.profiles[D.profiles.indexOf(old)]=p;D.active=p.id});toast('Setup mis à jour')}}
async function pending(){try{for(const t of await api('GET','/api/pending'))receive(t)}catch(e){oops(e)}}
// ---------- Direct ----------
let L=null,free={key:0,got:null,hist:[]},held=new Map(),ped=false,low=null,tm,got=null,lastAdv=0,rel=true,full=false,midi={in:[],busy:[],outs:[],out:''},team={on:false,n:0};
const secs=()=>song().sections,lkey=()=>mod(song().key+L.shift);
function firstSec(i){const s=secs();for(;i<s.length;i++)if(s[i].chords.length)return i;return-1}
function startLive(){const f=song()?firstSec(0):-1;if(f<0)return toast('Ajoute d\'abord des accords à ce chant.');L={s:f,rep:0,pos:0,hit:false,shift:0,queue:-1,loop:false,end:false};got=null;mode='live';draw()}
function stopLive(){L=null;setFull(false)}
// accord qui suit une position donnée, sans rien modifier
function nx(r){const sc=secs()[r.s];if(r.pos+1<sc.chords.length)return{...r,pos:r.pos+1};
 if(r.queue>=0)return{s:r.queue,rep:0,pos:0,queue:-1};if(r.rep+1<sc.reps||L.loop)return{...r,rep:L.loop?r.rep:r.rep+1,pos:0};
 const s=firstSec(r.s+1);return s<0?null:{s,rep:0,pos:0,queue:-1}}
const ref=()=>({s:L.s,rep:L.rep,pos:L.pos,queue:L.queue}),ch=r=>r?parse(secs()[r.s].chords[r.pos]):null;
function go(r,hit){Object.assign(L,r);L.hit=hit;L.end=false;lastAdv=performance.now();rel=false}
function step(k){if(mode!='live')return;if(k>0){const n=nx(ref());if(n)go(n,false);else{L.end=true;L.hit=true}}
 else if(L.pos>0)go({...ref(),pos:L.pos-1},false);else if(L.rep>0)go({...ref(),rep:L.rep-1,pos:secs()[L.s].chords.length-1},false);
 else{let s=L.s-1;while(s>=0&&!secs()[s].chords.length)s--;if(s>=0)go({s,rep:secs()[s].reps-1,pos:secs()[s].chords.length-1,queue:-1},false)}draw()}
function toSec(i){if(!secs()[i]?.chords.length)return;if(L.queue==i||L.end||!L.hit&&L.pos==0)go({s:i,rep:0,pos:0,queue:-1},false);else L.queue=i;draw()}
function toSong(k){const n=si+k;if(n<0||n>=prof().songs.length)return;const o=si;si=n;if(firstSec(0)<0){si=o;return toast('Ce chant n\'a pas encore d\'accords.')}sel=0;startLive()}
function follow(n){if(L.end)return;const k=lkey(),nb=P().noBass,a=ref(),b=nx(a),c=b&&nx(b),A=ch(a),B=ch(b),C=ch(c),
 // le bon degré suffit : la couleur appartient au musicien. Si le degré revient juste à côté, la famille doit être la bonne.
 own=x=>!nb&&got&&!got.x?.length&&got.d==x.d&&(got.b||got.d)==(x.b||x.d)&&(same(got,x)||'7s'.includes(Q[got.q][4])&&'7s'.includes(Q[x.q][4])&&[A,B,C].every(y=>!y||y===x||y.d!=x.d)),m=x=>x&&(matches(x,n,k,nb)||own(x));
 if(!L.hit&&m(A)){L.hit=true;lastAdv=performance.now();rel=false;return}
 // même accord deux fois de suite : il faut relâcher puis rejouer
 if(B&&same(A,B)&&L.hit&&(!rel||performance.now()-lastAdv<500))return;
 if(L.hit&&B&&!same(A,B)&&m(A)&&!m(B))return;
 if(m(B)||m(tritone(B,C))){go(b,true);return}
 if(m(A))return;
 if(c&&c.s==a.s&&m(C)&&!same(C,A))go(c,true)} // un accord sauté : on rattrape
const sounding=()=>{const a=[...held.keys()];if(ped&&low!==null&&!held.has(low))a.push(low);return a};
// ---------- Écrire en jouant ----------
let rec=null,lastOn=0;
function commit(){if(rec&&rec.c){const s=str(rec.c);rec.c=null;rec.n=0;const x=secs()[rec.i];if(x)change(()=>x.chords.push(s))}}
function on(n){if(rec&&rec.c&&performance.now()-rec.t>260)commit();if(rec)rec.t=performance.now();held.set(n,1);lastOn=performance.now();scoreNote(1,n);if(n<55)low=n;clearTimeout(tm);tm=setTimeout(think,65);keys()}
function off(n){held.delete(n);scoreNote(0,n);if(!ped&&n==low)low=null;if(!rec&&held.size>2&&performance.now()-lastOn<160){clearTimeout(tm);tm=setTimeout(think,45)}if(!held.size){rel=true;if(rec){clearTimeout(tm);think();commit()}}keys()}
function think(){const n=sounding();if(!n.length)return;if(rec){const d=detect(n,song().key);if(d&&n.length>=rec.n){rec.c=d;rec.n=n.length}return}
 if(mode=='live'){const d=detect(n,lkey());if(d)got=d;follow(n);draw()}
 else if(mode=='free'){const d=detect(n,free.key);if(d){retain(d,n);const e=detect(n,free.key);free.got=e;draw()}}}
function note([a,b,c,ts]){recNote(a,b,c,ts);const s=a&240;if(s==144&&c)on(b);else if(s==128||s==144){if(rec&&held.size==1&&held.has(b)&&tm){clearTimeout(tm);think()}off(b)}else if(s==176&&b==64){ped=c>=64;if(!ped&&low!==null&&!held.has(low))low=null}else if(s==176&&(b==120||b==123)){held.clear();low=null;rel=true;keys()}}
// ---------- Dessin ----------
const isB=n=>[1,3,6,8,10].includes(n%12);let kbArg=null;
const KBDEF=`<defs><linearGradient id="kw" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#b9b3a6"/><stop offset=".1" stop-color="#e9e4d8"/><stop offset=".55" stop-color="#f7f3e9"/><stop offset=".93" stop-color="#fffdf6"/><stop offset=".94" stop-color="#d9d3c5"/><stop offset="1" stop-color="#a9a294"/></linearGradient>
<linearGradient id="kb1" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#050505"/><stop offset=".14" stop-color="#3b3b3e"/><stop offset=".24" stop-color="#1b1b1d"/><stop offset=".8" stop-color="#121213"/><stop offset="1" stop-color="#000"/></linearGradient>
<linearGradient id="kg" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".05"/><stop offset=".8" stop-color="#fff" stop-opacity=".16"/><stop offset=".84" stop-color="#fff" stop-opacity=".42"/><stop offset="1" stop-color="#fff" stop-opacity=".03"/></linearGradient>
<linearGradient id="ky" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#a06a07"/><stop offset=".5" stop-color="#efb11c"/><stop offset=".93" stop-color="#ffd865"/><stop offset=".94" stop-color="#c58a12"/><stop offset="1" stop-color="#8a5d08"/></linearGradient>
<linearGradient id="kh" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#0d6a37"/><stop offset=".5" stop-color="#2dbd6d"/><stop offset="1" stop-color="#7df0ae"/></linearGradient>
<linearGradient id="ks" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#000" stop-opacity=".6"/><stop offset="1" stop-color="#000" stop-opacity="0"/></linearGradient><radialGradient id="kl" cx=".35" cy=".3" r=".8"><stop offset="0" stop-color="#dff1ff"/><stop offset=".35" stop-color="#3fa0f2"/><stop offset="1" stop-color="#0b4a86"/></radialGradient></defs>`;
// 6 octaves (do 1 à do 7), proportions d'un vrai piano : les noires sont décalées comme sur un clavier réel
const KLO=24,KHI=96,KW=1528/43,KH=146,BOFF={1:-.62,3:-.38,6:-.66,8:-.5,10:-.34};
function kbd(now,next,cn,cx,k){let a='',z='',i=0;const p=P();
 for(let n=KLO;n<=KHI;n++){const bl=isB(n),w=bl?KW*.58:KW-1.1,x=bl?i*KW+BOFF[n%12]*w:i*KW+.55,h1=held.has(n),o=now?.includes(n),t=next?.includes(n),h=(bl?KH*.635:KH-4)+(h1?2.5:0),m=x+w/2,col=h1?'url(#kh)':o?'url(#ky)':bl?'url(#kb1)':'url(#kw)';
 let s=bl?`<rect x="${x}" y="0" width="${w+4}" height="${h+(h1?2:6)}" rx="2.5" fill="#000" opacity=".34"/><rect x="${x-.6}" y="-6" width="${w+1.2}" height="${h+7}" rx="2.4" fill="#050505"/><rect x="${x}" y="-6" width="${w}" height="${h+4}" rx="2" fill="${col}"/><rect x="${x+w*.17}" y="-6" width="${w*.66}" height="${h-2}" rx="1.8" fill="url(#kg)"/>`
  :`<rect x="${x}" y="-6" width="${w}" height="${h+6}" rx="2.4" fill="${col}"/><path d="M${x+.5} 0V${h-3}" stroke="#fff" stroke-opacity=".6" stroke-width=".8"/><path d="M${x+w-.4} 0V${h-3}" stroke="#000" stroke-opacity=".25" stroke-width=".8"/>`;
 if(o||t||h1){const cc=o||!t?cn:cx,l=cc?noteIn(n,cc,k,p):noteTxt(KEYS[n%12],p),f=o||h1?'#17130a':bl?'#cfe8ff':'#0b4a86',tx=(q,y,fs)=>`<text x="${m}" y="${y}" font-size="${fs}" font-weight="700" text-anchor="middle" fill="${f}">${q}</text>`;
  if(bl){const e=l.slice(0,-1);s+=tx(e,h-36,e.length>2?12:e.length>1?16:20)+tx(l.slice(-1),h-19,20)}else s+=tx(l,h-29,l.length>2?18:l.length>1?21:24)}
 if(t)s+=`<circle cx="${m}" cy="${h-(bl?9:14)}" r="${bl?6:8.6}" fill="url(#kl)" stroke="#e8f5ff" stroke-width="1.2"/>`;
 if(bl)z+=s;else{a+=s;i++}}return`<svg viewBox="0 0 1528 ${KH}">${KBDEF}<rect width="1528" height="${KH}" fill="#090706"/>${a}${z}<rect width="1528" height="11" fill="url(#ks)"/></svg>`}
function keys(){const e=$('kb');if(e&&kbArg)e.innerHTML=kbd(...kbArg)}
function path(W,H){const sc=secs()[L.s],k=lkey(),p=P(),all=sc.chords.map(parse),from=Math.max(0,Math.min(L.pos-2,all.length-8)),cs=all.slice(from,from+8);
 const z=Math.max(.74,Math.min(1.15,H/250)),lv=d=>{const x=degSemi(d),n=+d.slice(-1);return n+(d[0]=='b'?-.5:d[0]=='#'?.5:0)},Y=d=>H-52*z-(lv(d)-1)*(H-92*z)/6,X=i=>cs.length<2?W/2:95+i*(W-250)/(cs.length-1);let s='<defs><radialGradient id="gy" cx=".36" cy=".28" r=".85"><stop offset="0" stop-color="#fff3c4"/><stop offset=".4" stop-color="#f7bf2a"/><stop offset="1" stop-color="#9a6206"/></radialGradient><radialGradient id="gg" cx=".36" cy=".28" r=".85"><stop offset="0" stop-color="#d9dadd"/><stop offset=".45" stop-color="#8b8d92"/><stop offset="1" stop-color="#3e4045"/></radialGradient><radialGradient id="gd" cx=".4" cy=".25" r=".9"><stop offset="0" stop-color="#3a3f48"/><stop offset="1" stop-color="#0c0e11"/></radialGradient><filter id="glow" x="-60%" y="-60%" width="220%" height="220%"><feGaussianBlur stdDeviation="9"/></filter></defs>';
 for(let d=1;d<=7;d++)s+=`<path d="M50 ${Y(''+d)}H${W-20}" stroke="#22303a"/>${(H-92*z)/6<11&&d%3!=1?'':`<text x="18" y="${Y(''+d)+6}" font-size="${Math.max(11,17*z)}" fill="#a5a6a9">${p.rom?ROM[d]:d}</text>`}`;
 const pt=cs.map((c,i)=>[X(i),Y(c.d)]);
 for(let i=0;i+1<cs.length;i++){const j=from+i;s+=`<path d="M${pt[i]}L${pt[i+1]}" stroke="${j==L.pos?'#62b5ff':j<L.pos?'#7c7d80':'#55575b'}" stroke-width="${j==L.pos?6:4}"/>`}
  const nd=(x,y,r,c,fill,st,tc,dy)=>{r*=z;dy*=z;const t=degShort(c,p),fs=t.length>3?r*.68:t.length>2?r*.8:r;const fl={'#131416':'url(#gd)','#7c7d80':'url(#gg)','#f5bd1f':'url(#gy)'}[fill]||fill;return(st=='#f5bd1f'||st=='#62b5ff'?`<circle cx="${x}" cy="${y}" r="${r+3}" fill="${st}" opacity=".55" filter="url(#glow)"/>`:'')+`<circle cx="${x}" cy="${y}" r="${r}" fill="${fl}" stroke="${st}" stroke-width="3"/><text x="${x}" y="${y+fs*.36}" font-size="${fs}" font-weight="700" text-anchor="middle" fill="${tc}">${t}</text><text x="${x+r+10}" y="${y+dy}" font-size="${19*z}" font-weight="700" fill="#f1f0ec" stroke="#0a0d10" stroke-width="6" paint-order="stroke">${cname(c,k,p)}</text>`};
 cs.forEach((c,i)=>{const j=from+i,[x,y]=pt[i],up=cs[i+1]&&pt[i+1][1]<y,dy=up?r=>r*.9+8:()=>-10;const a=j<L.pos?[26,'#7c7d80','#7c7d80','#131416']:j==L.pos?[37,L.hit?'#f5bd1f':'#131416','#f5bd1f',L.hit?'#17130a':'#f5bd1f']:j==L.pos+1?[31,'#131416','#62b5ff','#62b5ff']:[26,'#131416','#7c7d80','#f1f0ec'];s+=nd(x,y,a[0],c,a[1],a[2],a[3],dy(a[0]))});
 return`<svg viewBox="0 0 ${W} ${H}">${s}</svg>`}
const brand='<div class="brand"><svg><use href="#jb"/></svg><div><b>JB ChordPilot</b><span>by JB Praise</span></div></div>';
const midiTxt=()=>midi.in.length?'Clavier : '+midi.in.join(', '):midi.busy.length?'Clavier occupé par un autre logiciel':'Branche ton clavier MIDI';
const tabs=()=>`<button data-a="prep" class="${mode=='prep'?'on':''}">Préparer</button><button data-a="live" class="${mode=='live'?'on':''}">Live</button><button data-a="free" class="${mode=='free'?'on':''}">Jeu libre</button><button data-a="score" class="${mode=='score'?'on':''}">Partition</button><button data-a="ear" class="${mode=='ear'?'on':''}">Écoute</button>`;
const topbar=x=>`${brand}${tabs()}<div class="f el m">${esc(midiTxt())}</div>${x}<button data-a="team">Groupe${team.on?' : '+team.n:''}</button><button data-a="set">Réglages</button>`;
// dès que l'accord prévu est joué, on montre la couleur que le musicien a mise
const nowC=()=>{const a=ch(ref());return L.hit&&got&&!got.x?.length&&got.d==a.d&&(got.b||got.d)==(a.b||a.d)?got:a};
function liveState(){if(mode!='live'||!L)return{msg:'Le chef prépare le prochain chant'};const b=L.end?null:nx(ref()),sc=secs()[L.s];return{song:song().name,key:lkey(),section:sc.name,rep:L.rep,reps:sc.reps,chords:sc.chords,pos:L.pos,hit:L.hit,now:str(nowC()),next:b?secs()[b.s].chords[b.pos]:null,nextSection:b&&b.s!=L.s?secs()[b.s].name:''}}
let lastPush='';function push(){const s=JSON.stringify(liveState());if(s!=lastPush){lastPush=s;api('POST','/api/live',JSON.parse(s)).catch(()=>{lastPush=''})}}
function draw(){const p=P();kbArg=null;$('stage').hidden=!full;
 if(mode=='prep')drawPrep(p);else if(mode=='live')drawLive(p);else if(mode=='score')drawScore(p);else if(mode=='ear')drawEar(p);else drawFree(p);
 const mt=$('top').querySelector('.f.el');if(mt)mt.style.visibility=mt.clientWidth<90&&mt.scrollWidth>mt.clientWidth?'hidden':'';
 if(full)$('stage').innerHTML=stageHTML(liveState(),p,`<button data-a="full">Quitter</button>`);push()}
function drawLive(p){const k=lkey(),sc=secs()[L.s],a=ref(),b=L.end?null:nx(a),A=ch(a),B=ch(b);let pv=null,va,vb;sc.chords.forEach((c,i)=>{pv=voice(parse(c),k,pv);if(i==L.pos)va=pv});vb=B&&voice(B,k,va);
 const mv=B&&moves(va,vb,A,B,k,p);
 $('top').innerHTML=topbar(`<button data-a="kd" aria-label="Descendre d'un demi-ton">− ½ ton</button><b>${keyName(k,p)}</b><button data-a="ku" aria-label="Monter d'un demi-ton">+ ½ ton</button><button class="pri" data-a="full">Mode scène</button>`);
 $('view').innerHTML=`<div class="live"><div class="trio"><div class="now"><div>${L.hit?'Tu joues':'À jouer'}</div><div class="d">${degHTML(nowC(),p)}</div><b class="cn">${cname(nowC(),k,p)}</b></div>
<div class="nxt"><div>Accord suivant${b&&b.s!=L.s?' : '+esc(secs()[b.s].name):''}</div><div class="d">${B?degHTML(B,p):'Fin'}</div><b class="cn">${B?cname(B,k,p):''}</b></div>
<div class="go">${mv?`<p class="m">Pour y aller</p><p><b>Main droite${mv.n>0?' : '+mv.n+(mv.n>1?' doigts bougent':' doigt bouge'):''}</b>${mv.rh.join(', ')}</p><p><b>Main gauche</b>${mv.lh}</p>`:'<p class="m">Dernier accord du chant</p>'}</div></div>
<div class="r"><button data-a="sp" ${si?'':'disabled'} aria-label="Chant précédent">‹</button><b class="f el" style="font-size:20px">${esc(song().name)}</b><span class="m">${esc(sc.name)} ${L.loop?'en boucle':L.rep+1+'/'+sc.reps}</span><button data-a="loop" class="${L.loop?'on':''}">Boucler</button><button data-a="pv">Précédent</button><button data-a="nx">Suivant</button><button data-a="sn" ${si+1<prof().songs.length?'':'disabled'} aria-label="Chant suivant">›</button></div>
<div class="secs">${secs().map((x,i)=>`<button data-sec="${i}" class="${i==L.s?'on':i==L.queue?'q':''}" ${x.chords.length?'':'disabled'}>${esc(x.name)}${i==L.queue?'<small>après cette partie</small>':''}</button>`).join('')}</div>
<div class="path" id="path"></div><div class="kbw"><div class="kb" id="kb"></div></div></div>`;
 const e=$('path');e.innerHTML=path(e.clientWidth,e.clientHeight);
 kbArg=[[...va.L,...va.R],vb?[...vb.L,...vb.R]:[],A,B||A,k];keys()}
function drawFree(p){const g=free.got,k=free.key;
 if(Rec.on)return drawRec(p,g);
 $('top').innerHTML=topbar(`<label class="r">Tonalité <select id="fk"><option value="a" ${FR().auto?'selected':''}>Auto${Hist().length?' : '+keyName(k,p):''}</option>${KEYS.map((_,i)=>`<option value="${i}" ${!FR().auto&&i==k?'selected':''}>${keyName(i,p)}</option>`).join('')}</select></label>`);
 $('view').innerHTML=`<div class="live free"><div class="now"><div>Tu joues</div><div class="d">${g?degHTML(g,p):'–'}</div><b class="cn">${g?heard(g,k,p):'Joue un accord'}</b></div>${recBar()}${histPanel(p)}${Rec.on?'':freeSug(p)}<div class="kbw"><div class="kb" id="kb"></div></div></div>`;
 $('fk').onchange=e=>{const v=e.target.value;FR().auto=v=='a';if(v!='a')FR().key=free.key=+v;free.got=null;reKey();save();draw()};histBind();sugBind();recBind();kbArg=[[],[],g,g,k];keys()}
// pendant l'écriture : la partition reste en place, seul l'accord change
function drawRec(p,g){const k=free.key,h=`<div class="d">${g?degHTML(g,p):'–'}</div><b class="cn">${g?heard(g,k,p):''}</b>`;
 if(!$('rnow')){$('top').innerHTML=topbar('<span>Tonalité <b id="rk"></b></span>');$('view').innerHTML=`<div class="live free recon"><div class="now" id="rnow"></div>${recBar()}<div class="paper f" id="paper"></div><div class="kbw"><div class="kb" id="kb"></div></div></div>`}
 $('rnow').innerHTML=h;$('rk').textContent=keyName(free.key,p);kbArg=[[],[],g,g,k];keys()}
// un clic fait entendre l'accord ; deux clics, ou « Modifier l'accord », pour le changer
let pick='',pickT=0,gos=false;
function clickChord(d){const[i,j]=d.split(',').map(Number),t=performance.now(),two=pick==d&&t-pickT<350;if(sel!=i)rec=null;sel=i;pick=j<0?'':d;pickT=t;if(j<0||two){rec=null;draw();return chordDlg(i,j)}draw();const a=song().sections[i].chords;ring(a[j],song().key,a[j-1])}
function drawPrep(p){const s=song(),st=$('view').querySelector('.edit')?.scrollTop||0;
 $('top').innerHTML=topbar(`<button data-a="import">Ouvrir un fichier</button><button class="pri" data-a="share">Partager</button>`);
 $('view').innerHTML=`<div class="side"><select id="pf" aria-label="Setup">${D.profiles.map(x=>`<option value="${esc(x.id)}" ${x.id==D.active?'selected':''}>${esc(x.name)}</option>`).join('')}</select><div class="r"><button class="f" data-a="pnew">Nouveau</button><button class="f" data-a="pedit">Modifier</button></div>
<div class="list">${prof().songs.map((x,i)=>`<button class="song ${i==si?'on':''}" data-song="${i}"><b class="el">${esc(x.name)}</b><span>${keyName(x.key,p)}</span></button>`).join('')}</div><button data-a="sadd">Ajouter un chant</button></div>
<div class="edit">${s?`<div class="r wrap"><h2 class="f el">${esc(s.name)}</h2><label class="r">Tonalité <select id="sk">${KEYS.map((_,i)=>`<option value="${i}" ${i==s.key?'selected':''}>${keyName(i,p)}</option>`).join('')}</select></label><button data-a="sedit">Modifier</button><button class="pri" data-a="live">Démarrer le live</button></div>
${s.sections.map((x,i)=>`<section class="sec ${i==sel?'sel':''}" data-pick="${i}"><div class="r"><h3>${esc(x.name)}</h3><span class="m f">${x.reps>1?'joué '+x.reps+' fois':'joué 1 fois'}</span><button data-rec="${i}" class="${rec?.i==i?'rec':''}">${rec?.i==i?'Arrêter':'Écrire en jouant'}</button><button data-se="${i}">Modifier</button></div><div class="chips">${x.chords.map((c,j)=>{const q=parse(c);const on=pick==i+','+j;return`<button class="chip ${on?'on':''}" data-c="${i},${j}"><b>${degShort(q,p)}</b><span>${cname(q,s.key,p)}</span></button>`}).join('')}<button class="chip add" data-c="${i},-1">Ajouter</button>${pick.startsWith(i+',')?`<button class="chipm" data-cm="${pick}">Modifier l'accord</button><button class="chipm" data-pa="${pick}">Accords de passage</button>`:''}</div>${rec?.i==i?'<p style="margin-top:10px">Joue tes accords au clavier : ils s\'écrivent ici.</p>':''}</section>`).join('')}
<button data-a="secadd" style="margin-top:18px">Ajouter une partie</button>`:'<h2>Aucun chant</h2><p class="m">Ajoute ton premier chant à gauche.</p>'}</div>
<div class="lib">${myProgs(p,s)}<button data-a="gos" class="gos">${gos?'Cacher':'Progressions gospel'}</button>${gos?gosLib(p):''}</div>`;
 $('view').querySelector('.edit').scrollTop=st;
 $('pf').onchange=e=>{rec=null;D.active=e.target.value;si=sel=0;save();draw()};if(s)$('sk').onchange=e=>change(()=>s.key=+e.target.value)}
const progTxt=(q,p)=>q.c.map(x=>{const c=parse(x);return degShort(c,p)+(!p.rom&&Q[c.q][4]=='m'&&!['2','3','6'].includes(c.d)?'m':'')}).join(' - ');
// ---------- Fenêtres ----------
const dlg=$('dlg');function dialog(h){menuOff();dlg.oncancel=null;dlg.innerHTML=h;if(!dlg.open)dlg.showModal();dlg.querySelectorAll('[data-x]').forEach(b=>b.onclick=close)}
function close(){dlg.close()}dlg.addEventListener('close',()=>{if(typeof hushSeq=='function'&&seqT.length){hushSeq();hush()}});
function ask(title,fields,ok,extra=''){dialog(`<h2>${title}</h2><form>${fields.map(([id,l,v,t])=>`<p><label for="q_${id}">${l}</label><input id="q_${id}" value="${esc(v)}" ${t=='n'?'type="number" min="1" max="32"':'maxlength="80"'} required></p>`).join('')}<div class="foot">${extra}<button type="button" data-x>Annuler</button><button class="pri">Valider</button></div></form>`);
 dlg.querySelector('form').onsubmit=e=>{e.preventDefault();const v={};fields.forEach(([id])=>v[id]=$('q_'+id).value.trim());close();ok(v)};const f=dlg.querySelector('input');f.focus();f.select()}
const mvBtns='<button type="button" id="up">Monter</button><button type="button" id="dn">Descendre</button><button type="button" class="warn" id="del">Supprimer</button>';
function arrange(arr,i,set){const mv=k=>{const j=i+k;if(j<0||j>=arr.length)return;close();change(()=>{const[x]=arr.splice(i,1);arr.splice(j,0,x);set(j)})};$('up').onclick=()=>mv(-1);$('dn').onclick=()=>mv(1);$('del').onclick=()=>{close();change(()=>{arr.splice(i,1);set(Math.max(0,Math.min(i,arr.length-1)))});toast('Supprimé. Ctrl+Z pour annuler.')}}
// la liste à l'écran reste courte ; le moteur en reconnaît plus
const LISTE=['7','9','13','','add9','maj7','maj9','6/9','maj9#11','m','m6','m7','m9','m11','7b9','7#9','7#5#9','13b9','sus4','7sus','9sus','dim','dim7','m7b5','aug'];
const changeSong=f=>change(f);
function chordDlg(i,j,X){const s=X||song(),a=X?X.a:s.sections[i].chords,change=X?X.done:changeSong,p=P();let c=j<0?{d:'1',q:'maj9'}:{...parse(a[j])};
 const show=()=>{dialog(`<h2>${degShort(c,p)} <span style="color:var(--g)">${cname(c,s.key,p)}</span></h2><div class="m">Degré</div><div class="grid">${DEG.map(d=>`<button data-d="${d}" class="${d==c.d?'on':''}">${degTxt(d,'',p)}</button>`).join('')}</div><div class="m">Couleur de l'accord</div><div class="grid">${LISTE.concat(LISTE.includes(c.q)?[]:c.q).map(q=>`<button data-q="${q}" class="${q==c.q?'on':''}">${Q[q][0]||'majeur'}</button>`).join('')}</div><label class="r">Basse <select id="cb"><option value="">fondamentale</option>${DEG.map(d=>`<option value="${d}" ${d==c.b?'selected':''}>${degTxt(d,'',p)} (${degNote(d,s.key,p)})</option>`).join('')}</select></label><div class="foot">${j<0||X?'':'<button id="lf" aria-label="Déplacer à gauche">←</button><button id="rt" aria-label="Déplacer à droite">→</button><button class="warn" id="del">Supprimer</button>'}<button data-x>Annuler</button><button class="pri" id="ok">Valider</button></div>`);
  dlg.querySelectorAll('[data-d]').forEach(b=>b.onclick=()=>{c.d=b.dataset.d;ring(str(c),s.key,a[j-1]);show()});dlg.querySelectorAll('[data-q]').forEach(b=>b.onclick=()=>{c.q=b.dataset.q;ring(str(c),s.key,a[j-1]);show()});$('cb').onchange=e=>{c.b=e.target.value||undefined;show()};
  if(X?.back){dlg.querySelector('[data-x]').onclick=X.back;dlg.oncancel=e=>{e.preventDefault();X.back()}}
  $('ok').onclick=()=>{if(c.b==c.d)c.b=undefined;close();change(()=>{if(j<0)a.push(str(c));else a[j]=str(c)})};
  if(j>=0&&!X){const mv=k=>{const t=j+k;if(t<0||t>=a.length)return;change(()=>{const[x]=a.splice(j,1);a.splice(t,0,x)});j=t};$('lf').onclick=()=>mv(-1);$('rt').onclick=()=>mv(1);$('del').onclick=()=>{close();change(()=>a.splice(j,1))}}};show()}
// accords de passage : écouter, puis ajouter entre l'accord choisi et le suivant
function nextChord(i,j){const s=secs(),a=s[i].chords;if(j+1<a.length)return a[j+1];const n=firstSec(i+1);return n>=0?s[n].chords[0]:a[0]}
function passDlg(i,j){const s=song(),x=s.sections[i];passUI(x.chords[j],nextChord(i,j),s.key,c=>{change(()=>x.chords.splice(j+1,0,...c));toast('Ajouté. Ctrl+Z pour annuler.')})}
function passUI(a,b,key,put){const s={key},p=P(),A=parse(a),B=parse(b),R=passList(A,B),again=()=>{hushSeq();passUI(a,b,key,put)},one=(c,k)=>`<span class="pc ${k||''}"><b>${degShort(parse(c),p)}</b>${cname(parse(c),s.key,p)}</span>`;
 dialog(`<h2>Aller de ${cname(A,s.key,p)} vers ${cname(B,s.key,p)}</h2><p class="m">Écoute, modifie si tu veux, puis ajoute celui qui te plaît.</p><div class="pas">${R.map((r,k)=>`<div class="pa" id="pa${k}"><div class="pn"><b>${esc(r.n)}</b><span class="m">${r.s}${r.mod?', modifié':''}</span></div><div class="pcs">${one(a,'e')}${r.c.map(y=>one(y)).join('')}${one(b,'e')}</div><button data-l="${k}">Écouter</button><button data-m="${k}">Modifier</button><button class="pri" data-g="${k}">Ajouter</button></div>`).join('')}</div><div class="foot"><button id="pnew">Créer le mien</button><button data-x>Fermer</button></div>`);$('pnew').onclick=()=>pasNew(b,key,[],again);
 const L=(n,f)=>dlg.querySelectorAll(`[data-${n}]`).forEach(e=>e.onclick=()=>f(+e.dataset[n])),play=k=>{dlg.querySelectorAll('.pc.on').forEach(z=>z.classList.remove('on'));ringSeq([a,...R[k].c,b],s.key,n=>{const q=$('pa'+k)?.querySelectorAll('.pc');q?.forEach((z,m)=>z.classList.toggle('on',m==n))})},ed=k=>pasEdit(R[k],s.key,again),add=k=>{const c=R[k].c;close();put(c)};
 L('l',play);L('m',ed);L('g',add);R.forEach((r,k)=>$('pa'+k).oncontextmenu=e=>{e.preventDefault();e.stopPropagation();menu(e.clientX,e.clientY,[['Écouter',()=>play(k)],['Modifier',()=>ed(k)],r.mod&&['Remettre l\'original',()=>{delete D.pas[r.k];save();again()}],['Ajouter',()=>add(k)],r.mine&&['Supprimer',()=>pasDel(r,again),'warn']])})}
function share(){const p=prof(),go=async()=>{try{const f=await api('POST','/api/export',{name:p.name,data:{format:'jb-chordpilot',version:1,app:'JB ChordPilot, by JB Praise',profile:{...p,author:P().name}}});dialog(`<h2>Le fichier est prêt</h2><p>Envoie-le à tes frères par WhatsApp, e-mail ou clé USB. Ils l'ouvrent dans JB ChordPilot et ont les mêmes chants et les mêmes progressions que toi.</p><p class="url" style="font-size:17px">${esc(f)}</p><p class="m">Le dossier s'ouvre avec le fichier sélectionné.</p><div class="foot"><button class="pri" data-x>Fermer</button></div>`)}catch(e){oops(e)}};
 ask(`Partager « ${esc(p.name)} »`,[['n','Ton nom, affiché chez ceux qui reçoivent le fichier',P().name]],v=>{P().name=v.n;save();go()})}
async function teamDlg(on){try{if(on!==undefined)team={...team,...await api('POST','/api/team',on)}}catch(e){return oops(e)}
 if(!team.on)return dialog(`<h2>Jouer ensemble</h2><p>Les membres du groupe voient ton écran scène sur leur téléphone, en direct. Ils n'ont rien à installer.</p><p>Tout le monde doit être sur le même Wi-Fi. Le partage de connexion d'un téléphone suffit, même sans Internet.</p><p class="m">Si Windows demande une autorisation, accepte pour les réseaux privés.</p><div class="foot"><button data-x>Fermer</button><button class="pri" id="ok">Activer</button></div>`),$('ok').onclick=()=>teamDlg(true);
 dialog(`<h2>Jouer ensemble</h2><p>Sur le même Wi-Fi, chaque membre scanne ce code :</p>${team.urls.slice(0,2).map((u,i)=>`<div class="r" style="margin:14px 0"><img class="qr" src="${team.qr[i]}" alt="Code à scanner"><div class="f"><p class="m">ou écrit cette adresse</p><p class="url">${esc(u)}</p></div></div>`).join('')}${team.urls.length>1?'<p class="m">Si la première adresse ne marche pas, essaie la deuxième.</p>':''}<p><b id="tn">${team.n}</b> connecté(s)</p><div class="foot"><button class="warn" id="stop">Arrêter</button><button class="pri" data-x>Fermer</button></div>`);$('stop').onclick=()=>teamDlg(false).then(()=>draw());draw()}
function settings(){const p=P(),t=(id,l,a,b)=>`<div class="set"><span>${l}</span><button data-t="${id}0" class="${p[id]?'':'on'}">${a}</button><button data-t="${id}1" class="${p[id]?'on':''}">${b}</button></div>`;
 dialog(`<h2>Réglages</h2>${t('rom','Degrés','1 2 3 4','I ii iii IV')}${t('fr','Notes','C D E F','Do Ré Mi Fa')}${t('noBass','Qui joue la basse ?','Moi','Un bassiste')}<div class="set"><span>Renvoyer le clavier vers<br><span class="m">pour jouer en même temps dans Layers Keys ou Ableton</span></span><select id="mo"><option value="">Rien</option>${midi.outs.map(o=>`<option ${o==p.out?'selected':''}>${esc(o)}</option>`).join('')}</select></div><p class="m">${esc(midiTxt())}</p><p class="m">Un clavier est souvent réservé à un seul logiciel. Si c'est ton cas : crée un port avec loopMIDI, choisis-le ici, puis choisis ce même port comme clavier dans Layers Keys ou Ableton.</p><div class="set"><span>Licence<br><span class="m" id="lst"></span></span><button id="lbt" hidden>Entrer ma clé</button></div><p style="color:var(--g)">JB ChordPilot 1.0.0, by JB Praise</p><div class="foot"><button class="pri" data-x>Fermer</button></div>`);licInfo();
 dlg.querySelectorAll('[data-t]').forEach(b=>b.onclick=()=>{const s=b.dataset.t;p[s.slice(0,-1)]=s.at(-1)=='1';save();draw();settings()});$('mo').onchange=e=>{p.out=e.target.value;save();api('POST','/api/midi/out',p.out).catch(oops)}}
function setFull(v){if(full==v)return;full=v;api('POST','/api/fullscreen',v).then(w=>{if(!w){if(v)document.documentElement.requestFullscreen?.().catch(()=>{});else if(document.fullscreenElement)document.exitFullscreen()}}).catch(()=>{})}
// ---------- Commandes ----------
const ACT={gos(){gos=!gos;draw()},prep(){rec=null;mode='prep';stopLive();draw()},live(){rec=null;if(mode!='live')startLive()},free(){rec=null;stopLive();mode='free';draw()},full(){setFull(!full);draw()},set:settings,team:()=>teamDlg(),nx:()=>step(1),pv:()=>step(-1),loop(){L.loop=!L.loop;draw()},ku(){L.shift++;draw()},kd(){L.shift--;draw()},sn:()=>toSong(1),sp:()=>toSong(-1),
 import:()=>$('file').click(),share,
 pnew:()=>ask('Nouveau setup',[['n','Nom, par exemple « Culte du dimanche »','']],v=>{rec=null;change(()=>{const x={id:uid(),name:v.n,author:'',songs:[]};D.profiles.push(x);D.active=x.id;si=sel=0})}),
 pedit(){const p=prof();ask('Modifier le setup',[['n','Nom',p.name]],v=>change(()=>p.name=v.n),D.profiles.length>1?'<button type="button" class="warn" id="del">Supprimer</button>':'');if($('del'))$('del').onclick=()=>{close();rec=null;change(()=>{D.profiles.splice(D.profiles.indexOf(p),1);D.active=D.profiles[0].id;si=sel=0});toast('Setup supprimé. Ctrl+Z pour annuler.')}},
 sadd:()=>ask('Ajouter un chant',[['n','Titre','']],v=>{rec=null;change(()=>{prof().songs.push({name:v.n,key:0,sections:['Couplet','Refrain','Pont'].map(n=>({name:n,reps:1,chords:[]}))});si=prof().songs.length-1;sel=0})}),
 sedit(){const s=song();ask('Modifier le chant',[['n','Titre',s.name]],v=>change(()=>s.name=v.n),mvBtns);arrange(prof().songs,si,j=>{si=j;sel=0;rec=null})},
 secadd:()=>ask('Ajouter une partie',[['n','Nom','Tag']],v=>change(()=>{secs().push({name:v.n,reps:1,chords:[]});sel=secs().length-1}))};
document.addEventListener('click',e=>{const b=e.target.closest('[data-a],[data-song],[data-sec],[data-c],[data-cm],[data-pa],[data-se],[data-rec],[data-prog],[data-mp],[data-md],[data-pick]');if(!b||b.disabled||dlg.contains(b))return;const d=b.dataset;b.blur?.();
 if(d.a)ACT[d.a]();else if(d.song){rec=null;pick='';si=+d.song;sel=0;draw()}else if(d.sec)toSec(+d.sec);else if(d.pa)passDlg(...d.pa.split(',').map(Number));else if(d.cm){const[i,j]=d.cm.split(',').map(Number);rec=null;chordDlg(i,j)}else if(d.c)clickChord(d.c)
 else if(d.se){const i=+d.se,x=secs()[i];rec=null;ask('Modifier la partie',[['n','Nom',x.name],['r','Nombre de fois',x.reps,'n']],v=>change(()=>{x.name=v.n;x.reps=int(+v.r,1,32,1)}),mvBtns);arrange(secs(),i,j=>sel=j)}
 else if(d.rec){const i=+d.rec;commit();rec=rec?.i==i?null:{i,c:null,n:0,t:0};sel=i;draw()}else if(d.md)delProg(+d.md);else if(d.mp||d.prog){const x=song()&&secs()?.[sel];if(!x)return toast('Ajoute d\'abord une partie.');change(()=>x.chords.push(...(d.mp?progs()[+d.mp]:gospel().find(q=>q.i==+d.prog)).c))}else if(d.pick&&sel!=+d.pick){sel=+d.pick;draw()}});
addEventListener('keydown',e=>{if(dlg.open||/INPUT|SELECT/.test(e.target.tagName))return;const k=e.key;if((e.ctrlKey||e.metaKey)&&k.toLowerCase()=='z'){e.preventDefault();if(mode=='prep')back();else if(mode=='score')sBack();return}if(e.ctrlKey||e.altKey)return;
 if(mode=='score'&&k==' '){e.preventDefault();return ACT.play()}if(mode=='score'&&k=='Delete')return tech('x');if(k=='F11'){e.preventDefault();if(mode=='live')ACT.full()}else if(k=='Escape'&&full)ACT.full();else if(mode=='live'){
 // une pédale Bluetooth tourne-page envoie PageDown et PageUp
 if([' ','ArrowRight','PageDown'].includes(k)){e.preventDefault();if(!e.repeat)step(1)}else if(['ArrowLeft','PageUp'].includes(k)){e.preventDefault();if(!e.repeat)step(-1)}else if(/^[1-9]$/.test(k))toSec(+k-1);else if(k=='+')ACT.ku();else if(k=='-')ACT.kd()}});
$('file').onchange=async e=>{const f=e.target.files[0];e.target.value='';if(f)f.size>8<<20?toast('Fichier trop gros'):receive(await f.text())};
addEventListener('resize',()=>{if((mode=='live'||mode=='score')&&!dlg.open)draw();Rec.beat=-99});
addEventListener('dragover',e=>e.preventDefault());addEventListener('drop',async e=>{e.preventDefault();const f=e.dataTransfer.files[0];if(f&&!/\.jbpilot$/i.test(f.name)&&(mode=='ear'||/^audio\//.test(f.type))){if(mode!='ear')ACT.ear();return hearFile(f)}if(f)f.size>8<<20?toast('Fichier trop gros'):receive(await f.text())});
addEventListener('pagehide',()=>{if(dirty)fetch('/api/library',{method:'PUT',headers:{'X-Token':TOKEN},body:JSON.stringify(D),keepalive:true})});
function link(){const es=new EventSource('/api/events?k='+TOKEN);es.onmessage=e=>{const m=JSON.parse(e.data);if(m.t=='n')note(m.v);else if(m.t=='midi'){midi=m.v;held.clear();low=null;draw()}else if(m.t=='open')pending();else if(m.t=='team'){team.n=m.v;if($('tn'))$('tn').textContent=m.v;const b=document.querySelector('#top [data-a=team]');if(b&&team.on)b.textContent='Groupe : '+m.v}}}
(async()=>{if(document.readyState=='loading')await new Promise(r=>addEventListener('DOMContentLoaded',r));try{const x=await api('GET','/api/library');if(x&&Array.isArray(x.profiles)&&x.profiles.length){D={v:1,prefs:{...D.prefs,...x.prefs},active:x.active,profiles:x.profiles.map(clean),scores:(Array.isArray(x.scores)?x.scores:[]).map(okScore).filter(Boolean),progs:cleanProgs(x.progs),ecoutes:cleanEar(x.ecoutes),gos:cleanGos(x.gos),pas:cleanPas(x.pas),mpas:cleanMpas(x.mpas),free:cleanFree(x.free)};free.key=D.free.key;reKey()}}catch(e){oops(e)}
 if(!D.profiles.length)D.profiles=[vide()];for(const q of D.profiles)q.songs=q.songs.filter(x=>!EX.includes(JSON.stringify(x)));if(!D.profiles.some(p=>p.id==D.active))D.active=D.profiles[0].id;
 if(D.prefs.out)api('POST','/api/midi/out',D.prefs.out).catch(()=>{});try{midi=await api('GET','/api/midi')}catch{}draw();link();pending()})();
// ---------- licence ----------
async function licInfo(){try{const l=await api('GET','/api/licence');if(!$('lst'))return;const ok=l.state=='ok';$('lst').textContent=ok?'Activée sur cet ordinateur':l.left=='terminé'?'Essai terminé':'Essai : il reste '+l.left;$('lbt').hidden=ok;$('lbt').onclick=()=>licDlg(l)}catch(e){oops(e)}}
function licDlg(l){dialog(`<h2>Activer le logiciel</h2><p>Envoie ce code à JB Praise pour recevoir ta clé :</p><div class="r"><output class="lco">${l.code}</output><button type="button" id="lcp">Copier</button></div><form><p><label for="lk">Clé de licence</label><textarea id="lk" rows="3" spellcheck="false" required></textarea></p><div class="foot"><button type="button" data-x>Annuler</button><button class="pri">Activer</button></div></form>`);$('lcp').onclick=()=>navigator.clipboard.writeText(l.code).then(()=>toast('Code copié'));dlg.querySelector('form').onsubmit=async e=>{e.preventDefault();try{await api('POST','/api/licence',$('lk').value);close();toast('Logiciel activé. Merci !')}catch(e){oops(e)}}}
api('GET','/api/licence').then(l=>{if(l.state=='demo')setTimeout(()=>toast(l.left=='terminé'?'Ton essai est terminé. Entre ta clé dans Réglages.':'Essai : il reste '+l.left),2600)}).catch(()=>{});
