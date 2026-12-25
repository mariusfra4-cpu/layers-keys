'use strict';
// Partition : du jeu au clavier vers une partition (sans dessin). 24 tics par noire.
// score = {id,name,author,key,bpm,beats,swing,ev:[{t,d,p,h,v,a,g,x}],sym:[{t,c}|{t,x}],lab:[{t,x}],end}
// h : 0 main droite, 1 main gauche. v : voix. a : signes. g : appoggiature. d, t en tics.
const TQ=24;
const SIGNS={arp:'Arpège',tr:'Trille',st:'Staccato',ac:'Accent',te:'Tenue',fe:'Point d\'orgue',gl:'Glissando',ped:'Pédale'};
// ---- 1. les deux mains
function splitHands(N,ms){let L=43,R=67;const held=[[],[]],tol=45*ms;for(let i=0;i<N.length;){let j=i+1;while(j<N.length&&N[j].t-N[i].t<=tol)j++;const g=N.slice(i,j).sort((a,b)=>a.n-b.n),T=N[i].t;
  for(const h of[0,1])held[h]=held[h].filter(x=>x.t+x.d>T+2);let best=0,bs=1e9;
  const span=(a,h)=>{const q=a.concat(held[h]).map(x=>x.n);return q.length?Math.max(...q)-Math.min(...q):0};
  for(let k=0;k<=g.length;k++){const l=g.slice(0,k),r=g.slice(k);let s=0;for(const x of l)s+=Math.max(0,x.n-60)*1.2+Math.abs(x.n-L)*.5;for(const x of r)s+=Math.max(0,60-x.n)*1.2+Math.abs(x.n-R)*.5;
   if(l.length)s+=Math.max(0,span(l,1)-15)*3+(l.length>5)*20;if(r.length)s+=Math.max(0,span(r,0)-15)*3+(r.length>5)*20;if(s<bs){bs=s;best=k}}
  g.forEach((x,k)=>{x.h=k<best?1:0;held[x.h].push(x)});const m=a=>a.reduce((s,x)=>s+x.n,0)/a.length;
  if(best)L=Math.min(55,Math.max(36,.6*L+.4*m(g.slice(0,best))));if(best<g.length)R=Math.max(60,Math.min(82,.6*R+.4*m(g.slice(best))));i=j}}
