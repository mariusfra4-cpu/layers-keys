// African Loops Pro — moteur audio (C++17, sans dépendance).
//
// Ce moteur ne dépend ni de JUCE ni de HISE : il se branche dans un plugin
// JUCE (AudioProcessor) ou dans un projet HISE (nœud C++), et se teste seul.
//
//  - Audio        : loop stéréo en flottants, lecture/écriture WAV (tempo « acid »)
//  - analyse      : BPM automatique, reconnaissance des percussions
//  - separate     : une piste par percussion (la somme redonne la loop exacte)
//  - Library      : analyse d'un dossier, classement par style, index sauvegardé
//  - Looper       : lecture en boucle 8 pistes, Global BPM / Preset BPM
#pragma once

#include <array>
#include <climits>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace africanloops {

// ---------------------------------------------------------------- audio

struct Audio {
    int rate = 44100;
    std::vector<float> L, R;
    double metaBPM = 0;  // tempo écrit dans le fichier (bloc « acid » du WAV, étiquette BPM du MP3), 0 = absent
    int metaBeats = 0;
    int loopStart = 0, loopEnd = 0;  // points de boucle écrits dans le WAV (bloc « smpl »), 0 = absents
    // Longueur incertaine à quelques millisecondes près (MP3 sans les chiffres de
    // l'encodeur) : elle ne doit pas servir à corriger le tempo.
    bool lengthUncertain = false;
    // calage sur le premier temps fait au chargement (alignToDownbeat) : début retiré et longueur gardée, en images
    int alignShift = 0, alignLen = 0;
    // loop coupée à la main (page « Modifier une loop ») : jouée exactement telle quelle, sans recalage automatique
    bool handCut = false;

    int frames() const { return (int)L.size(); }
    double seconds() const { return rate > 0 ? (double)L.size() / rate : 0; }
    std::vector<float> mono() const;
};

constexpr double kMaxSeconds = 300;

// Lit un WAV (PCM 8/16/24/32 bits, flottant 32/64 bits). Renvoie false + message d'erreur.
bool parseWAV(const std::vector<uint8_t>& bytes, Audio& out, std::string& error);
bool loadWAV(const std::string& path, Audio& out, std::string& error);
// « WAV » qui contient en fait du MP3 (fréquent dans les packs téléchargés) :
// position et taille du MP3 à l'intérieur.
bool wavMp3Payload(const std::vector<uint8_t>& wavFile, size_t& offset, size_t& length);
// Fabrique un WAV stéréo 24 bits ; si bpm > 0 le tempo est écrit dans le fichier.
// handCut : marque le fichier « coupé à la main » (il ne sera plus recalé automatiquement).
std::vector<uint8_t> encodeWAV(const Audio& a, double bpm, int beats, bool handCut = false);
bool isAudioFile(const std::string& path);  // .wav / .wave / .mp3

// Prépare le son pour une boucle parfaite : garde seulement la zone de boucle
// écrite dans le fichier, et pour un MP3 retire le petit silence que l'encodeur
// ajoute toujours au début et à la fin (sinon on entend un trou à chaque tour).
// Coupe aussi le décompte aux baguettes (« tac, tac, tac, tac ») au début d'un beat, si activé.
void prepareLoop(Audio& a, bool fromMp3);
// Décompte aux baguettes au début : quelques coups secs, réguliers, isolés, sans graves, puis le groove.
// Renvoie l'échantillon où commence le vrai premier temps (0 = pas de décompte).
int countInLength(const Audio& a);
// Couper le décompte (oui par défaut). Réglage commun à tout le logiciel.
void setTrimCountIn(bool on);
bool trimCountIn();
// Pendant sa durée, sur ce fil : le son est lu tel quel, décompte compris (éditeur de loop).
struct KeepCountIn {
    KeepCountIn();
    ~KeepCountIn();
};
// Tempo écrit dans l'étiquette d'un MP3 (ID3, champ « TBPM »). 0 = absent.
double readMp3Bpm(const std::vector<uint8_t>& fileStart);

