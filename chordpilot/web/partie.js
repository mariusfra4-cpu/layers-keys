'use strict';
// La structure d'un chant : où commence chaque partie (intro, couplet, refrain, pont, fin).
// On cherche ce qui revient (accords et mélodie) et les moments où le son change (force, brillance, nombre de notes).
const PW={n:1.6,c:.6,r:3,k:2,w:11.5,w2:5,m:.47,t:.635,u:2,g:.58,d:.8,v:.8};
// l'allure du son, trois fois par seconde environ
function allure(x,F,O){const S=32,H=S*256,N=Math.floor(F.length/88/S),G=[];for(let i=0;i<N;i++){let e=1e-9,d=1e-9;for(let j=i*H;j<(i+1)*H&&j<x.length-1;j+=3){e+=x[j]*x[j];d+=(x[j+1]-x[j])**2}let hi=0,lo=0,at=0;for(let t=i*S;t<(i+1)*S;t++)for(let k=0;k<88;k++){const f=F[t*88+k];if(f>70)k>=43?hi++:k<24&&lo++;if(O[t*88+k]>110)at++}G.push([Math.log(e),Math.log(d/e),hi/S,at/S,lo/S])}
 for(let f=0;f<5;f++){const v=G.map(g=>g[f]).sort((a,b)=>a-b),q=p=>v[Math.floor(p*(v.length-1))]||0,m=q(.5),s=Math.max((q(.85)-q(.15))/2,[.15,.15,.3,.1,.2][f]);G.forEach(g=>g[f]=Math.max(-3,Math.min(3,(g[f]-m)/s)))}return{G,dt:H/22050}}
