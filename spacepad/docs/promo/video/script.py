import json, subprocess, soundfile as sf
SP="[[ spˈɛjspad ]]"; JB="[[ dʒˌibˈi pʁˈɛjz ]]"
S=[
("A1","Dimanche matin. Le culte commence dans cinq minutes."),
("A2","Le chantre lance la louange... et change de tonalité. Et toi, tu cherches encore ton pad : un dossier, une clé USB, un téléphone..."),
("A3","Deux secondes de silence. Et toute l'atmosphère retombe."),
("B1","Tu connais ce moment. Nous aussi. C'est pour ça qu'on a créé "+SP+"."),
("B2",SP+", de "+JB+"."),
("C1","Touche une tonalité. Le pad démarre aussitôt, en douceur. Et il tourne en boucle, sans jamais s'arrêter."),
("D1","Le chantre change de tonalité ? Un seul toucher. "+SP+" passe de l'une à l'autre en fondu, sans aucune coupure."),
("E1","Douze librairies de pads, dans les vingt-quatre tonalités, majeures et mineures."),
("F1","Réverbe, shimmeur, chaleur, sous-octave. L'essentiel est là, sous tes doigts. Rien de compliqué."),
("G1","Côté crowd, ajoute une ambiance live : une assemblée, des applaudissements, la nature... mélangés au pad."),
("H1","Sur scène, passe en plein écran. Clavier MIDI, pédales : tu changes de tonalité sans quitter ton instrument."),
("I1","Application, VST 3 et Audio Unit. Sur Windows et sur Mac."),
("J1","Pour l'activer, c'est très simple. Ouvre "+SP+", et appuie sur Copier : c'est le code de ton ordinateur."),
("K1","Envoie ce code à "+JB+", par WhatsApp."),
("K2","Tu reçois ta clé de licence. Colle-la, appuie sur Activer... et c'est prêt."),
("L1","Une clé, un ordinateur. Sans Internet. L'application et les plugins sont activés ensemble."),
("M1",SP+". Pour que le silence ne casse plus jamais l'atmosphère."),
("M2",SP+", de "+JB+". Disponible maintenant, sur Windows et sur Mac."),
]
out=[]
for k,t in S:
    subprocess.run(["python3","-m","piper","-m","fr_FR-tom-medium.onnx","-f",f"seg_{k}.wav","--length-scale","1.12","--sentence-silence","0.35"],input=t.encode(),check=True,capture_output=True)
    x,sr=sf.read(f"seg_{k}.wav"); out.append({"id":k,"text":t.replace(SP,"Spacepad").replace(JB,"JB Praise"),"dur":round(len(x)/sr,3)})
json.dump(out,open("segs.json","w"),ensure_ascii=False,indent=1)
print(sum(o["dur"] for o in out), [ (o["id"],o["dur"]) for o in out])