// Silence ajouté par l'encodeur MP3, écrit dans l'en-tête « Xing / Info » par
// LAME, FFmpeg et la plupart des encodeurs. found = false si l'en-tête manque.
struct Mp3Gapless {
    bool found = false;
    int delay = 0, padding = 0;  // en échantillons
    long long frames = 0;        // nombre de blocs MP3 (0 = inconnu)
};
Mp3Gapless readMp3Gapless(const std::vector<uint8_t>& fileStart);
// Position du premier vrai bloc de son d'un MP3, après toutes les étiquettes
// (pochette, titre… même plusieurs à la suite) et les octets parasites.
// Renvoie SIZE_MAX si aucun son n'est trouvé.
size_t mp3AudioStart(const std::vector<uint8_t>& file);
// Coupe un MP3 décodé (décodeur de JUCE, qui ajoute 529 échantillons) exactement
// à sa longueur d'origine, grâce aux nombres écrits par l'encodeur.
void trimMp3(Audio& a, const Mp3Gapless& g);

// ---------------------------------------------------------------- tempo

namespace tempo_source {
constexpr const char* File = "fichier";     // écrit dans le WAV par le fabricant
constexpr const char* Name = "nom";         // écrit dans le nom du fichier
constexpr const char* Length = "durée";     // la loop dure un nombre entier de temps
constexpr const char* Analysis = "analyse"; // déduit des coups seuls
constexpr const char* Unknown = "inconnu";
}  // namespace tempo_source

struct Tempo {
    double bpm = 0;
    int beats = 0;  // temps dans la loop (0 = inconnu)
    int bars = 0;   // mesures en 4/4 (0 = pas un nombre entier)
    std::string source = tempo_source::Unknown;
    double confidence = 0;  // 0..1
    std::vector<double> alternatives;  // moitié / double
};

// BPM écrit dans un nom de fichier. strong = le mot « bpm » est à côté du nombre.
double tempoFromFilename(const std::string& name, bool& strong);

// ---------------------------------------------------------------- percussions

namespace perc {
constexpr const char* Kick = "KICK";
constexpr const char* Snare = "SNARE/CLAP";
constexpr const char* Hat = "HI-HAT/SHAKER";
constexpr const char* Hand = "DJEMBE/CONGA";
constexpr const char* Talking = "TALKING DRUM";
}  // namespace perc
const std::vector<std::string>& percussionOrder();

struct Hit {
    double time = 0;  // secondes
    std::vector<std::string> kinds;
    double force = 0;
};

struct Percussion {
    std::string kind;
    int hits = 0;
    double share = 0;  // part des coups de la loop
};

struct Stem {
    std::string kind;
    std::shared_ptr<Audio> audio;
};

struct LoopInfo {
    Tempo tempo;
    double seconds = 0;
    int rate = 0;
    std::vector<Percussion> percussions;
    std::vector<Hit> hits;
    std::vector<double> slices;  // débuts des coups (s) : servent au changement de tempo
    int alignShift = 0, alignLen = 0;  // calage sur le premier temps trouvé à l'analyse (voir Audio)
    // Mesure d'origine reconnue : 0 = 4/4, 1 = 3/4, 2 = 6/8 (12/8 aussi) ; temps par mesure au tempo trouvé
    // (6/8 : 2 pulsations pointées, 3 noires ou 6 croches selon la façon dont la loop est comptée).
    int meter = 0, beatsPerBar = 4;
};

// Analyse complète (tempo + percussions).
LoopInfo analyse(const Audio& a, const std::string& filename);

// Calage sur le temps (éditeur de loop) : vrai premier temps, tempo exact, longueur en mesures.
struct GridFit {
    double start = 0;      // secondes : le premier temps
    double bpm = 0;
    int bars = 0;          // mesures (1, 2, 4, 8, 16)
    int meter = 0;         // mesure reconnue : 0 = 4/4, 1 = 3/4, 2 = 6/8 (bpm toujours en noires)
    int barQuarters = 4;   // noires par mesure (4, ou 3 en 3/4 et 6/8)
    double countIn = 0;    // décompte aux baguettes trouvé (secondes, 0 = aucun)
    double onGrid = 0;     // part des coups qui tombent sur la grille (0..1)
    double confidence = 0;
    std::vector<double> hits;  // coups (secondes), pour l'aimant des repères
};
GridFit fitGrid(const Audio& a, const std::string& filename, bool trimCountIn);
// loop qui commence par un petit silence ou une levée (fichier = silence/levée + N mesures exactes) :
// elle démarre sur le vrai premier temps, la levée est replacée à la fin (elle sonne avant le temps 1)
bool alignToDownbeat(Audio& a);
// Calage déjà connu (bibliothèque) : appliqué tel quel au prochain chargement de ce fil, sans le recalculer.
struct AlignHint {
    AlignHint(int shift, int len);
    ~AlignHint();
};
// Analyse + une piste par percussion trouvée (ou la loop entière s'il n'y en a pas).
LoopInfo separate(const Audio& a, const std::string& filename, std::vector<Stem>& stems);
// Séparation seule, avec une analyse déjà faite (celle de la bibliothèque) : très rapide.
std::vector<Stem> separateWith(const Audio& a, const LoopInfo& info);