// ---- 2. regrouper en accords et reconnaître les ornements d'une main. ms = tics par milliseconde
function gather(N,ms){const E=[];let i=0;const T=k=>N[k].t,end=x=>x.t+x.d;
 while(i<N.length){let j=i;
  // glissando : au moins 7 notes dans le même sens, très serrées
  let dir=0;while(j+1<N.length&&T(j+1)-T(j)<62*ms&&T(j+1)-T(j)>4*ms){const s=Math.sign(N[j+1].n-N[j].n);if(!s||dir&&s!=dir||Math.abs(N[j+1].n-N[j].n)>3)break;dir=s;j++}
  if(j-i>=6){E.push({te:T(i),n:[{n:N[i].n,e:end(N[j])}],a:['gl'],gn:N[j].n,vel:N[i].v});i=j+1;continue}
  // trille : deux notes voisines qui alternent
  j=i+1;while(j<N.length&&T(j)-T(j-1)<165*ms&&T(j)-T(j-1)>25*ms&&Math.abs(N[j].n-N[j-1].n)<=2&&N[j].n!=N[j-1].n&&(j<i+2||N[j].n==N[j-2].n))j++;
  if(j-i>=6){E.push({te:T(i),n:[{n:Math.min(N[i].n,N[i+1].n),e:end(N[j-1])}],a:['tr'],vel:N[i].v});i=j;continue}
  // arpège : notes qui montent l'une après l'autre et restent tenues
  j=i;while(j+1<N.length&&T(j+1)-T(j)<100*ms&&N[j+1].n>N[j].n)j++;
  if(j-i>=2&&T(j)-T(i)>=60*ms&&N[j].n-N[i].n>=(j-i)*2.6&&N.slice(i,j).every(x=>end(x)>T(j)+25*ms)){const te=[T(i),T(j)].sort((a,b)=>Math.abs(a-Math.round(a/12)*12)-Math.abs(b-Math.round(b/12)*12))[0];E.push({te,n:N.slice(i,j+1).map(x=>({n:x.n,e:end(x)})),a:['arp'],vel:N[j].v});i=j+1;continue}
  j=i+1;while(j<N.length&&T(j)-T(i)<=45*ms)j++;let g=N.slice(i,j),gr=[];
  // note écrasée : très courte, à un ou deux demi-tons de la note qu'elle décore
  for(const x of g.slice())if(g.length>1&&x.d<95*ms&&g.some(y=>y!=x&&y.t>=x.t+8*ms&&Math.abs(y.n-x.n)<=2&&y.d>2*x.d)){g=g.filter(y=>y!=x);gr.push(x.n)}
  E.push({te:g[0].t,n:g.map(x=>({n:x.n,e:end(x)})),a:[],g:gr,vel:Math.max(...g.map(x=>x.v))});i=j}
 // doigts qui ne tombent pas tout à fait ensemble : un seul accord
 for(let k=0;k+1<E.length;k++){const a=E[k],b=E[k+1];if(!a.a.length&&!b.a.length&&b.te-a.te<75*ms&&a.n.length+b.n.length>=3&&a.n.every(x=>x.e>b.te+120*ms)&&!b.n.some(x=>a.n.some(y=>y.n==x.n))){a.n.push(...b.n);a.n.sort((x,y)=>x.n-y.n);a.vel=Math.max(a.vel,b.vel);if(b.g?.length)(a.g||=[]).push(...b.g);E.splice(k+1,1);k--}}
 for(let k=0;k+1<E.length;k++){const a=E[k],b=E[k+1],dt=(b.te-a.te)/ms;if(a.n.length==1&&!a.a.length&&dt>20&&dt<120&&a.n[0].e-b.te<60*ms&&b.n.some(y=>Math.abs(y.n-a.n[0].n)<=2&&y.n!=a.n[0].n)&&(!k||(a.te-E[k-1].te)/ms>160)&&(k+2>=E.length||(E[k+2].te-b.te)/ms>160)){(b.g||=[]).unshift(a.n[0].n);E.splice(k,1)}}
 return E}
// ---- 3. le rythme : chaque temps choisit sa grille (croches, doubles, triolets, sextolets, triples)
function quantize(E,swing){const G=[[12,0],[6,1.2],[8,1.5],[4,7],[3,14]];let i=0;while(i<E.length){const b=Math.floor((E[i].te+1.5)/24),B=b*24;let j=i;while(j<E.length&&E[j].te<B+22.5)j++;const g=E.slice(i,j);let best,bs=1e9;
  for(const[u,c]of G){let s=c,last=-1;const q=[];for(const e of g){const o=e.te-B;let p=Math.round(o/u)*u,er=Math.abs(o-p);if(u==12&&swing&&o>10.5&&o<18){p=12;er=o<12?12-o:o>17?o-17:0}p=Math.max(0,p);if(p<=last)s+=30;if(p==24)s+=3;last=p;q.push(p);s+=er*er}
   if(s<bs){bs=s;best=q}}
  g.forEach((e,k)=>e.q=B+best[k]);i=j}
 // deux attaques sur la même place : un seul accord
 const O=[];for(const e of E){const l=O.at(-1);if(l&&e.q<=l.q){for(const x of e.n)if(!l.n.some(y=>y.n==x.n))l.n.push(x);l.a=[...new Set([...l.a,...e.a])]}else O.push(e)}return O}