// la durée qui revient d'un accord à l'autre : une mesure, ou une demie
function pas(ch){let b=0,p=2;const L=ch.map(c=>c.e-c.t).filter(d=>d<12);for(let q=1.3;q<3.3;q*=1.004){let s=0,w=0;for(const d of L){const z=Math.min(d,4);s+=z*Math.cos(2*Math.PI*d/q)/Math.max(1,Math.round(d/q))**.5*(d<q*.6?.5:1);w+=z}s=s/w+.06*Math.log2(q);if(s>b){b=s;p=q}}return p}
// donne les débuts : {i : accord, t : seconde, n : nom} ; t peut tomber au milieu d'un accord tenu d'une partie à l'autre
function parties(ch0,x,F,O,o={}){const W={...PW,...o};if(ch0.length<6||ch0.at(-1).e-ch0[0].t<80)return[];// un court extrait n'est pas un chant entier
 const pm=pas(ch0),ch=[];ch0.forEach((c,o)=>{const m=Math.max(1,Math.round((c.e-c.t)/pm)),l=(c.e-c.t)/m;for(let i=0;i<m;i++)ch.push({c:c.c,t:c.t+i*l,e:c.t+(i+1)*l,o})});const n=ch.length;const{G,dt}=allure(x,F,O),FP=22050/256,C=ch.map(c=>parse(c.c)),T=ch.map(c=>c.t),end=ch.at(-1).e,len=(i,j)=>(j<n?T[j]:end)-T[i];
 // chaque accord : ses notes, et la mélodie au-dessus
 const V=C.map(c=>{const v=Array(12).fill(0),r=degSemi(c.d);Q[c.q][1].forEach(i=>v[mod(r+i)]=1);v[r]=2;return v});
 const ML=ch.map(c=>{const v=Array(12).fill(0);for(let t=Math.floor(c.t*FP);t<c.e*FP&&t*88<F.length;t++){let b=-1;for(let k=65;k>=36;k--)if(F[t*88+k]>100){b=k;break}if(b>=0)v[(b+21)%12]++}return v});
 const cos=(a,b)=>{let s=0,p=1e-9,q=1e-9;for(let i=0;i<a.length;i++){s+=a[i]*b[i];p+=a[i]*a[i];q+=b[i]*b[i]}return s/Math.sqrt(p*q)};
 const chS=(i,j)=>C[i].d==C[j].d?(('mho'.includes(Q[C[i].q][4])=='mho'.includes(Q[C[j].q][4]))?1:.6):0,sm=(i,j)=>(1-W.m)*chS(i,j)+W.m*cos(ML[i],ML[j]);
 const mean=(a,b,f)=>{const i=Math.max(0,Math.floor(a/dt)),j=Math.min(G.length,Math.ceil(b/dt));let s=0;for(let k=i;k<j;k++)s+=G[k][f];return j>i?s/(j-i):0};
 const hist=(a,b)=>{const v=Array(12).fill(0);for(let i=0;i<n;i++){const l=Math.min(b,ch[i].e)-Math.max(a,ch[i].t);if(l>0)for(let k=0;k<12;k++)v[k]+=V[i][k]*l}return v};
 // ce qui change à chaque début d'accord
 const nw=(t,w)=>{let s=0;for(let f=0;f<5;f++)s+=Math.abs(mean(t,t+w,f)-mean(t-w,t,f))*[1,.8,.7,.7,.7][f];return W.n*s/3+W.c*3*(1-cos(hist(t,t+w),hist(t-w,t)))},nov=T.map((t,i)=>i?.65*nw(t,W.w)+.35*nw(t,W.w2):0);
 const nm=nov.reduce((a,b)=>a+b,0)/n;
 // un moment n'est un début que s'il dépasse ses voisins
 const pk=nov.map((v,i)=>{let m=0;for(let j=0;j<n;j++)if(j!=i&&Math.abs(T[j]-T[i])<5)m=Math.max(m,nov[j]);return v-nm-Math.max(0,m-v)*.6});
 // ce qui revient : i..j ressemble-t-il à un autre endroit du chant ?
 const rep=(i,m)=>{let b=0;for(let j=0;j+m<=n;j++){if(Math.abs(j-i)<m)continue;let s=0;for(let k=0;k<m;k++){s+=sm(i+k,j+k);if(s+m-k-1<b*m)break}b=Math.max(b,s/m)}return b};
 // les parties durent un nombre entier de phrases : on essaie chaque longueur de phrase, la meilleure découpe gagne
 const X=[];for(let i=0;i<n;i++){X.push([]);for(let j=i+1;j<=n;j++){const l=len(i,j);if(l>50&&j>i+1)break;X[i].push([j,l,(j<n?pk[j]:0)+(j-i>=3?Math.max(0,rep(i,j-i)-W.t)*W.r/(1-W.t):0)*Math.min(1,l/16)-W.k-(l<9?(9-l)*.35:0)-(l>36?(l-36)*.12:0)])}}
 let P=null,bt=-1e9,u0=pm;while(u0<7.5)u0*=2;for(const u of[u0,u0*.995,u0*1.005]){const D=Array(n+1).fill(-1e9),Z=Array(n+1).fill(0);D[0]=0;for(let i=0;i<n;i++)for(const[j,l,v]of X[i]){const q=Math.abs(l/u-Math.max(1,Math.round(l/u)))*u,y=D[i]+v+W.u*(Math.exp(-q*q/.6)-.5)*(j<n?1:.3);if(y>D[j]){D[j]=y;Z[j]=i}}if(D[n]>bt){bt=D[n];P=Z}}
 const S=[];for(let j=n;j>0;j=P[j])S.unshift({a:P[j],b:j});
 // les parties qui se ressemblent portent le même nom
 S.forEach(s=>{s.t=T[s.a];s.e=s.b<n?T[s.b]:end;s.g=[0,1,2,3,4].map(f=>mean(s.t,s.e,f));s.h=hist(s.t,s.e)});
 const al=(p,q)=>{const A=p.b-p.a,B=q.b-q.a,M=[];for(let i=0;i<=A;i++){M.push(new Float32Array(B+1));if(i)for(let j=1;j<=B;j++)M[i][j]=Math.max(M[i-1][j],M[i][j-1],M[i-1][j-1]+sm(p.a+i-1,q.a+j-1))}return M[A][B]/Math.max(3,Math.min(A,B))*(Math.min(A,B)/Math.max(A,B))**.35};
 const lk=(p,q)=>{let d=0;for(let f=0;f<5;f++)d+=Math.abs(p.g[f]-q.g[f]);return al(p,q)-Math.max(0,d/5-.35)*(W.d)};
 let K=S.map(s=>[s]);for(;;){let b=W.g,x=null;for(let i=0;i<K.length;i++)for(let j=i+1;j<K.length;j++){let s=0;for(const p of K[i])for(const q of K[j])s+=lk(p,q);s/=K[i].length*K[j].length;if(s>b){b=s;x=[i,j]}}if(!x)break;K[x[0]].push(...K.splice(x[1],1)[0])}
 K.forEach((g,i)=>g.forEach(s=>s.k=i));
 // les noms : le refrain est ce qui revient avec le plus de force
 const nv=S.length,mE=g=>g.reduce((a,s)=>a+s.g[0]+.5*s.g[2]+.4*s.g[3]+.3*s.g[1],0)/g.length,nom=Array(K.length).fill('');
 const runs=g=>{const I=g.map(s=>S.indexOf(s)).sort((a,b)=>a-b);return I.filter((x,i)=>!i||I[i-1]!=x-1).length};
 const R=K.map((g,i)=>[runs(g)>1?mE(g)+.35*Math.min(4,runs(g)):-99,i]).sort((a,b)=>b[0]-a[0]);if(R[0]?.[0]>-9)nom[R[0][1]]='Refrain';
 const c=K.map((g,i)=>[nom[i]?-99:runs(g)*2+(1-S.indexOf(g.reduce((a,s)=>s.t<a.t?s:a))/nv)-(S.indexOf(g[0])==0&&g.length==1&&nv>3?1.5:0)-(g.length==1&&g[0].b==n&&nv>3?3:0),i]).sort((a,b)=>b[0]-a[0]);if(c[0]?.[0]>-9)nom[c[0][1]]='Couplet';
 K.forEach((g,i)=>{if(!nom[i])nom[i]=runs(g)>1&&g.every(s=>{const q=S[S.indexOf(s)+1];return q&&(q.k==i||nom[q.k]=='Refrain')})&&g.some(s=>s.t<end*.45)?'Pré-refrain':'Pont'});
 S.forEach(s=>s.n=nom[s.k]);const f=S[0],l=S.at(-1);
 if(nv>2&&f.e-f.t<26&&(f.n=='Pont'||f.g[0]+f.g[2]<Math.min(...S.slice(1).filter(s=>s.n==f.n).map(s=>s.g[0]+s.g[2]),9)-.7||f.n=='Pré-refrain'))f.n='Intro';if(nv>2&&l.e-l.t<30&&l.n!='Refrain'&&(l.n!='Couplet'||l.e-l.t<14))l.n='Fin';
 if(W.v)accorder(ch0,ch,S,sm,W.v);
 const out=[];S.forEach(s=>{if(out.at(-1)?.n!=s.n)out.push({i:ch[s.a].o,t:s.t,n:s.n})});const N={};out.forEach(p=>N[p.n]=(N[p.n]||0)+1);const u={};out.forEach(p=>{if(p.n=='Couplet'&&N.Couplet>1)p.n+=' '+(u.c=(u.c||0)+1)});return out}