// ---------------------------------------------------------------- bibliothèque

extern const char* const kUncategorized;  // « Non classés »
extern const char* const kIndexFile;      // .africanloops-index.json

// Style d'une loop d'après son chemin relatif : le nom du dossier où elle est rangée
// décide, sinon les mots du nom du fichier (worship, amapiano, makossa…).
std::string categoryOf(const std::string& relativePath);

struct Entry {
    std::string path;  // relatif au dossier de la bibliothèque, avec des « / »
    std::string category;
    int64_t size = 0;
    int64_t mtime = 0;  // secondes
    LoopInfo info;
    std::string error;
    bool favorite = false;  // loop marquée d'une étoile
    bool manualStyle = false;  // style choisi à la main (gardé ; sinon recalculé à chaque analyse)
};

// Loops « Non classées » au début de nom répété (3 fois ou plus) : rangées sous ce nom.
void groupRepeatedNames(std::vector<Entry>& entries);

struct CategoryCount {
    std::string name;
    int count = 0;
};

// Fonction qui charge un fichier audio (WAV par défaut ; le plugin passe le
// lecteur de JUCE, qui sait aussi lire le MP3).
using AudioLoader = std::function<bool(const std::string& path, Audio& out, std::string& error)>;
using Progress = std::function<void(int done, int total, const std::string& current)>;

class Library {
public:
    std::string root;
    std::vector<Entry> entries;
    std::vector<std::string> styles;  // styles créés à la main (peuvent être vides)

    // Analyse toutes les loops du dossier ; ce qui n'a pas changé n'est pas refait.
    // threads = nombre de fils de calcul (0 = la moitié des cœurs).
    static bool scan(const std::string& root, Library& out, std::string& error,
                     Progress progress = nullptr, AudioLoader loader = nullptr, int threads = 0,
                     const std::atomic<bool>* stop = nullptr,
                     std::function<void(const Library&)> partial = nullptr);
    static bool loadIndex(const std::string& root, Library& out);
    bool save() const;
    // l'index en texte (bibliothèque intégrée : il voyage chiffré, jamais écrit en clair)
    std::string toJson() const;
    static bool fromJson(const std::string& json, const std::string& root, Library& out);

    // La loop de ce chemin complet, si elle fait partie de la bibliothèque (instantané après buildIndex).
    const Entry* find(const std::string& absolutePath) const;
    // Table chemin -> loop : la recherche ne dépend plus du nombre de loops (600, 5 000…).
    void buildIndex();
    std::unordered_map<std::string, size_t> byPath;
    // Vrai si le fichier n'a pas changé depuis l'analyse : on peut tout réutiliser.
    bool upToDate(const Entry& e) const;

    std::vector<CategoryCount> categories() const;
    bool setCategory(const std::string& path, const std::string& category);
    bool setFavorite(const std::string& path, bool on);
    int favoriteCount() const;
    // Nouveau style (vide au départ). false s'il existe déjà.
    bool addStyle(const std::string& name);
    // Renomme un style (toutes ses loops suivent). Renvoie le nombre de loops.
    int renameCategory(const std::string& from, const std::string& to);
    // Supprime un style : ses loops vont dans « Non classés » (aucun fichier effacé).
    int removeCategory(const std::string& name);
    std::vector<const Entry*> search(const std::string& category, const std::string& text) const;
};

// ---------------------------------------------------------------- lecteur

constexpr int kNumTracks = 8;

