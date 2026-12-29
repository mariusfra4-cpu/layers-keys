import json, re, difflib, time, torchaudio as ta, torch
from chatterbox.mtl_tts import ChatterboxMultilingualTTS
from asr import tr
m=ChatterboxMultilingualTTS.from_pretrained(device="cpu")
segs=json.load(open("segs.json"))
SAY={"Spacepad":"Spacepad","JB Praise":"Djibi Praise"}
EX={"A1":0.55,"A2":0.7,"A3":0.75,"B1":0.6,"B2":0.7,"M1":0.7,"M2":0.65}
def norm(s): s=s.lower(); s=re.sub(r"[^a-zàâçéèêëîïôûùüÿœ0-9 ]"," ",s); return " ".join(s.split())
out=[]
for s in segs:
    text=s["text"]
    for a,b in SAY.items(): text=text.replace(a,b)
    text=text.replace("Réverbe, shimmeur","Réverbe, shimmer").replace("VST 3","VST trois")
    target=norm(text.replace("Djibi Praise","jb praise").replace("vingt-quatre","24").replace("cinq","5").replace("Douze","12").replace("trois","3"))
    best=None
    for k in range(4):
        torch.manual_seed(100+k)
        w=m.generate(text,language_id="fr",audio_prompt_path="ref.wav",exaggeration=EX.get(s["id"],0.6),cfg_weight=0.45,temperature=0.8)
        f=f"cb_{s['id']}_{k}.wav"; ta.save(f,w,m.sr)
        h=norm(tr(f)); r=difflib.SequenceMatcher(None,target.split(),h.split()).ratio()
        print(s["id"],k,round(r,2),"|",h,flush=True)
        if best is None or r>best[0]: best=(r,f)
        if r>=0.85: break
    out.append({"id":s["id"],"file":best[1],"score":round(best[0],2)})
json.dump(out,open("cb_choice.json","w"),indent=1)