const tern=o=>{o=((o%24)+24)%24;return o%3!=0};
function transcribe(raw,peds,o){const ms=o.bpm*TQ/60000,bar=o.beats*TQ,key=o.key;const N=raw.map(x=>({...x})).sort((a,b)=>a.t-b.t||a.n-b.n);splitHands(N,ms);
 const pedUp=t=>{const p=peds.find(p=>p[0]<=t+1&&p[1]>t);return p?p[1]:0},ev=[],lab=[];
 for(const h of[0,1]){const E=quantize(gather(N.filter(x=>x.h==h),ms),o.swing),T=new Set();for(const e of E)if(tern(e.q))T.add(Math.floor(e.q/24));
  // fin de note : jamais au milieu d'un triolet qui n'existe pas, ni l'inverse
  const snap=(x,q)=>{let y=x-q>40?Math.round(x/24)*24:Math.round(x/12)*12;if(y<=q)y=(Math.floor(q/12)+1)*12;if(y%24&&T.has(Math.floor(y/24)))y=Math.ceil(y/24)*24;return y};
  let free=0;const vel=E.map(e=>e.vel);
  E.forEach((e,i)=>{const nx=E[i+1],qn=nx?nx.q:Infinity,a=[...e.a],mean=vel.slice(Math.max(0,i-6),i+7).reduce((s,x)=>s+x,0)/vel.slice(Math.max(0,i-6),i+7).length;if(e.vel>=98&&e.vel>mean+20)a.push('ac');
   let P=e.n;const long=nx&&!e.a.includes('gl')?P.filter(x=>x.e>=qn+20):[];
   if(long.length&&free<=e.q){const end=snap(Math.max(...long.map(x=>x.e)),e.q);if(end>qn){ev.push({t:e.q,d:end-e.q,p:long.map(x=>x.n).sort((x,y)=>x-y),h,v:1,a:long.length==P.length?a:[],g:long.length==P.length&&e.g?.length?e.g:undefined});free=end;P=P.filter(x=>!long.includes(x));if(!P.length)return}}
   const te=e.te,off=Math.max(...P.map(x=>x.e)),up=pedUp(off),real=Math.max(off,up)-te,ioi=qn-e.q;let d;
   if(real>=ioi*.55&&ioi-real<=24||ioi<12)d=ioi;else if(ioi<=24&&off-te<ioi*.45&&!up){d=ioi;a.push('st')}else d=Math.min(snap(e.q+real,e.q),qn)-e.q;
   if(e.a.includes('gl')&&nx&&ioi<=48)d=ioi;
   ev.push({t:e.q,d,p:P.map(x=>x.n).sort((x,y)=>x-y),h,v:0,a,g:e.g?.length?e.g:undefined,gn:e.gn})});
  // octaves, basse qui marche
  const V=ev.filter(e=>e.h==h&&!e.v).sort((a,b)=>a.t-b.t);let run=[];const flush=(n,x)=>{if(run.length>=n)lab.push({t:run[0].t,x});run=[]};
  for(const e of V){if(e.p.length==2&&e.p[1]-e.p[0]==12)run.push(e);else flush(3,'Octaves')}flush(3,'Octaves');
  if(h==1){for(const e of V){const l=run.at(-1),ok=e.p.length==1&&e.d==24&&e.t%24==0;if(ok&&(!l||l.t+24==e.t&&l.p[0]!=e.p[0]&&Math.abs(l.p[0]-e.p[0])<=7))run.push(e);else{flush(4,'Walking bass');if(ok)run=[e]}}flush(4,'Walking bass')}}
 ev.sort((a,b)=>a.t-b.t||a.h-b.h||a.v-b.v);
 const sym=symbols(N,peds,ev,key,ms),end=Math.max(bar,Math.ceil(Math.max(0,o.until||0,...ev.map(e=>e.t+e.d))/bar)*bar);
 sym.forEach((s,i)=>{const c=parse(s.c),n=sym[i+1]&&parse(sym[i+1].c);if(n&&!c.b&&Q[c.q][4]=='7'&&c.d.length>1&&mod(degSemi(c.d)-degSemi(n.d))==1)lab.push({t:s.t,x:'Substitution tritonique'});if(c.d=='4'&&Q[c.q][4]=='m')lab.push({t:s.t,x:'4 mineur'})});
 for(const p of peds)if(o.pedal)lab.push({t:Math.max(0,Math.round(p[0]/12)*12),x:'Ped.'});
 return{ev,sym,lab:lab.sort((a,b)=>a.t-b.t),end}}