struct Track {
    std::string name;
    std::shared_ptr<Audio> audio;
    float gain = 1;  // 0..2
    float pan = 0;   // -1..1
    bool mute = false;
    bool solo = false;
    float peak = 0;  // vumètre
};

// Mesure : la loop (écrite en 4/4) est transformée pour la jouer dans une autre mesure.
//   M44 : telle quelle.
//   M34 : chaque mesure de 4 temps est jouée sur 3 temps (temps 1, 2, 3) : valse.
//   M68 : de chaque mesure, on garde les croches 1-2-3 et 5-6-7 : balancement ternaire.
enum class Meter { M44 = 0, M34 = 1, M68 = 2 };

// Réglages envoyés au lecteur à chaque bloc audio par le plugin.
struct MixSettings {
    struct Strip { float gain = 1, pan = 0; bool mute = false, solo = false; };
    std::array<Strip, kNumTracks> tracks{};
    float master = 1, masterPan = 0;
    bool masterMute = false;
    double globalBPM = 120;
    bool presetBPM = false;
    double feel = 1;          // 1, 2 (Double), 0.5 (Half)
    bool metronome = false;
    float metronomeGain = 1;  // volume du métronome
    Meter meter = Meter::M44;
    bool playing = false;
    // Horloge externe (Ableton Link ou logiciel hôte) : position en temps au
    // début du bloc. Négative = décompte avant le départ (silence).
    bool hostClock = false;
    double hostBeats = 0;
    // Fondu enchaîné quand une nouvelle loop entre (secondes, 0 = coupure nette).
    double crossfade = 0;
    // Passage d'une loop à l'autre en lecture : 0 = à la mesure, 1 = au temps, 2 = direct (double-croche).
    int switchQuantize = 1;
};

// Un tampon stéréo (deux pointeurs vers n échantillons).
struct Bus {
    float* L = nullptr;
    float* R = nullptr;
};

// Joue les pistes en boucle sur une horloge musicale (en temps et en mesures) :
//  - chaque loop est posée sur une barre de mesure ; une nouvelle loop choisie
//    pendant la lecture entre à la mesure suivante, au premier temps ;
//  - le tempo peut changer sans changer la hauteur du son : la loop est découpée
//    à chaque coup et chaque morceau est rejoué à vitesse normale ;
//  - la mesure (3/4, 6/8) réorganise les temps de la loop.
class Looper {
public:
    explicit Looper(int outputRate);

    // À l'arrêt : la loop est prête tout de suite. En lecture : elle entre à la
    // mesure suivante.
    // stretchNow = faux : pas de préparation au tempo joué tout de suite (updateStretch() s'en chargera)
    void load(const LoopInfo& info, const std::vector<Stem>& stems, bool stretchNow = true);
    // Même loop, autres pistes (le son complet d'abord pour partir tout de suite, puis les pistes séparées) :
    // remplacées sans couper ni recaler la lecture. Faux si la loop jouée / attendue n'est plus celle-là.
    bool replaceStems(const LoopInfo& info, const std::vector<Stem>& stems, bool stretchNow = true);
    bool hasPendingLoop() const;
    void setGlobalBPM(double bpm);
    void setPresetBPM(bool on);  // vrai = tempo d'origine de la loop
    double globalBPM() const;
    double playingBPM() const;
    double loopLength() const;  // en échantillons de sortie
    void setSwitchQuantize(int q) { switchQuant = q < 0 ? 0 : q > 2 ? 2 : q; }  // 0 mesure, 1 temps, 2 direct
    double beatsPerBar() const;  // 4 en 4/4, 3 en 3/4 et 6/8 (en noires) ; loop en 3/4 ou 6/8 d'origine : ses mesures
    double barBeats() const { return barShown.load(std::memory_order_relaxed); }  // le même, sans verrou (fil audio, interface)

    void play();
    void stop();
    bool isPlaying() const;
    double position() const;  // 0..1 dans la boucle (lecture sans verrou)
    float trackPeak(int i) const;  // vumètre d'une piste (sans verrou)

    // Modifie une piste en toute sécurité pendant la lecture.
    void withTrack(int i, const std::function<void(Track&)>& f);
    Track track(int i) const;

    void setMaster(float gain, float pan, bool mute);
    void peaks(float& l, float& r) const;  // sans verrou

