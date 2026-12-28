'use strict';
// L'oreille : des notes entendues par l'IA (une ligne de 88 notes toutes les 11,6 ms) aux accords, dans l'ordre, avec leur temps.
const EFPS=22050/256;
// les accords qu'on cherche d'abord : peu de familles, la couleur vient ensuite
const EQ=[['',0],['m',0],['7',.1],['maj7',.1],['m7',.05],['9',.35],['maj9',.3],['m9',.3],['add9',.3],['6/9',.55],['7sus',.3],['9sus',.35],['sus4',.35],['13',.6],['7b9',.6],['7#5#9',.6],['dim7',.35],['m7b5',.3],['m6',.45],['m11',.65],['13b9',.8],['7#9',.7],['9#11',.9],['maj9#11',.8],['aug',.7],['6',.5],['madd9',.5],['sus2',.7],['11',1]];
// profil d'un morceau de temps : aigu (12 notes), basse (12 notes)
function profile(F,a,b){const up=new Float32Array(12),lo=new Float32Array(12),n=new Float32Array(88);for(let t=a;t<b;t++)for(let k=0;k<88;k++)n[k]+=F[t*88+k];
 for(let k=0;k<88;k++)n[k]/=(b-a)*255||1;
 for(let k=0;k<88;k++){const m=k+21,p=m%12,g=n[k]-.28*Math.max(k>=12?n[k-12]:0,k>=19?n[k-19]:0,k>=24?n[k-24]:0);if(m>=43&&m<=86)up[p]=Math.max(up[p],g*(m>79?.8:1));if(m<=55)lo[p]=Math.max(lo[p],n[k]*(m<=50?1:1-(m-50)*.13))}return{up,lo,n}}
const EC=[];for(let r=0;r<12;r++)for(const[q,w]of EQ){const all=new Set(Q[q][1].map(i=>(r+i)%12)),need=new Set([r,...Q[q][3].map(i=>(r+i)%12)]);for(const b of[0,...Q[q][1].filter(i=>i&&[3,4,7,10,2,5].includes(i))])EC.push({r,q,b:(r+b)%12,inv:b,w,all,need,opt:(r+7)%12})}
// note d'un accord : ce qui sonne doit être dans l'accord, ce qui est dans l'accord doit sonner
const EP={cw:1.8,ic:1.2,inv:.8,out:2.7,thr:.45,m3:1.5};
function escore(P,c){let s=-c.w*EP.cw-(c.inv?(c.inv==4||c.inv==3||c.inv==7?EP.inv:EP.inv*2)+(c.w>.3?EP.ic:0)+(c.inv==3&&Q[c.q][4]=='m'?EP.m3:0)+(c.inv==7&&c.q=='add9'?EP.m3:0):0);const mb=Math.max(.12,...P.lo);s+=2.6*(P.lo[c.b]/mb-1);
 for(let p=0;p<12;p++){const x=Math.max(P.up[p],p==c.b?P.lo[p]*.8:P.lo[p]*.45),y=Math.min(1,x/P.ref);if(c.all.has(p))s+=c.need.has(p)?2.1*(Math.min(1,y*1.5)-.62):p==c.opt?.6*(y-.3):1.5*(Math.min(1,y*1.4)-.45);else s-=EP.out*Math.max(0,y-EP.thr)}return s}
