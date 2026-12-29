const {chromium}=require('playwright');const fs=require('fs');
(async()=>{const b=await chromium.launch();const p=await b.newPage({viewport:{width:1920,height:1080}});
await p.goto('file://'+process.cwd()+'/video.html');const tl=JSON.parse(fs.readFileSync('timeline.json'));await p.evaluate(j=>setTL(j),tl);await p.waitForTimeout(800);
fs.mkdirSync('frames',{recursive:true});const N=Math.ceil(tl.total*30);
for(let i=0;i<N;i++){await p.evaluate(t=>render(t),i/30);await p.screenshot({path:`frames/f${String(i).padStart(5,'0')}.jpg`,quality:92});if(i%300==0)console.log(i,N)}
await b.close()})();
