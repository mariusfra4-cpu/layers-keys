'use strict';
// Théorie : degrés, noms, positions des mains, reconnaissance. Partagé par le chef et les membres.
const SEMI={1:0,2:2,3:4,4:5,5:7,6:9,7:11},LET='CDEFGAB',LPC=[0,2,4,5,7,9,11],SOL=['Do','Ré','Mi','Fa','Sol','La','Si'];
const KEYS=['C','Db','D','Eb','E','F','Gb','G','Ab','A','Bb','B'],DEG=['1','b2','2','b3','3','4','#4','5','b6','6','b7','7'];
const ROM=['','I','II','III','IV','V','VI','VII'];
// qualité : [suffixe, toutes les notes, main droite, notes indispensables, famille]
const Q={
'':['',[0,4,7],[0,4,7],[4],'M'],add9:['add9',[0,4,7,2],[2,4,7],[4,2],'M'],maj7:['maj7',[0,4,7,11],[0,4,7,11],[4,11],'M'],maj9:['maj9',[0,4,7,11,2],[4,7,11,2],[4,11],'M'],
'6/9':['6/9',[0,4,7,9,2],[4,7,9,2],[4,9],'M'],'maj9#11':['maj9♯11',[0,4,7,11,2,6],[4,11,2,6],[4,11,6],'M'],
m:['m',[0,3,7],[0,3,7],[3],'m'],m6:['m6',[0,3,7,9],[0,3,7,9],[3,9],'m'],m7:['m7',[0,3,7,10],[0,3,7,10],[3,10],'m'],m9:['m9',[0,3,7,10,2],[3,7,10,2],[3,10],'m'],m11:['m11',[0,3,7,10,2,5],[3,10,2,5],[3,10,5],'m'],
7:['7',[0,4,7,10],[0,4,7,10],[4,10],'7'],9:['9',[0,4,7,10,2],[4,7,10,2],[4,10],'7'],13:['13',[0,4,7,10,2,9],[4,10,2,9],[4,10],'7'],
'7b9':['7♭9',[0,4,7,10,1],[4,7,10,1],[4,10],'7'],'7#9':['7♯9',[0,4,7,10,3],[4,7,10,3],[4,10],'7'],'7#5#9':['7♯9♯5',[0,4,8,10,3],[4,8,10,3],[4,10],'7'],'13b9':['13♭9',[0,4,7,10,1,9],[4,10,1,9],[4,10],'7'],
sus4:['sus4',[0,5,7],[0,5,7],[5],'s'],'7sus':['7sus4',[0,5,7,10],[0,5,7,10],[5,10],'s'],'9sus':['9sus4',[0,5,7,10,2],[5,7,10,2],[5,10],'s'],
dim:['dim',[0,3,6],[0,3,6],[3,6],'o'],dim7:['dim7',[0,3,6,9],[0,3,6,9],[3,6],'o'],m7b5:['m7♭5',[0,3,6,10],[0,3,6,10],[3,6,10],'h'],aug:['aug',[0,4,8],[0,4,8],[4,8],'+'],
// couleurs ajoutées pour la précision ; le dernier champ liste les notes facultatives (la quinte l'est par défaut)
5:['5',[0,7],[0,7],[7],'M',[]],6:['6',[0,4,7,9],[0,4,7,9],[4,9],'M'],sus2:['sus2',[0,2,7],[0,2,7],[2],'s',[]],'add#11':['add♯11',[0,4,7,6],[4,6,7],[4,6],'M',[]],add11:['add11',[0,4,7,5],[4,5,7],[4,5],'M',[]],
'maj7#11':['maj7♯11',[0,4,7,11,6],[4,6,7,11],[4,11,6],'M'],maj13:['maj13',[0,4,7,11,2,9],[4,11,2,9],[4,11],'M',[7,2]],'maj13#11':['maj13♯11',[0,4,7,11,2,6,9],[4,6,9,11],[4,11,6],'M',[7,2]],
'maj7#5':['maj7♯5',[0,4,8,11],[0,4,8,11],[4,8,11],'+'],'maj9#5':['maj9♯5',[0,4,8,11,2],[4,8,11,2],[4,8,11],'+'],
madd9:['madd9',[0,3,7,2],[2,3,7],[3,2],'m'],'m6/9':['m6/9',[0,3,7,9,2],[3,7,9,2],[3,9],'m'],m13:['m13',[0,3,7,10,2,5,9],[3,10,2,9],[3,10,9],'m',[7,2,5]],m7b9:['m7♭9',[0,3,7,10,1],[3,7,10,1],[3,10,1],'m'],m7b13:['m7♭13',[0,3,7,10,8],[3,7,8,10],[3,10,8],'m',[]],
mMaj7:['m(maj7)',[0,3,7,11],[0,3,7,11],[3,11],'m'],mMaj9:['m(maj9)',[0,3,7,11,2],[3,7,11,2],[3,11],'m'],m9b5:['m9♭5',[0,3,6,10,2],[3,6,10,2],[3,6,10],'h',[]],m11b5:['m11♭5',[0,3,6,10,5,2],[3,6,10,5],[3,6,10,5],'h',[2]],
'7b5':['7♭5',[0,4,6,10],[0,4,6,10],[4,6,10],'7'],'7#11':['7♯11',[0,4,7,10,6],[4,6,7,10],[4,10,6],'7',[]],'9#11':['9♯11',[0,4,7,10,2,6],[4,10,2,6],[4,10,6],'7'],'13#11':['13♯11',[0,4,7,10,2,6,9],[4,10,6,9],[4,10,6],'7',[7,2]],
11:['11',[0,4,7,10,2,5],[4,10,2,5],[4,10,5],'7',[7,2]],'7#5':['7♯5',[0,4,8,10,7],[0,4,8,10],[4,8,10],'7'],'9#5':['9♯5',[0,4,8,10,2,7],[4,8,10,2],[4,8,10],'7'],
'7b9#5':['7♭9♯5',[0,4,8,10,1,7],[4,8,10,1],[4,10],'7'],'7b9#9':['7♭9♯9',[0,4,7,10,1,3],[4,10,1,3],[4,10],'7'],'7b9#9#5':['7♭9♯9♯5',[0,4,8,10,1,3,7],[4,8,10,1,3],[4,10],'7'],
'7b9#11':['7♭9♯11',[0,4,7,10,1,6],[4,10,1,6],[4,10],'7'],'7#9#11':['7♯9♯11',[0,4,7,10,3,6],[4,10,3,6],[4,10],'7'],'13b9#11':['13♭9♯11',[0,4,7,10,1,6,9],[4,10,1,6,9],[4,10],'7'],'13#9':['13♯9',[0,4,7,10,3,9],[4,10,3,9],[4,10],'7'],
'7#9#5#11':['7♯9♯5♯11',[0,4,8,10,3,6,7],[4,8,10,3,6],[4,10],'7'],
'13sus':['13sus4',[0,5,7,10,2,9],[5,10,2,9],[5,10],'s',[7,2]],'7susb9':['7sus4♭9',[0,5,7,10,1],[5,7,10,1],[5,10,1],'s'],dimMaj7:['dim(maj7)',[0,3,6,11],[0,3,6,11],[3,6,11],'o']};
// notes facultatives des couleurs de départ
Object.entries({13:[7,2],m11:[7,2],'7#5#9':[7]}).forEach(([q,o])=>Q[q][5]=o);Q['7#5#9'][1]=[0,4,8,10,3,7];
// sur quelle « marche » de la gamme s'écrit chaque intervalle (pour l'orthographe)
const STEP={0:0,1:1,2:1,3:2,4:2,5:3,6:4,7:4,8:4,9:5,10:6,11:6};
const mod=n=>((n%12)+12)%12;
const degSemi=d=>mod(SEMI[d.slice(-1)]+(d[0]=='b'?-1:d[0]=='#'?1:0));
const pretty=s=>s.replace(/b/g,'♭').replace(/#/g,'♯');
const esc=s=>String(s??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const pcache=new Map();
function parse(s){let c=pcache.get(s);if(!c){const i=s.indexOf(':'),a=i<0?s:s.slice(0,i),q=i<0?'':s.slice(i+1),[d,b]=a.split('/');c={d,q,b};pcache.set(s,c)}return c}
const okChord=s=>{if(typeof s!='string'||s.length>20)return false;const c=parse(s);return DEG.includes(c.d)&&Object.hasOwn(Q,c.q)&&(c.b===undefined||DEG.includes(c.b))};
const str=c=>c.d+(c.b?'/'+c.b:'')+(c.q?':'+c.q:'');
// p = préférences d'affichage {fr: Do Ré Mi, rom: chiffres romains}
const noteTxt=(n,p)=>(p.fr?SOL[LET.indexOf(n[0])]:n[0])+pretty(n.slice(1));
function spellStep(key,pc,step,p){const l=(LET.indexOf(KEYS[key][0])+step)%7;let x=mod(pc-LPC[l]);if(x>6)x-=12;
 // Do♭, Fa♭, Mi♯, Si♯ : seulement s'ils sont dans la gamme, sinon le nom simple
 if(x&&LPC.includes(pc)&&LPC[step%7]!=mod(pc-key))return noteTxt(KEYS[pc],p);return noteTxt(Math.abs(x)>1?KEYS[pc]:LET[l]+(x<0?'b':x>0?'#':''),p)}
const degNote=(d,key,p)=>spellStep(key,mod(key+degSemi(d)),+d.slice(-1)-1,p);
const cname=(c,key,p)=>degNote(c.d,key,p)+Q[c.q][0]+(c.b?'/'+noteIn(mod(key+degSemi(c.b)),c,key,p):'');
const keyName=(k,p)=>noteTxt(KEYS[k],p);
function degTxt(d,q,p){const acc=d.length>1?pretty(d[0]):'';if(!p.rom)return acc+d.slice(-1);const r=ROM[+d.slice(-1)],f=Q[q][4];return acc+('moh'.includes(f)?r.toLowerCase():r)}
// en romain, les minuscules disent déjà « mineur » : ii9 et non iim9
function sufTxt(q,p){if(!p.rom)return Q[q][0];return{dim:'°',dim7:'°7',m7b5:'ø7',aug:'+'}[q]??(Q[q][4]=='m'?Q[q][0].slice(1):Q[q][0])}
// la basse s'écrit d'après l'accord : 6/♯1 (tierce du 6), jamais 6/♭2
const bassDeg=c=>{const iv=mod(degSemi(c.b)-degSemi(c.d)),n=(+c.d.slice(-1)-1+STEP[iv])%7,x=mod(degSemi(c.b)-LPC[n]);return x==0?String(n+1):x==1?'#'+(n+1):x==11?'b'+(n+1):c.b};
const bassTxt=(c,p)=>c.b?'/'+degTxt(bassDeg(c),'',p):'';
const degShort=(c,p)=>degTxt(c.d,c.q,p)+bassTxt(c,p);
const degHTML=(c,p)=>{const s=sufTxt(c.q,p);return degTxt(c.d,c.q,p)+(s?`<sup>${s}</sup>`:'')+bassTxt(c,p)};
function noteIn(n,c,key,p){const r=degSemi(c.d),iv=mod(n-key-r);let st=STEP[iv];
 if(iv==3&&Q[c.q][4]=='7')st=1;if(iv==9&&c.q=='dim7')st=6;if(iv==6&&c.q.includes('#11'))st=3;
 return spellStep(key,mod(n),(+c.d.slice(-1)-1+st)%7,p)}
// ---- positions : la main droite bouge le moins possible
function voice(c,key,prev){const r=mod(key+degSemi(c.d)),b=mod(key+degSemi(c.b||c.d)),pcs=[...new Set(Q[c.q][2].map(i=>mod(r+i)))].sort((x,y)=>x-y);let best,bs=1e9;
 for(let i=0;i<pcs.length;i++)for(const o of[48,60,72]){let p=o+pcs[i];const n=[p];for(let j=1;j<pcs.length;j++){p++;while(mod(p)!=pcs[(i+j)%pcs.length])p++;n.push(p)}
  if(n[0]<55||n.at(-1)>81)continue;const mean=n.reduce((x,y)=>x+y)/n.length;let s=Math.abs(mean-66)*.35;
  if(prev)s+=n.reduce((t,x)=>t+Math.min(...prev.R.map(y=>Math.abs(x-y))),0)+prev.R.reduce((t,x)=>t+Math.min(...n.map(y=>Math.abs(x-y))),0);
  if(s<bs){bs=s;best=n}}
 return tight(b,best)}
// la basse reste tout près de la main droite : juste dessous, jamais au fond du clavier
function nearBass(b,lo){let n=48+mod(b);while(n>=lo-1&&n>52)n-=12;return n}
// deux mains serrées : la main droite descend si elle est loin, et laisse la place à la basse
function tight(b,R){R=[...R].sort((x,y)=>x-y);while(R[0]>64)R=R.map(m=>m-12);const B=nearBass(b,R[0]);return{L:[B],R:[...new Set(R.map(m=>m<=B+1?m+12:m))].sort((x,y)=>x-y)}}
function moves(a,b,ca,cb,key,p){const from=a.R.filter(n=>!b.R.includes(n)),to=b.R.filter(n=>!a.R.includes(n)),bass=a.L[0]==b.L[0]?'garde '+noteIn(a.L[0],ca,key,p):noteIn(a.L[0],ca,key,p)+' → '+noteIn(b.L[0],cb,key,p);
 if(!from.length&&!to.length)return{n:0,rh:['ne bouge pas'],lh:bass};
 if(from.length==to.length)return{n:from.length,rh:from.map((x,i)=>noteIn(x,ca,key,p)+' → '+noteIn(to[i],cb,key,p)),lh:bass};
 return{n:-1,rh:[b.R.map(n=>noteIn(n,cb,key,p)).join(' ')],lh:bass}}
// ---- reconnaissance
// Toutes les fondamentales et toutes les couleurs sont comparées. Une note jouée que le nom n'explique pas coûte très cher :
// on préfère toujours le nom qui dit tout. S'il reste une note en trop, elle est donnée dans « x » et affichée.
// m7♭13 n'est pas cherché : A F G C, c'est Fadd9/A ; avec E, c'est Fmaj9/A
const QL=Object.keys(Q).filter(q=>q!='m7b13').map(q=>{const[,all,,,,o]=Q[q],opt=o||[7];return{q,all:new Set(all),need:all.filter(i=>i&&!opt.includes(i)&&!(i==7&&all.includes(8))),opt:opt.filter(i=>all.includes(i)&&!(i==7&&all.includes(8))),w:all.length*.12}});
function detect(notes,key){if(notes.length<3)return null;const bass=mod(Math.min(...notes)-key),set=[...new Set(notes.map(n=>mod(n-key)))];if(set.length<2)return null;
 let best=null,bs=1e9;for(let r=0;r<12;r++){const iv=set.map(x=>mod(x-r)),has=new Set(iv);for(const t of QL){let s=t.w+(r==bass?0:has.has(0)?1.7:6);
   for(const i of iv)if(!t.all.has(i))s+=3;for(const i of t.need)if(!has.has(i))s+=3.6;for(const i of t.opt)if(!has.has(i))s+=.35;
   if(!has.has(7)&&!t.opt.includes(7)&&t.all.has(7)&&!t.all.has(8))s+=2;
   if(s<bs-.001){bs=s;best={d:DEG[r],q:t.q,b:r==bass?undefined:DEG[bass],x:iv.filter(i=>!t.all.has(i))}}}}
 if(set.length==2&&best.q!='5')return null;return add9Bass(set,bass,best)||best}
// un add9 posé sur une basse garde son nom : Fadd9/A, Fadd9/B♭. Sauf si la basse porte déjà un accord clair (Gm11, G9sus4, F9/E♭).
function add9Bass(set,bass,o){if(set.length<4||set.length>5)return null;for(let r=0;r<12;r++)for(const[q,t]of[['add9',4],['madd9',3]]){const c=[0,2,t,7].map(i=>mod(r+i)),own=c.includes(bass);if(set.length!=(own?4:5)||!c.every(x=>set.includes(x))||r==bass)continue;
  const weak=own?bass==mod(r+t)&&(o.q=='maj13'||o.b):o.x.length||o.b&&'mMs'.includes(Q[o.q][4])&&DEG[r]!=o.d||o.q=='11'&&o.b;if(weak)return{d:DEG[r],q,b:DEG[bass],x:[]}}return null}
// ce qui a été retenu avec l'ancien nom est relu avec le bon
const fixOld=s=>{const c=typeof s=='string'?parse(s):{};if(c.q!='m7b13'||c.b||!DEG.includes(c.d))return s;return str({d:DEG[mod(degSemi(c.d)+8)],q:'add9',b:c.d})};
const heard=(c,key,p)=>cname(c,key,p)+(c.x?.length?' ('+c.x.map(i=>'+'+noteTxt(KEYS[mod(key+degSemi(c.d)+i)],p)).join(' ')+')':'');
function matches(c,notes,key,noBass){if(notes.length<(noBass?2:3))return false;const r=degSemi(c.d),set=new Set(notes.map(n=>mod(n-key)));
 if(!Q[c.q][3].every(i=>set.has(mod(r+i))))return false;
 if(!noBass&&mod(Math.min(...notes)-key)!=degSemi(c.b||c.d))return false;
 return[...set].filter(x=>!Q[c.q][1].some(i=>mod(r+i)==x)).length<=1}
const same=(a,b)=>a.d==b.d&&(a.b||a.d)==(b.b||b.d)&&Q[a.q][4]==Q[b.q][4];
// substitution tritonique : une dominante qui descend d'une quinte peut passer par le demi-ton au-dessus
function tritone(c,after){if(!c||!after||c.b||Q[c.q][4]!='7'||mod(degSemi(c.d)-degSemi(after.d))!=7)return null;return{d:DEG[mod(degSemi(c.d)+6)],q:'13'}}
const PROGS=[['2-5-1','Retour au 1','2:m9 5:13 1:maj9'],['5-1-4','Passage au 4','5:m9 1:13 4:maj9'],['7-3-6','Passage au 6','7:m7b5 3:7#5#9 6:m9'],['3-6-2','Passage au 2','3:m7b5 6:7b9 2:m9'],['3-6-2-5-1','Grand retour','3:m7 6:7#5#9 2:m9 5:13 1:6/9'],['1-6-2-5','Tourne','1:maj9 6:m9 2:m9 5:9sus'],['1-3-4-♯4-5','Montée gospel','1 1/3 4 #4:dim7 1/5'],['3-♭3-2-♭2-1','Descente chromatique','3:m7 b3:dim7 2:m9 b2:13 1:maj9'],['4-5-3-6','Adoration','4:maj9 5:13 3:m7 6:m9'],['6-4-1-5','Adoration simple','6:m7 4:maj7 1 5'],['4-4m-1','4 mineur','4 4:m6 1'],['4m-♭7-1','Retour par le ♭7','4:m9 b7:13 1:maj9'],['♭6-♭7-1','Victoire','b6 b7 1'],['1-4-1-5','Louange rapide','1:9 4:9 1:9 5:9']].map(([n,t,c])=>({n,t,c:c.split(' ')}));
// un accord écrit à la main (« Fm7 », « E7#9#5 », « Ab/C », « Sibm9 ») redevient un accord que le guide comprend
function readChord(t,key){const m=String(t).trim().replace(/♭/g,'b').replace(/♯/g,'#').match(/^(Sol|Do|R[eé]|Mi|Fa(?!dd|ug)|La|Si|[A-G])([#b]?)(.*?)(?:\/(Sol|Do|R[eé]|Mi|Fa(?!dd|ug)|La|Si|[A-G])([#b]?))?$/);if(!m)return null;
 const pc=(l,a)=>{const i=LET.includes(l)?LET.indexOf(l):SOL.findIndex(x=>x.replace('é','e')==l.replace('é','e'));return mod(LPC[i]+(a=='#'?1:a=='b'?-1:0))},nq=x=>x.toLowerCase().replace(/[()\s]/g,'').replace(/^(min|-)/,'m').replace(/^mmaj/,'m_maj').replace(/^(δ|ma7)/,'maj7').replace('sus4','sus').replace(/^°/,'dim').replace(/^\+/,'aug').replace(/^ø7?/,'m7b5');
 const raw=m[3].replace(/^M(?=7|9|13|$)/,'maj').replace('6/9','69'),w=nq(raw)=='maj'?'':nq(raw),q=Object.keys(Q).find(k=>nq(Q[k][0].replace(/♭/g,'b').replace(/♯/g,'#').replace('6/9','69'))==w);if(q===undefined)return null;
 const r=mod(pc(m[1],m[2])-key),b=m[4]?mod(pc(m[4],m[5])-key):r;return{d:DEG[r],q,b:b==r?undefined:DEG[b]}}
// accords de passage entre deux accords : [nom, style, accords]. « a » peut manquer.
function passages(a,b){const t=degSemi(b.d),f=Q[b.q][4],mi='mho'.includes(f),D=n=>DEG[mod(t+n)],from=a?mod(t-degSemi(a.d)):-1,o=[],add=(n,s,...c)=>{c=c.filter(Boolean);if(!c.length||o.some(x=>x[2].join()==c.join()))return;const e=str(b),k=a&&str(a);if(c[0]==k||c.at(-1)==e||c.at(-1)==k&&c.length==1)return;o.push([n,s,c])};
 const v=D(7),ii=D(2);
 if(a&&from==5&&!'mho'.includes(Q[a.q][4]))add('Basse sur la tierce','Worship',a.d+'/'+DEG[mod(degSemi(a.d)+4)]);
 if(a&&from==9&&!'mho'.includes(Q[a.q][4]))add('Descente de basse','Worship',D(10)+'/'+D(2));
 add('2-5 qui prépare','Gospel',ii+(mi?':m7b5':':m9'),v+(mi?':7#5#9':':13'));
 if(!mi)add('Suspendu, très doux','Worship',D(5)+'/'+v);
 add('Dominante tendue','Gospel',v+(mi?':7#5#9':':13b9'));
 add('Substitution tritonique','Gospel jazz',D(1)+':13');
 add('2-5 avec triton','Gospel jazz',ii+(mi?':m7b5':':m9'),D(1)+':13');
 add('Diminué qui monte','Gospel',D(11)+':dim7');
 if(!mi)add('4 mineur, retour par le ♭7','Gospel',D(5)+':m9',D(10)+':13');
 if(b.d=='1'&&!mi)add('Grand retour 3-6-2-5','Gospel','3:m7','6:7#5#9','2:m9','5:13');
 add('Glissement par le haut','Gospel',D(1)+(b.q?':'+b.q:''));
 add('Glissement par le bas','Gospel',D(11)+(b.q?':'+b.q:''));
 return o}
// ---- quelle gamme ? Un accord retenu est noté par rapport à Do ; relC() le relit dans une gamme.
const shiftC=(s,k)=>{const c=parse(s),m=d=>DEG[mod(degSemi(d)-k)];return str({d:m(c.d),q:c.q,b:c.b&&m(c.b)})},relC=shiftC,absC=(s,k)=>shiftC(s,-k);
// place naturelle de chaque famille d'accord dans une gamme gospel (0 à 11 demi-tons du 1)
const FIT={M7:{0:3,5:3,8:.6,10:.6,1:.4},M:{0:3,5:2.6,7:2.4,8:.9,10:.9,3:.3},m:{2:3,9:3,4:2.6,7:1.1,5:1,11:.2},7:{7:3,0:1.7,2:1.2,4:1.5,9:1.8,11:.8,5:1.4,1:1,8:.6,10:1},s:{7:2.6,0:1,2:1,5:.6,9:.6},h:{11:2,4:1.3,2:1.2,6:1.2,9:.5},o:{6:1.1,1:1,8:1,11:1,3:1},'+':{7:1.2,0:.8,4:.8}};
function fitKey(s,k){const c=parse(s),f=Q[c.q][4],F=f=='M'&&Q[c.q][1].includes(11)?FIT.M7:FIT[f];return F[mod(degSemi(c.d)-k)]??-1.5}
function linkKey(a,b,k){const x=parse(a),y=parse(b),d=mod(degSemi(x.d)-k),e=mod(degSemi(y.d)-k),f=Q[x.q][4],g=Q[y.q][4],pc=x.b?mod(degSemi(x.b)-k):-1;let s=0;
 if(e==0&&g=='M'&&(d==7&&'7s+M'.includes(f)||pc==7))s+=2.6;if(e==0&&g=='M'&&(d==1&&f=='7'||d==10&&'7M'.includes(f)||d==5&&f=='m'))s+=1.8;if(d==2&&f=='m'&&e==7&&'7s'.includes(g))s+=1.2;if(d==5&&f=='M'&&e==0&&g=='M')s+=.9;if(e==0&&f=='7'&&g=='7'&&d==5)s+=1.3;if(e==0&&d==6&&f=='o')s+=1.6;if(d==5&&e==6&&g=='o')s+=1.2;if(e==9&&g=='m'&&d==4&&f=='7')s+=1.2;return s}
// la meilleure gamme pour chaque accord, en suivant toute la suite : un changement de ton doit se mériter
function keysOf(H){if(!H.length)return[];let S=Array.from({length:12},(_,k)=>fitKey(H[0],k)*1.25+(parse(H[0]).d==DEG[k]&&'M7'.includes(Q[parse(H[0]).q][4])?1:0)),B=[];const J=7;for(let i=1;i<H.length;i++){const m=Math.max(...S),mi=S.indexOf(m),N=[],P=[];for(let k=0;k<12;k++){const st=S[k]+linkKey(H[i-1],H[i],k),mv=m-J;P[k]=st>=mv?k:mi;N[k]=Math.max(st,mv)+fitKey(H[i],k)}S=N;B.push(P)}
 let k=S.indexOf(Math.max(...S));const o=[k];for(let i=B.length-1;i>=0;i--){k=B[i][k];o.unshift(k)}return o}
// une suite qui tourne : renvoie [début, longueur] de la boucle à la fin de l'historique
function loopOf(H){const n=H.length;for(let l=2;l<=16&&2*l<=n;l++){let i=0;while(i<l&&H[n-1-i]==H[n-1-l-i])i++;if(i<l)continue;let a=n-2*l;while(a>0&&H[a-1]==H[a-1+l])a--;return[a,l]}return null}