function eref(P){const v=[...P.up].sort((a,b)=>b-a);P.ref=Math.max(.1,(v[0]+v[1]+v[2])/3);return P}
function hear(F,O,o={}){const T=F.length/88|0,step=8,N=Math.floor(T/step);if(N<4)return{key:0,chords:[]};
 // où ça change : attaques à la basse et dans l'accord
 const on=new Float32Array(N);for(let i=0;i<N;i++){let s=0;for(let k=0;k<66;k++){let m=0;for(let t=i*step;t<i*step+step;t++)m=Math.max(m,O[t*88+k]);s+=m/255*(k<30?2:1)}on[i]=s}
 const win=[...on].map((x,i)=>{let m=0,c=0;for(let j=Math.max(0,i-20);j<Math.min(N,i+21);j++){m+=on[j];c++}return x/(m/c+.4)});
 const B=[];const nC=EC.length;let S=new Float32Array(nC);const E=[];for(let i=0;i<N;i++){const P=eref(profile(F,Math.max(0,i*step-2),Math.min(T,i*step+step+6)));const e=new Float32Array(nC);let tot=0;for(const x of P.n)tot+=x;if(tot>.5)for(let c=0;c<nC;c++)e[c]=escore(P,EC[c]);E.push(e)}
 for(let i=0;i<N;i++){let m=-1e9,mi=0;for(let c=0;c<nC;c++)if(S[c]>m){m=S[c];mi=c}const pen=(o.pen??8)-(o.att??1.6)*Math.min(2.2,win[i]);const b=new Int16Array(nC),Z=new Float32Array(nC);for(let c=0;c<nC;c++){if(i&&m-pen>S[c]){Z[c]=m-pen+E[i][c]*.42;b[c]=mi}else{Z[c]=S[c]+E[i][c]*.42;b[c]=c}}S=Z;B.push(b)}
 let c=0;for(let j=1;j<nC;j++)if(S[j]>S[c])c=j;const path=[];for(let i=N-1;i>=0;i--){path.unshift(c);c=B[i][c]}
 let seg=[];for(let i=0;i<N;i++){if(i&&path[i]==path[i-1])seg.at(-1).b=(i+1)*step;else seg.push({a:i*step,b:(i+1)*step})}
 // silences du début et de la fin
 const pk=s=>{let m=0;for(let t=s.a;t<s.b;t+=4){let x=0;for(let k=0;k<88;k++)x=Math.max(x,F[t*88+k]);m=Math.max(m,x)}return m},att=s=>{let m=0;for(let i=Math.max(0,s.a/step-1);i<Math.min(N,s.b/step);i++)m=Math.max(m,on[i]);return m},mid=[...seg.map(att)].sort((x,y)=>x-y)[seg.length>>1]||0;// un accord, c'est au moins deux notes différentes entendues ensemble
 const poly=s=>{const P=profile(F,s.a,s.b);return P.up.filter(x=>x>.12).length>1};seg=seg.filter(s=>pk(s)>70&&poly(s));
 // la fin qui s'éteint n'est pas un accord : rien n'y est joué
 while(seg.length>1&&att(seg.at(-1))<mid*.4){const s=seg.pop();seg.at(-1).b=Math.min(s.b,seg.at(-1).b+86)}
 // relecture : chaque morceau est jugé en entier, puis les voisins pareils sont réunis
 const name=()=>{for(const s of seg){const len=s.b-s.a,P=eref(profile(F,s.a+Math.min(6,len>>3),Math.max(s.a+8,s.b-Math.min(6,len>>3))));s.P=P;const H=s.H=touches(F,O,s.a,s.b),R=EC.map((c,i)=>[escore(P,c)+tscore(H,c),i]).sort((x,y)=>y[0]-x[0]);s.R=R.slice(0,40);s.c=EC[R[0][1]]}};
 const join=()=>{for(let i=1;i<seg.length;)if(seg[i].c.r==seg[i-1].c.r&&seg[i].c.b==seg[i-1].c.b&&(seg[i].c.q==seg[i-1].c.q||seg[i].b-seg[i].a<30||seg[i-1].b-seg[i-1].a<30||Q[seg[i].c.q][4]==Q[seg[i-1].c.q][4])&&seg[i].a-seg[i-1].b<16){seg[i-1].b=seg[i].b;seg.splice(i,1);name()}else i++};
 name();join();
 // un morceau trop court est un passage de doigts, pas un accord
 for(let i=0;i<seg.length;){const s=seg[i];if(s.b-s.a>=26||seg.length<3){i++;continue}const l=seg[i-1],r=seg[i+1];if(r&&(!l||win[Math.round(r.a/step)]<win[Math.round(s.a/step)]))r.a=s.a;else l.b=s.b;seg.splice(i,1)}name();join();
 const abs=s=>str({d:DEG[s.c.r],q:s.c.q,b:s.c.b==s.c.r?undefined:DEG[s.c.b]});
 // la gamme départage les accords presque à égalité
 let K=keysOf(seg.map(abs));for(let t=0;t<2;t++){seg.forEach((s,i)=>{const R=s.R.map(([v,j])=>{const c=EC[j],x=str({d:DEG[c.r],q:c.q});return[v+(o.kp??.4)*fitKey(x,K[i]),j]}).sort((x,y)=>y[0]-x[0]);s.c=EC[R[0][1]];const alt=R.find(([v,j])=>EC[j].r!=s.c.r||Q[EC[j].q][4]!=Q[s.c.q][4]);s.sure=R[0][0]-(alt?alt[0]:-9);s.v=R[0][0]});K=keysOf(seg.map(abs))}
 // la fondamentale et la basse sont choisies ; la couleur se décide sur les touches vraiment jouées
 seg.forEach((s,i)=>{let b=null,m=-1e9;s.al={};for(const c of EC){if(c.r!=s.c.r||c.b!=s.c.b)continue;const v=s.al[c.q]=escore(s.P,c)+tscore(s.H,c)*(1+EH.a2)+(o.kp??.4)*fitKey(str({d:DEG[c.r],q:c.q}),K[i]);if(v>m){m=v;b=c}}s.c=b});
 return{chords:seg.map((s,i)=>{const n=played(s.H,s.c);return{t:s.a/EFPS,e:s.b/EFPS,c:abs(s),k:K[i],sure:s.sure,v:s.v,...(n?{n}:{}),al:s.al,re:q=>{const c=EC.find(c=>c.r==s.c.r&&c.b==s.c.b&&c.q==q),n=played(s.H,c);return{c:abs({c}),n}}}})}}

