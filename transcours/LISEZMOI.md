# Transcours

Transcours traduit tes cours vidéo en français, **sans internet**, sur ton PC Windows :

- il reconnaît ce que dit l'intervenant (anglais, espagnol, portugais, allemand, italien, et plus de 40 autres langues) ;
- il traduit tout en français ;
- il double la vidéo avec une voix française, calée sur le rythme de l'intervenant ;
- il affiche des sous-titres français (et, si tu veux, la phrase originale en dessous) ;
- il te donne la transcription complète, cliquable, à côté de la vidéo.

## Installation

### Version hors ligne (aucune connexion nécessaire)

Le dossier contient déjà tout : Python, les composants et les modèles d'IA.

1. Copie le dossier `transcours` sur ton PC, par exemple dans `Documents`. Évite `Program Files`.
2. Double-clique sur **`INSTALLER.bat`**. En quelques secondes, il vérifie le dossier et crée l'icône **Transcours** sur ton bureau.
   - Si Windows affiche « Windows a protégé votre ordinateur », clique sur **Informations complémentaires** puis **Exécuter quand même**.
3. C'est tout. Tu peux aussi lancer le logiciel directement avec `Transcours.bat`.

Ne déplace plus le dossier après l'installation, sinon l'icône du bureau ne le retrouvera pas. Si tu le déplaces, relance simplement `INSTALLER.bat`.

### Version légère (avec internet)

Si le dossier ne contient pas les sous-dossiers `python` et `modeles`, `INSTALLER.bat` télécharge une seule fois environ 2 Go (Python, composants, modèles). Ensuite, le logiciel fonctionne sans internet.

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

## On n'entend plus la voix de l'intervenant, le piano reste

Transcours sépare la voix de l'intervenant du piano et de la musique, puis **retire sa voix** du son d'origine. Dans le mode « Voix française », on n'entend que la voix française, avec le piano et la musique.

- Entre ses phrases, par exemple pendant une démonstration au piano, le son d'origine est gardé tel quel, **à plein volume**.
- Pendant qu'il parle, sa voix est retirée et le piano continue.
- Pendant que la voix française parle, le piano baisse un peu pour qu'on la comprenne bien. Le curseur « Son d'origine » des Réglages choisit ce niveau. Il s'applique aussi aux vidéos exportées.

Cette séparation sert aussi à **mieux comprendre l'intervenant quand il parle en jouant** : si le piano couvre sa voix, Transcours réécoute sa voix isolée.

Tu peux désactiver le retrait de sa voix dans les Réglages : sa voix sera alors seulement baissée sous le français. Le mode « Original » du lecteur fait toujours entendre la vidéo d'origine, sans rien changer.

## Ton PC reste fluide

- Transcours tourne en **priorité basse** : Windows passe toujours tes autres logiciels en premier.
- Par défaut, il n'utilise que **la moitié du processeur**. Dans les Réglages, choisis « Maximale » si tu veux aller plus vite pendant que tu n'utilises pas le PC.
- Un seul cours est traité à la fois et les longues vidéos sont découpées en morceaux de 20 minutes : la mémoire utilisée reste faible.
- Le bouton **Mettre en pause** arrête tout immédiatement.
- Tes vidéos d'origine ne sont **jamais modifiées ni supprimées**.

## Durée de traitement

Le traitement se fait une seule fois par cours, en arrière-plan, et tu peux utiliser ton PC pendant ce temps. En mode « Douce », sur un PC portable à 4 cœurs, compte environ **une fois et demie la durée de la vidéo** : un cours de 10 minutes prend environ 15 minutes. Le mode « Maximale » va environ deux fois plus vite, mais il occupe davantage le PC. Ensuite, le cours se regarde instantanément.

## Bon à savoir

- **La voix française** est une voix de synthèse naturelle (homme ou femme, au choix dans les Réglages ou dans le lecteur). Elle ne reproduit pas le timbre de l'intervenant : ce clonage de voix n'est pas assez rapide pour fonctionner hors ligne sans ralentir le PC.
- **Qualité de reconnaissance** (dans les Réglages) : « Équilibré » est recommandé. « Rapide » va environ trois fois plus vite et convient aux vieux PC, mais fait un peu plus d'erreurs sur les accents forts. Le mode « Précis » n'est pas inclus dans la version hors ligne (1,5 Go de plus).
- Le traducteur (NLLB de Meta) est sous licence non commerciale : parfait pour suivre tes propres cours, pas pour revendre les traductions.
- Le retrait de la voix utilise le modèle « Kim_Vocal_2 » du projet Ultimate Vocal Remover (licence MIT), créé par KimberleyJensen et l'équipe UVR (Anjok07, aufr33).
- En cas de souci, le journal se trouve dans `donnees\journaux\transcours.log`.

## Dossiers

- `modeles\` : les modèles d'IA (téléchargés à l'installation)
- `donnees\` : ta bibliothèque, les voix françaises générées, les sous-titres et le journal
- Pour désinstaller, supprime simplement le dossier `transcours` et l'icône du bureau.
