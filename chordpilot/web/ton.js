// Change la hauteur du chant sans changer sa vitesse. Le son est lu plus vite ou plus lentement dans une petite réserve ;
// quand la lecture s'éloigne trop, elle saute à l'endroit qui ressemble le plus, en fondu.
class Ton extends AudioWorkletProcessor{
 constructor(o){super();this.p=o.processorOptions?.p||1;this.port.onmessage=e=>this.p=e.data;this.N=16384;this.b=[new Float32Array(this.N),new Float32Array(this.N)];this.w=0;this.r=-2600;this.f=0;this.o=0;this.F=700}
 at(b,x){const i=Math.floor(x),a=x-i,M=this.N-1;return b[i&M]*(1-a)+b[(i+1)&M]*a}
 jump(t){const M=this.N-1,L=this.b[0],R=this.b[1],r=Math.floor(this.r);let best=t,bs=-1e9;const sc=(c,h)=>{let s=0,e=1e-6;for(let k=0;k<900;k+=h){const x=L[(r+k)&M]+R[(r+k)&M],y=L[(c+k)&M]+R[(c+k)&M];s+=x*y;e+=y*y}return s/Math.sqrt(e)};
  for(let d=-600;d<=600;d+=6){const v=sc(t+d,6);if(v>bs){bs=v;best=t+d}}const m=best;bs=-1e9;for(let d=-6;d<=6;d++){const v=sc(m+d,2);if(v>bs){bs=v;best=m+d}}this.o=this.r;this.r=best+(this.r-r);this.f=this.F}
 process(I,O){const i=I[0],o=O[0],n=o[0].length,M=this.N-1;for(let k=0;k<n;k++){this.b[0][this.w&M]=i[0]?i[0][k]:0;this.b[1][this.w&M]=i[1]?i[1][k]:i[0]?i[0][k]:0;this.w++}
  let e=this.w-n;for(let k=0;k<n;k++,e++){const d=e-this.r;if(!this.f&&(d<1700&&this.p>1||d>5200&&this.p<1))this.jump(Math.floor(this.p>1?e-4400:e-2500));for(let c=0;c<o.length;c++){const b=this.b[c&1];let y=this.at(b,this.r);if(this.f){const a=this.f/this.F;y=y*(1-a)+this.at(b,this.o)*a}o[c][k]=y}
   this.r+=this.p;if(this.f){this.o+=this.p;this.f--}}return true}}
registerProcessor('ton',Ton);