// une partie qui revient : ses passages s'aident à choisir la couleur, si l'accord entendu était presque à égalité
function accorder(ch0,ch,S,sm,lim){const G=ch0.map((c,i)=>i),f=i=>G[i]==i?i:G[i]=f(G[i]);for(let a=0;a<S.length;a++)for(let b=a+1;b<S.length;b++){const p=S[a],q=S[b],A=p.b-p.a,B=q.b-q.a;if(p.k!=q.k)continue;const M=[];for(let i=0;i<=A;i++){M.push(new Float32Array(B+1));if(i)for(let j=1;j<=B;j++)M[i][j]=Math.max(M[i-1][j],M[i][j-1],M[i-1][j-1]+sm(p.a+i-1,q.a+j-1))}
  for(let i=A,j=B;i&&j;){if(M[i][j]==M[i-1][j])i--;else if(M[i][j]==M[i][j-1])j--;else{i--;j--;const x=ch[p.a+i].o,y=ch[q.a+j].o,X=parse(ch0[x].c),Y=parse(ch0[y].c);if(X.d==Y.d&&(X.b||X.d)==(Y.b||Y.d)&&Q[X.q][4]==Q[Y.q][4])G[f(x)]=f(y)}}}
 const K={};ch0.forEach((c,i)=>(K[f(i)]||=[]).push(i));for(const g of Object.values(K)){if(g.length<2)continue;const v={};for(const i of g)for(const q in ch0[i].al)v[q]=(v[q]||0)+ch0[i].al[q];const best=Object.keys(v).reduce((a,b)=>v[b]>v[a]?b:a);for(const i of g){const c=ch0[i],q=parse(c.c).q;if(q!=best&&c.al[q]-c.al[best]<lim){const r=c.re(best);c.c=r.c;if(r.n)c.n=r.n;else delete c.n}}}}