// ---- 4. les accords écrits au-dessus
const vus=new Map(),lire=(n,k)=>{const i=k+':'+[...new Set(n)].sort((a,b)=>a-b);if(!vus.has(i)){if(vus.size>4000)vus.clear();vus.set(i,detect(n,k))}return vus.get(i)};
function symbols(N,peds,ev,key,ms){const S=[],near=t=>{let a=0,z=ev.length-1;while(a<z){const m=a+z>>1;if(ev[m].t<t)a=m+1;else z=m}const q=ev[a],p=ev[a-1];return!q?0:p&&t-p.t<=q.t-t?p.t:q.t};
 for(let i=0;i<N.length;){let j=i+1;while(j<N.length&&N[j].t-N[j-1].t<=100*ms&&N[j].t-N[i].t<420*ms)j++;const T=N[j-1].t+3*ms,cl=j-i,V=N.slice(Math.max(0,i-160),j+20);let H=V.filter(x=>x.t<=T&&x.t+x.d>T);
  const ped=peds.find(p=>p[0]<=T&&p[1]>T);if(ped){const low=V.filter(x=>x.n<55&&x.t<=T&&x.t+x.d<=T&&x.t+x.d>=ped[0]&&T-x.t<60).sort((a,b)=>b.t-a.t)[0];if(low&&!H.some(x=>x.n<=low.n))H=H.concat(low)}
  const pcs=new Set(H.map(x=>x.n%12)).size;if(pcs>=3&&(cl>=3||cl==2&&H.length>=4)){const c=lire(H.map(x=>x.n),key);if(c&&!(c.x.length&&S.length)){const t=near(N[i].t),s=str(c),l=S.at(-1);if(l&&t-l.t<12){if(H.length>=l.n&&t-l.t==0||!S.length)S[S.length-1]={t:l.t,c:s,n:H.length}}else if(!l||l.c!=s)S.push({t,c:s,n:H.length})}}i=j}
 // accompagnement brisé : on lit chaque demi-mesure où rien n'a été trouvé
 const last=ev.length?ev.at(-1).t:0,S0=S.slice();let si=0,ni=0;for(let t=0;t<=last;t+=48){while(si<S0.length&&S0[si].t<t-48)si++;while(ni<N.length&&N[ni].t<t-2)ni++;if(S0[si]?.t<t+48||S.at(-1)?.t>=t-48&&S.at(-1).t<t+48)continue;const H=[];for(let k=ni;k<N.length&&N[k].t<t+46;k++)H.push(N[k]);if(new Set(H.map(x=>x.n%12)).size<3)continue;const c=lire(H.map(x=>x.n),key);if(c&&!c.x.length)S.push({t,c:str(c),n:0})}
 return S.sort((a,b)=>a.t-b.t).filter((s,i,a)=>!i||a[i-1].c!=s.c).map(({t,c})=>({t,c}))}