    // Vitesse ressentie : 1 = normal, 2 = « Double », 0.5 = « Half ».
    void setFeel(double factor);
    void setMeter(Meter m);
    // Métronome : un clic par temps, plus fort au début de chaque mesure.
    void setMetronome(bool on);
    bool hasLoop() const;

    // Fabrique la boucle telle qu'on l'entend (tempo, mesure, volumes, mutes…)
    // pour la glisser dans le logiciel de musique. track = -1 : toutes les
    // pistes ; sinon cette piste seule. Le tempo joué est renvoyé dans bpm.
    // frames > 0 : exactement cette longueur (la boucle se répète), pour mélanger plusieurs loops
    std::shared_ptr<Audio> bounce(int track, int passes, double& bpm, int frames = 0) const;
    // Vide le lecteur (court fondu en lecture). L'horloge continue : une prochaine loop part sur le temps.
    void unload();

    // Tempo changé (BPM, Ableton, Link…) : prépare la loop étirée au nouveau tempo, hors du fil audio.
    // À appeler depuis un fil de travail ; vrai s'il y avait quelque chose à faire (rappeler alors).
    bool updateStretch();
    bool stretchPending() const;  // une loop attend sa version au tempo joué
    bool stretchWork() const { return filling.load() || stretchPending(); }  // il reste du travail (updateStretch)
    // Plugin : au départ de la lecture (hors horloge externe), attendre la version au tempo joué (1,5 s au plus)
    // plutôt que de partir avec un son accéléré ou ralenti.
    void setHoldStartForStretch(bool on) { std::lock_guard<std::mutex> lk(mu); holdStartEnabled = on; }

    // Appelé par le moteur audio : remplit les deux tampons.
    void render(float* outL, float* outR, int n);
    // Applique les réglages puis rend le bloc, sans jamais attendre : si
    // l'interface charge une loop à cet instant, le bloc est rendu en silence.
    void process(const MixSettings& s, float* outL, float* outR, int n);
    // Comme process(), mais chaque piste est rendue dans son propre tampon
    // (volume, pan, mute et solo appliqués ; sans le master) pour que le plugin lui
    // applique ses effets, et le métronome dans le tampon « click ».
    void processTracks(const MixSettings& s, const std::array<Bus, kNumTracks>& tracks, Bus click, int n);

private:
    // Version étirée qui se remplit petit à petit, toujours en avance sur la lecture : elle part au bout de
    // quelques millisecondes, même pour une loop de plusieurs minutes.
    struct StretchFill {
        int start = 0, frames = 0;
        std::atomic<int> ready{0};  // échantillons prêts à partir de start (frames = toute la boucle)
        bool has(double pos) const;
    };
    struct FillJob;  // remplissage en cours (fil de travail seulement)
    struct Loop {  // une loop prête à jouer
        std::array<Track, kNumTracks> tracks{};
        int srcRate = 44100, srcFrames = 0;
        double origBPM = 0;
        int nativeMeter = 0;     // mesure d'origine (0 = 4/4, 1 = 3/4, 2 = 6/8)
        double nativeBar = 4;    // temps par mesure d'origine
        uint64_t id = 0;         // numéro unique (pour poser la bonne version étirée sur la bonne loop)
        // Loop étirée en entier au tempo joué (sans découpage, sans changer la hauteur) : stFrames = 0 → le son d'origine.
        // Pendant qu'une nouvelle version se prépare, l'actuelle suit le tempo en douceur (comme un disque un peu
        // accéléré), puis la nouvelle prend le relais par un fondu de 30 ms : jamais d'à-coup.
        std::array<std::shared_ptr<Audio>, kNumTracks> st{}, stOld{};
        double stSpeed = 1, stOldSpeed = 1;
        int stFrames = 0, stOldFrames = 0;
        int stFade = 0, stFadeLen = 1;
        struct Grains {  // lecture par petits morceaux pendant un changement de tempo (voir readTrack)
            const Audio* src = nullptr;
            int len = 0;
            long long ts[2] = {LLONG_MIN, LLONG_MIN};
            double start[2] = {0, 0};
        };
        std::array<Grains, kNumTracks> grains{}, grainsOld{};
        std::shared_ptr<const StretchFill> stFill, stOldFill;  // nul : version entière
        // petit décalage (±3 ms au plus) de la nouvelle version pour qu'elle soit en phase avec l'ancienne au fondu
        double stShift = 0, stOldShift = 0;
        bool stAlign = false;
    };
    static Loop prepare(const LoopInfo& info, const std::vector<Stem>& stems, int rate);
    // étire toutes les pistes ensemble (mêmes coups au même endroit) à la vitesse sp, en boucle sans couture
    static int stretchTracks(const Loop& l, double sp, std::array<std::shared_ptr<Audio>, kNumTracks>& out);
    static bool needsStretch(const Loop& l, double sp);
    void prestretch(Loop& l);  // hors verrou
    void snapToOriginal();     // verrou pris
    static void installStretch(Loop& l, double sp, std::array<std::shared_ptr<Audio>, kNumTracks>&& st, int frames, int fadeLen,
                               std::shared_ptr<const StretchFill> fill = nullptr);
    // lit une piste à une position musicale (échantillons de la loop d'origine), dans la version étirée
    // gstep : avance de la position par échantillon joué ; natural : vitesse naturelle du son ;
    // tick/grain : lecture par petits morceaux quand la version n'est pas encore au tempo joué
    static float readTrack(Loop& l, int track, double grid, int channel, double gstep, double natural, long long tick, int grain);
    static void alignStretch(Loop& l, double grid, double gstep, double natural, long long tick);
    void commit(Loop&& l, double anchorBeat);

