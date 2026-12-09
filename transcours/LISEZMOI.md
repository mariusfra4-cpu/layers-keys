# Transcours

Transcours traduit tes cours vidéo en français, **sans internet**, sur ton PC Windows :

- il reconnaît ce que dit l'intervenant (anglais, espagnol, portugais, allemand, italien, et plus de 40 autres langues) ;
- il traduit tout en français ;
- il double la vidéo avec une voix française, calée sur le rythme de l'intervenant ;
- il affiche des sous-titres français (et, si tu veux, la phrase originale en dessous) ;
- il te donne la transcription complète, cliquable, à côté de la vidéo.

## Installation (une seule fois, environ 15 à 30 minutes)

1. Décompresse le dossier `transcours` où tu veux, par exemple dans `Documents`.
2. Double-clique sur **`INSTALLER.bat`**.
   - Si Windows affiche « Windows a protégé votre ordinateur », clique sur **Informations complémentaires** puis **Exécuter quand même**.
   - Python est installé automatiquement s'il n'est pas déjà sur ton PC.
   - Environ 2 Go sont téléchargés : les modèles d'IA de reconnaissance vocale, de traduction et les voix françaises.
3. À la fin, une icône **Transcours** apparaît sur ton bureau.

Après ça, plus besoin d'internet.

## Utilisation

1. Ouvre **Transcours** depuis le bureau.
2. Clique sur **Choisir un dossier** (ou glisse ton dossier de cours dans la fenêtre).
3. Les vidéos sont traitées une par une, automatiquement. Tu peux fermer le logiciel : il reprendra là où il s'est arrêté.
4. Quand un cours affiche **Prêt en français**, clique sur **Regarder**.

Dans le lecteur :

| Réglage | Choix |
|---|---|
| Audio | Voix française (piano et musique conservés) · Original · Les deux |
| Sous-titres | Français · Français + original · Aucun |
| Raccourcis | Espace = lecture/pause · ← → = reculer/avancer de 5 s · F = plein écran |

**Exporter** crée une vraie vidéo MP4 dans un dossier `Transcours (français)` à côté de ta vidéo d'origine. Elle contient la voix française, la voix originale et les sous-titres, et se lit avec VLC, ton téléphone ou ta télé.

## Le piano et la musique sont conservés

Le son d'origine n'est jamais coupé. Dès que la voix française se tait, quand le prof joue une démonstration par exemple, le piano revient **à plein volume**, exactement comme dans la vidéo d'origine. Il baisse seulement pendant que la voix française parle, pour qu'on la comprenne bien.

Si tu veux entendre plus fort le piano pendant que la voix française parle, monte le curseur « Son d'origine » dans les Réglages. Ce réglage s'applique aussi aux vidéos exportées.

## Ton PC reste fluide

- Transcours tourne en **priorité basse** : Windows passe toujours tes autres logiciels en premier.
- Par défaut, il n'utilise que **la moitié du processeur**. Dans les Réglages, choisis « Maximale » si tu veux aller plus vite pendant que tu n'utilises pas le PC.
- Un seul cours est traité à la fois et les longues vidéos sont découpées en morceaux de 20 minutes : la mémoire utilisée reste faible.
- Le bouton **Mettre en pause** arrête tout immédiatement.
- Tes vidéos d'origine ne sont **jamais modifiées ni supprimées**.

## Durée de traitement

Sur un PC portable récent (4 cœurs), compte environ **un tiers de la durée de la vidéo** : une heure de cours prend 20 à 30 minutes. Si ton PC a une carte graphique NVIDIA, tu peux l'activer dans les Réglages pour aller plus vite.

## Bon à savoir

- **La voix française** est une voix de synthèse naturelle (homme ou femme, au choix dans les Réglages ou dans le lecteur). Elle ne reproduit pas le timbre de l'intervenant : ce clonage de voix n'est pas assez rapide pour fonctionner hors ligne sans ralentir le PC.
- **Mode Précis** : meilleure reconnaissance pour les accents forts ou le vocabulaire très technique, mais plus lent. Pour l'ajouter plus tard, relance `INSTALLER.bat` et réponds O à la question.
- Le traducteur (NLLB de Meta) est sous licence non commerciale : parfait pour suivre tes propres cours, pas pour revendre les traductions.
- En cas de souci, le journal se trouve dans `donnees\journaux\transcours.log`.

## Dossiers

- `modeles\` : les modèles d'IA (téléchargés à l'installation)
- `donnees\` : ta bibliothèque, les voix françaises générées, les sous-titres et le journal
- Pour désinstaller, supprime simplement le dossier `transcours` et l'icône du bureau.