// ---- 5. mise en mesures : figures, silences, liaisons, triolets
const DUR={96:['w',0],72:['h',1],48:['h',0],36:['q',1],24:['q',0],18:['8',1],12:['8',0],9:['16',1],6:['16',0],3:['32',0]},DTR={16:['q',0],8:['8',0],4:['16',0]};
function pieces(p,end,T,bar,rest){const o=[];while(p<end){const b=Math.floor(p/24),f=p%24,r=end-p,bp=(p%bar)/24;let l=0,tr=false;
  if(f==0&&!(r<24)){for(const x of[96,72,48,36,24]){if(x>r||p%bar+x>bar)continue;if(rest&&(x==72||x==36||x==48&&bp%2))continue;if(x==72&&bp>1||x==36&&(T.has(b+1)||r!=36))continue;l=x;break}}
  else if(f==12&&!T.has(b)&&r>=24&&!T.has(b+1)&&p%bar+24<=bar&&!rest)l=24;
  else{const m=Math.min(r,24-f);tr=T.has(b);for(const x of tr?[16,8,4]:rest?[12,6,3]:[18,12,9,6,3])if(x<=m&&!(rest&&f%x)&&!(x==9&&f%12)){l=x;break}if(!l)l=m}
  o.push({t:p,d:l,tr,b});p+=l}return o}
function layout(s){const bar=s.beats*TQ,nb=Math.max(1,Math.ceil(s.end/bar)),B=Array.from({length:nb},()=>[[[],[]],[[],[]]]);
 for(const h of[0,1]){const cover=s.ev.filter(e=>e.h==h&&e.v);for(const v of[0,1]){const E=s.ev.map((e,i)=>({e,i})).filter(x=>x.e.h==h&&(x.e.v||0)==v).sort((a,b)=>a.e.t-b.e.t);const T=new Set(),mark=t=>{if(tern(t))T.add(Math.floor(t/24))};for(const{e}of E){mark(e.t);mark(e.t+e.d)}
   const put=(a,z,ex)=>{while(a<z){const lim=Math.min(z,(Math.floor(a/bar)+1)*bar),ps=ex.i===undefined&&a%bar==0&&lim-a==bar&&!ex.ghost?[{t:a,d:bar,full:true,b:a/24}]:pieces(a,lim,T,bar,ex.i===undefined);for(const p of ps)if(B[p.t/bar|0])B[p.t/bar|0][h][v].push({...p,...ex,first:p.t==ex.s,last:p.t+p.d==ex.z});a=lim}};
   let c=0;for(const{e,i}of E){let t=Math.max(e.t,c);if(t>c)gap(c,t);put(t,e.t+e.d,{i,s:t,z:e.t+e.d});c=Math.max(c,e.t+e.d)}gap(c,nb*bar);
   function gap(a,z){// un silence couvert par une note tenue de l'autre voix ne s'écrit pas
    if(v)return put(a,z,{ghost:true});const cut=[a,z];for(const k of cover)for(let x of[k.t,k.t+k.d]){if(x%24&&tern(x)!=T.has(Math.floor(x/24)))x=Math.ceil(x/24)*24;if(x>a&&x<z)cut.push(x)}cut.sort((x,y)=>x-y);for(let q=0;q+1<cut.length;q++)if(cut[q]<cut[q+1])put(cut[q],cut[q+1],{ghost:cover.some(k=>k.t<=cut[q]&&k.t+k.d>=cut[q+1])})}}
   for(const b of B)if(!b[h][1].some(x=>x.i!==undefined)){b[h][1]=[];}}return B}