    // tout ce qui suit : appelé verrou pris
    double playBPM() const { return playBPM(cur); }
    double playBPM(const Loop& l) const;
    double speed(const Loop& l) const;
    double beatLen() const;                     // échantillons de sortie par temps
    static double srcBeatFrames(const Loop& l); // échantillons de la loop par temps (0 si tempo inconnu)
    bool transformed(const Loop& l) const;      // la mesure réorganise-t-elle les temps ?
    double loopBeats(const Loop& l) const;      // longueur de la boucle jouée, en temps
    double loopBeats() const { return loopBeats(cur); }
    double loopLen() const;
    bool gridAt(const Loop& l, double tau, double& grid, double& gain) const;  // temps joué → position dans la loop
    void apply(const MixSettings& s);
    void renderLocked(float* outL, float* outR, int n, const std::array<Bus, kNumTracks>* tracks = nullptr, Bus click = {});
    void publish();

    mutable std::mutex mu;
    int rate;
    std::shared_ptr<FillJob> job;     // fil de travail seulement
    std::atomic<bool> filling{false};
    Loop cur, next, prev;      // prev : l'ancienne loop pendant le fondu enchaîné
    std::atomic<bool> hasNext{false};  // lu sans verrou par l'interface (loop en attente de la mesure suivante)
    double prevAnchor = 0;
    long long xfadeLen = 0, xfadeLeft = 0;  // fondu enchaîné en cours (échantillons)
    double crossfadeSec = 0;
    int switchQuant = 1;
    double nextAt = 0;
    double nextAnchor = 0;  // barre de mesure où la loop suivante entre
    bool hostClock = false;
    bool holdStartEnabled = false, startHold = false;
    long long startHoldLeft = 0;
    double global = 120, feel = 1;
    bool preset = false, playing = false, metronome = false;
    float clickGain = 1;
    Meter meter = Meter::M44;
    double clock = 0;   // horloge musicale, en temps
    long long tick = 0; // échantillons joués (pour la lecture par petits morceaux)
    long long tempoTick = LLONG_MIN / 2, prevTempoTick = LLONG_MIN / 2;  // derniers changements de tempo entendus
    double lastPlayBpm = 0;
    double anchor = 0;  // temps où la loop en cours a commencé (barre de mesure)
    double clickPos = -1;
    bool clickAccent = false;
    long long lastBeat = LLONG_MIN;
    float master = 1, masterPan = 0;
    bool masterMute = false;
    float peakL = 0, peakR = 0;
    // copies lisibles par l'interface sans bloquer le son
    std::atomic<float> posShown{0}, peakShownL{0}, peakShownR{0};
    std::atomic<double> barShown{4};
    std::array<std::atomic<float>, kNumTracks> trackPeakShown{};
};

}  // namespace africanloops
