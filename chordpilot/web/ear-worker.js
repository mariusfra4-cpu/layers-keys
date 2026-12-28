'use strict';
// L'écoute se fait à part, pour ne jamais ralentir l'écran. Tout reste sur l'ordinateur.
importScripts('ia/tf.js','ia/tf-wasm.js','theory.js','ear.js','partie.js');
let M=null;async function load(){if(M)return;tf.wasm.setWasmPaths('ia/');await tf.setBackend('wasm');await tf.ready();M=await tf.loadGraphModel('ia/model.json')}
onmessage=async e=>{try{await load();const x=e.data,n=x.length,L=43844,pad=3840,hop=L-2*pad,T=Math.floor(n/256),F=new Uint8Array(T*88),O=new Uint8Array(T*88),N=Math.ceil((n+pad)/hop);
 for(let w=0;w<N;w++){const z=new Float32Array(L);for(let i=0;i<L;i++){const k=w*hop+i-pad;if(k>=0&&k<n)z[i]=x[k]}
  const r=tf.tidy(()=>M.execute(tf.tensor3d(z,[1,L,1]),['Identity_1:0','Identity_2:0']).map(q=>q.slice([0,15,0],[1,142,88]))),f=await r[0].data(),o=await r[1].data();r.forEach(q=>q.dispose());
  for(let i=0;i<142;i++){const g=Math.round(w*hop/256)+i;if(g<T)for(let k=0;k<88;k++){F[g*88+k]=Math.round(f[i*88+k]*255);O[g*88+k]=Math.round(o[i*88+k]*255)}}
  postMessage({p:(w+1)/N*.92})}
 const r=hear(F,O);try{r.parts=parties(r.chords,x,F,O)}catch{r.parts=[]}r.chords=r.chords.map(({al,re,...c})=>c);postMessage({r})}catch(err){postMessage({e:String(err&&err.message||err)})}};