const symAt=(s,t)=>{let c=null;for(const x of s.sym){if(x.t>t)break;if(x.c)c=x.c}return c};
// orthographe d'une note : [lettre, altération, octave]
function spell(n,s,t){const c=symAt(s,t),iv=mod(n-s.key),sc=LPC.indexOf(iv),q=c&&parse(c),x=q&&(sc<0||Q[q.q][1].includes(mod(iv-degSemi(q.d))))?noteIn(n,q,s.key,{}):sc>=0?spellStep(s.key,n%12,sc,{}):n%12==mod(s.key+6)?spellStep(s.key,n%12,3,{}):noteTxt(KEYS[n%12],{}),a=x[1]=='♯'?1:x[1]=='♭'?-1:0;return[x[0],a,(n-a-LPC[LET.indexOf(x[0])])/12-1]}
const symTxt=(x,s,p)=>x.x??cname(parse(x.c),s.key,p);
// ---- 6. MusicXML, pour MuseScore, Sibelius, Finale
function musicXML(s){const B=layout(s),x=t=>String(t).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c])),bar=s.beats*TQ,FIF={0:0,1:-5,2:2,3:-3,4:4,5:-1,6:-6,7:1,8:-4,9:3,10:-2,11:5},TY={w:'whole',h:'half',q:'quarter',8:'eighth',16:'16th',32:'32nd'};
 const pit=(n,t)=>{const[l,a,o]=spell(n,s,t);return`<pitch><step>${l}</step>${a?`<alter>${a}</alter>`:''}<octave>${o}</octave></pitch>`};
 let out='';B.forEach((b,m)=>{let z=`<measure number="${m+1}">`;if(!m)z+=`<attributes><divisions>24</divisions><key><fifths>${FIF[s.key]}</fifths></key><time><beats>${s.beats}</beats><beat-type>4</beat-type></time><staves>2</staves><clef number="1"><sign>G</sign><line>2</line></clef><clef number="2"><sign>F</sign><line>4</line></clef></attributes><direction placement="above"><direction-type><metronome><beat-unit>quarter</beat-unit><per-minute>${s.bpm}</per-minute></metronome></direction-type><staff>1</staff><sound tempo="${s.bpm}"/></direction>`;
  const at=(a,f)=>a.filter(q=>q.t>=m*bar&&q.t<(m+1)*bar).map(f).join('');
  z+=at(s.sym,q=>{const of=q.t-m*bar;if(!q.c)return`<direction placement="above"><direction-type><words font-weight="bold">${x(q.x)}</words></direction-type><offset>${of}</offset><staff>1</staff></direction>`;const c=parse(q.c),el=(d,w)=>{const t=degNote(d,s.key,{}),a=t[1]=='♯'?1:t[1]=='♭'?-1:0;return`<${w}><${w}-step>${t[0]}</${w}-step>${a?`<${w}-alter>${a}</${w}-alter>`:''}</${w}>`},K={M:'major',m:'minor',7:'dominant',s:'suspended-fourth',o:'diminished',h:'half-diminished','+':'augmented'};
   return`<harmony>${el(c.d,'root')}<kind text="${x(Q[c.q][0].replace(/♭/g,'b').replace(/♯/g,'#'))}">${K[Q[c.q][4]]}</kind>${c.b?el(c.b,'bass'):''}<offset>${of}</offset><staff>1</staff></harmony>`});
  z+=at(s.lab,q=>`<direction placement="below"><direction-type><words font-style="italic">${x(q.x)}</words></direction-type><offset>${q.t-m*bar}</offset><staff>2</staff></direction>`);
  let firstV=true;for(const h of[0,1])for(const v of[0,1]){const V=b[h][v];if(!V.length)continue;if(!firstV)z+=`<backup><duration>${bar}</duration></backup>`;firstV=false;const vo=h*4+v+1;
   V.forEach((p,k)=>{if(p.ghost){z+=`<forward><duration>${p.d}</duration><voice>${vo}</voice><staff>${h+1}</staff></forward>`;return}
    const[ty,dot]=p.full?['w',0]:p.tr?DTR[p.d]:DUR[p.d],ti=p.full?'':`<type>${TY[ty]}</type>${dot?'<dot/>':''}`+(p.tr?'<time-modification><actual-notes>3</actual-notes><normal-notes>2</normal-notes></time-modification>':''),tu=p.tr?(!(V[k-1]?.tr&&V[k-1].b==p.b)?'<tuplet type="start"/>':'')+(!(V[k+1]?.tr&&V[k+1].b==p.b)?'<tuplet type="stop"/>':''):'',tail=`<voice>${vo}</voice>${ti}<staff>${h+1}</staff>`;
    if(p.i===undefined){z+=`<note><rest${p.full?' measure="yes"':''}/><duration>${p.d}</duration>${tail}${tu?`<notations>${tu}</notations>`:''}</note>`;return}
    const e=s.ev[p.i];if(p.first&&e.g)for(const g of e.g)z+=`<note><grace slash="yes"/>${pit(g,p.t)}<voice>${vo}</voice><type>eighth</type><staff>${h+1}</staff></note>`;
    e.p.forEach((n,q)=>{const A=e.a||[],ar=(A.includes('st')?'<staccato/>':'')+(A.includes('ac')?'<accent/>':'')+(A.includes('te')?'<tenuto/>':''),no=(p.last?'':'<tied type="start"/>')+(p.first?'':'<tied type="stop"/>')+(q?'':tu)+(p.first?(A.includes('arp')?'<arpeggiate/>':'')+(q?'':(A.includes('tr')?'<ornaments><trill-mark/></ornaments>':'')+(ar?`<articulations>${ar}</articulations>`:'')+(A.includes('fe')?'<fermata/>':'')):'');
     z+=`<note>${q?'<chord/>':''}${pit(n,e.t)}<duration>${p.d}</duration>${p.first?'':'<tie type="stop"/>'}${p.last?'':'<tie type="start"/>'}${tail}${no?`<notations>${no}</notations>`:''}</note>`})})}
  if(m==B.length-1)z+='<barline location="right"><bar-style>light-heavy</bar-style></barline>';out+=z+'</measure>'});
 return`<?xml version="1.0" encoding="UTF-8"?>\n<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">\n<score-partwise version="4.0"><work><work-title>${x(s.name)}</work-title></work><identification><creator type="composer">${x(s.author||'')}</creator><encoding><software>JB ChordPilot, by JB Praise</software></encoding></identification><part-list><score-part id="P1"><part-name>Piano</part-name></score-part></part-list><part id="P1">${out}</part></score-partwise>`}