// Une touche vraiment jouée, ou seulement une harmonique ? Poids appris sur des chants dont on connaît chaque note.
const NW=[-8.4,2.95,2.2,3.53,-1.12,-1.58,1.62,.9,2.26,-3.44,1.7,.76,.52,-.15,3.45,.16,-2.02,-.32],EH={thr:.5,bas:.5,w:60,a:1.2,a2:2,b:.5,dbl:.97};
function touches(F,O,a,b){const w=Math.min(b-a,EH.w),nf=F.length/88,X=new Float32Array(89),Y=new Float32Array(88),p=new Float32Array(88);for(let k=0;k<88;k++){const v=[];for(let t=a;t<a+w;t++)v.push(F[t*88+k]);v.sort((x,y)=>y-x);const m=Math.max(1,v.length*.45|0);let s=0;for(let i=0;i<m;i++)s+=v[i];X[k]=s/m/255;for(let t=Math.max(0,a-12);t<Math.min(nf,a+16);t++)Y[k]=Math.max(Y[k],O[t*88+k]/255)}
 let top=.01;for(let k=27;k<62;k++)top=Math.max(top,X[k]);const h=(k,d)=>k>=d?X[k-d]:0;for(let k=7;k<66;k++){if(X[k]<.12)continue;const f=[1,X[k],X[k]/top,Y[k],h(k,12),h(k,19),h(k,24),h(k,28),h(k,31),X[k+12]||0,(k-39)/20,Math.min(3,X[k]/(h(k,12)+.08)),Math.min(3,Y[k]/((k>=12?Y[k-12]:Y[0])+.08)),Math.min(3,X[k]/(h(k,19)+.08)),Math.min(1,Y[k]*2),Math.max(h(k,12),h(k,19),h(k,24)),X[k-1],X[k+1]];let z=0;for(let i=0;i<f.length;i++)z+=NW[i]*f[i];p[k]=1/(1+Math.exp(-z))}
 // la basse : la plus grave qui sonne vraiment
 let g=-1;for(let k=7;k<40&&g<0;k++)if(X[k]>.2&&(k<27?Y[k]>.15||X[k]>.45:p[k]>EH.bas))g=k;const pe=new Float32Array(12);for(let k=27;k<62;k++)if(k!=g)pe[(k+21)%12]=Math.max(pe[(k+21)%12],p[k]);return{p,g,pe}}
const tscore=(H,c)=>{let s=0;for(let i=0;i<12;i++)s+=c.all.has(i)?(H.pe[i]-.5)*(c.need.has(i)?1:.7):-Math.max(0,H.pe[i]-.5);return s*EH.a+(H.g>=0&&(H.g+21)%12==c.b?EH.b:0)};
// la position vraiment jouée : les notes de l'accord, à leur vraie hauteur ; la basse vient juste dessous
function played(H,c){let L=[];for(let k=27;k<62;k++){if(k==H.g||H.p[k]<=EH.thr||!c.all.has((k+21)%12))continue;const m=k+21;if(m<55&&m%12==c.b&&!L.length)continue;// un double à l'octave, ou une quinte au-dessus, doit être très sûr : c'est souvent une harmonique
  if(L.some(x=>m-x==12||m-x==24||m-x==19&&m>74)&&H.p[k]<EH.dbl)continue;L.push(m)}if(!L.length)return null;
 // une note qui fait l'accord (tierce, septième…) ne doit jamais manquer sous les doigts
 for(const p of c.need)if(p!=c.r&&p!=c.b&&!L.some(m=>m%12==p)){let m=55+(p+5)%12;const mid=L.reduce((x,y)=>x+y)/L.length;if(Math.abs(m+12-mid)<Math.abs(m-mid)&&m<67)m+=12;L.push(m)}L.sort((x,y)=>x-y);
 const v=tight(c.b,L);if(new Set([...v.L,...v.R].map(m=>m%12)).size<3||v.R.length<2)return null;return[...v.L,...v.R]}