const okScore=s=>{if(!s||!Array.isArray(s.ev))return null;const I=(n,a,b,d)=>Number.isInteger(n)&&n>=a&&n<=b?n:d,X=(t,n)=>typeof t=='string'?t.slice(0,n):'',beats=I(s.beats,3,4,4),ok=e=>e&&Number.isInteger(e.t)&&e.t>=0&&e.t<960000;
 const R=(q,n,max)=>(Array.isArray(q)?q:[]).filter(x=>Array.isArray(x)&&x.length==n&&x.every(y=>Number.isFinite(y)&&y>=0&&y<1e6)).slice(0,max);
 return{raw:R(s.raw,4,60000).filter(x=>x[2]<128&&x[3]<128),ped:R(s.ped,2,20000),id:X(s.id,40)||Math.random().toString(36).slice(2),name:X(s.name,80)||'Partition',author:X(s.author,80),key:I(s.key,0,11,0),bpm:I(s.bpm,30,260,80),beats,swing:!!s.swing,end:I(s.end,beats*24,960000,beats*24),
  ev:s.ev.filter(e=>ok(e)&&I(e.d,1,9600,0)&&Array.isArray(e.p)&&e.p.length&&e.p.every(n=>I(n,0,127,-1)>=0)).map(e=>({t:e.t,d:e.d,p:e.p.slice(0,10),h:e.h?1:0,v:e.v?1:0,a:(Array.isArray(e.a)?e.a:[]).filter(a=>Object.hasOwn(SIGNS,a)),...(Array.isArray(e.g)&&e.g.length?{g:e.g.filter(n=>I(n,0,127,-1)>=0).slice(0,4)}:{}),...(I(e.gn,0,127,-1)>=0?{gn:e.gn}:{})})),
  sym:(s.sym||[]).filter(q=>ok(q)&&(okChord(q.c)||typeof q.x=='string')).map(q=>q.c&&okChord(q.c)?{t:q.t,c:fixOld(q.c)}:{t:q.t,x:X(q.x,30)}),lab:(s.lab||[]).filter(q=>ok(q)&&typeof q.x=='string').map(q=>({t:q.t,x:X(q.x,60)}))}};
