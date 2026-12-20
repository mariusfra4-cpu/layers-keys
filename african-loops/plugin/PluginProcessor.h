#pragma once

#include "Effects.h"
#include "LinkSync.h"
#include "LiveSet.h"

#include <AfricanLoops/AfricanLoops.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <list>
#include <mutex>

namespace ids {
inline const juce::String master{"master"}, masterPan{"masterPan"}, masterMute{"masterMute"}, metroVol{"metroVol"};
inline const juce::String lp{"lp"}, hp{"hp"}, warmth{"warmth"};
inline const juce::String bpm{"bpm"}, presetBpm{"presetBpm"}, syncHost{"syncHost"}, link{"link"};
inline const juce::String masterFx{"masterFx"}, sendFx{"sendFx"}, modFx{"modFx"}, fade{"fade"};
// SET LIVE : case lancée (0 = aucune ; rangée × 8 + case + 1). Automatisable : Ableton enregistre les changements de loop.
inline const juce::String liveSlot{"liveSlot"};
// loop jouée (numéro dans la liste des loops du projet) : automatisable, Ableton / Logic enregistrent
// chaque changement de loop et le rejouent à la relecture
inline const juce::String loopChoice{"loopChoice"};
// passage d'une loop à l'autre en lecture : 0 à la mesure, 1 au temps, 2 direct
inline const juce::String switchQ{"switchQ"};
inline const juce::String metronome{"metronome"}, signature{"signature"}, feel{"feel"}, mono{"mono"};
// signature réglée toute seule sur la mesure de chaque loop (4/4, 3/4, 6/8)
inline const juce::String autoMeter{"autoMeter"};
// égaliseur, dynamique, réverbération, modulation, écho, fondus
inline const juce::String eqLow{"eqLow"}, eqLowFreq{"eqLowFreq"}, eqLowMid{"eqLowMid"}, eqHighMid{"eqHighMid"}, eqHigh{"eqHigh"};
inline const juce::String compThr{"compThr"}, compRatio{"compRatio"}, compAtk{"compAtk"}, compRel{"compRel"}, makeup{"makeup"},
    ceiling{"ceiling"};
inline const juce::String revType{"revType"}, revSize{"revSize"}, revDamp{"revDamp"}, revWidth{"revWidth"}, revPre{"revPre"},
    revLowCut{"revLowCut"}, revHighCut{"revHighCut"}, revLevel{"revLevel"};
inline const juce::String modType{"modType"}, modRate{"modRate"}, modDepth{"modDepth"}, modFb{"modFb"}, modMix{"modMix"};
inline const juce::String echo{"echo"}, echoDiv{"echoDiv"}, echoFb{"echoFb"}, echoMix{"echoMix"}, echoPing{"echoPing"},
    echoLowCut{"echoLowCut"};
inline const juce::String fadeIn{"fadeIn"}, fadeOut{"fadeOut"}, xfade{"xfade"}, xfadeLen{"xfadeLen"};
inline juce::String send(int i) { return "send" + juce::String(i + 1); }
inline juce::String tLow(int i) { return "tLow" + juce::String(i + 1); }
inline juce::String tMid(int i) { return "tMid" + juce::String(i + 1); }
inline juce::String tHigh(int i) { return "tHigh" + juce::String(i + 1); }
inline juce::String gain(int i) { return "gain" + juce::String(i + 1); }
inline juce::String pan(int i) { return "pan" + juce::String(i + 1); }
inline juce::String mute(int i) { return "mute" + juce::String(i + 1); }
inline juce::String solo(int i) { return "solo" + juce::String(i + 1); }
}  // namespace ids

// Le « cerveau » du plugin : lecture, réglages, analyse des loops, effets.
class AfricanLoopsProcessor : public juce::AudioProcessor,
                              private juce::Timer,
                              private juce::AudioProcessorValueTreeState::Listener,
                              private juce::AsyncUpdater {
public:
    AfricanLoopsProcessor();
    ~AfricanLoopsProcessor() override;

    // --- juce::AudioProcessor
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "African Loops Pro"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState params;

    // --- transport
    void setPlaying(bool on);
    bool isPlaying() const { return wantPlay.load(); }
    bool isHostSynced() const { return hostSynced.load(); }
    bool isLinkActive() const { return linkOn.load(); }
    int linkPeers() const { return peerCount.load(); }
    // Dans un logiciel hôte avec PRESET allumé : le tempo de chaque loop est envoyé à Ableton par Link
    bool isTempoPushActive() const { return linkPush.load(); }
    bool isFollowingDaw() const { return followingDaw.load(); }  // LINK : calé sur le tempo du DAW
    bool isInHost() const { return wrapperType != wrapperType_Standalone; }
    double displayedBPM() const { return shownBPM.load(); }
    double playheadPosition() const { auto* l = lane(target.load()); return l ? l->position() : 0; }
    double barBeats() const { auto* l = lane(target.load()); return l ? l->barBeats() : 4; }  // temps par mesure de ce qu'on entend
    // Loop choisie par le musicien (bibliothèque, flèches, fichier, SET LIVE) : jouée ET notée dans
    // l'automation « Loop » pour qu'Ableton / Logic enregistrent le changement (fil de l'interface).
    void chooseLoop(const juce::File& f);
    static constexpr int kMaxProjectLoops = 1000;
    juce::StringArray projectLoops() const;
    // couper le décompte aux baguettes au début des beats (gardé sur l'ordinateur) ; change = nouvelle analyse
    void setCountInTrim(bool on);
    static bool countInTrimSaved();

    // --- REC : enregistre ce que joue le plugin dans un WAV (Documents/African Loops/Enregistrements).
    // À l'arrêt, l'enregistrement commence pile au premier temps de la lecture (calé sur les mesures).
    void startRecording();
    void stopRecording();
    bool isRecording() const { return recArmed.load(); }
    juce::File lastRecording() const;
    static juce::File recordingsFolder();

    // --- SET LIVE (fil de l'interface)
    LiveSet& liveSet() { return live; }
    // clic sur une case : passe par le réglage « liveSlot » pour qu'Ableton l'enregistre (automation)
    void requestLiveSlot(int row, int pad);
    void launchLiveSlot(int slot);
    void launchLoopOnTrack(const juce::File& f, bool viaAutomation);  // 1.. : lance la loop de cette case (à la mesure suivante en lecture)
    static constexpr int kLiveSlots = 128;
    static constexpr int kFirstNote = 36;  // do 1 (C1) = rangée 1, case 1 ; les notes suivantes : cases suivantes

    // loop choisie qui attend la mesure suivante pour partir (lu sans verrou)
    bool switchPending() const { auto* l = lane(target.load()); return l && l->hasPendingLoop(); }

    // --- les 8 tranches : une loop par tranche, toutes jouées ensemble, au même tempo, sur les mêmes mesures
    // Tranche « choisie » (allumée) : c'est elle qui reçoit la loop cliquée dans la bibliothèque.
    int targetTrack() const { return target.load(); }
    void setTargetTrack(int track);
    void clearTrack(int track);                       // vide la tranche (court fondu)
    int trackOf(const juce::File& f) const;           // tranche qui joue ce fichier (-1 : aucune)
    int firstFreeTrack() const;                       // première tranche vide (-1 : toutes prises)

    // --- loops
    // Charge une loop (WAV / MP3) en arrière-plan : analyse, séparation, lecture.
    void loadLoopAsync(const juce::File& file, int track = -1);  // -1 : la tranche choisie
    bool isLoading() const { return loading.load(); }
    juce::String loadError() const;
    struct Current {
        juce::File file;
        africanloops::LoopInfo info;
        std::vector<africanloops::Stem> stems;
        std::vector<float> overview;  // forme d'onde réduite pour l'affichage
    };
    std::shared_ptr<const Current> current() const;       // la loop de la tranche choisie
    std::shared_ptr<const Current> currentOf(int track) const;
    int loadCounter() const { return loads.load(); }

    // --- bibliothèque
    void scanFolderAsync(const juce::File& folder, bool force = false);
    void openFolder(const juce::File& dir);  // lit l'index déjà fait, puis cherche les nouveautés
    void useLastFolderIfNone();              // nouveau projet : reprend le dernier dossier choisi
    void useLastSessionIfNew();              // nouveau projet : reprend toute la dernière session
    void saveLastSession();
    bool isScanning() const { return scanning.load(); }
    void scanProgress(int& done, int& total) const { done = scanDone.load(); total = scanTotal.load(); }
    std::shared_ptr<const africanloops::Library> library() const;
    int libraryCounter() const { return libs.load(); }
    juce::File libraryFolder() const;
    void setCategory(const juce::String& path, const juce::String& category);
    void renameCategory(const juce::String& from, const juce::String& to);
    void removeCategory(const juce::String& name);  // ses loops vont dans « Non classés »
    void setFavorite(const juce::String& path, bool on, bool builtIn = false);
    // --- bibliothèque intégrée (les loops de JB Praise, chiffrées) : nullptr sans licence
    std::shared_ptr<const africanloops::Library> builtInLibrary() const;
    // La fiche d'une loop (chemin complet), qu'elle soit intégrée ou dans le dossier ; « holder » la garde en vie.
    const africanloops::Entry* findEntry(const juce::File& f, std::shared_ptr<const africanloops::Library>& holder) const;
    static bool isBuiltIn(const juce::File& f);
    static bool loopExists(const juce::File& f);  // fichier présent, ou loop incluse (avec licence)
    // Nouveau style : il apparaît tout de suite, et son dossier est créé à côté des loops.
    bool addStyle(const juce::String& name);
    // Copie des loops (WAV / MP3) dans le dossier d'un style, puis analyse.
    int importLoops(const juce::Array<juce::File>& files, const juce::String& style);
    juce::File styleFolder(const juce::String& style) const;

    // --- setups : tout l'état (loop, tempo, mixer, effets) sous un nom
    struct SetupInfo {
        juce::String name, loop;
        double bpm = 0;
        juce::Time saved;
    };
    static juce::File setupsFolder();
    bool saveSetup(const juce::String& name);
    bool loadSetup(const juce::String& name);
    bool renameSetup(const juce::String& from, const juce::String& to);
    bool deleteSetup(const juce::String& name);
    juce::Array<SetupInfo> setups() const;

    // --- glisser vers le logiciel de musique
    // Fabrique un WAV de ce qu'on entend (track = -1) ou d'une piste seule.
    juce::File bounceToFile(int track);

    // --- vumètres
    void meters(float& l, float& r) const { l = outPeakL.load(); r = outPeakR.load(); }
    float trackPeak(int i) const;
    float gainReduction() const { return reduction.load(); }  // compresseur, en dB

    static bool loadAudio(const juce::File& f, africanloops::Audio& out, juce::String& error);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    juce::ValueTree fullState();
    std::atomic<bool> stateApplied{false};
    juce::String lastSessionText;
    void applyState(const juce::ValueTree& state);
    void editLibrary(const std::function<bool(africanloops::Library&)>& change);
    std::shared_ptr<const africanloops::Library> packLib;  // sous stateMu
    std::atomic<bool> packLoading{false};
    void loadBuiltIn();
    void publishLoad(std::shared_ptr<Current> c, int track, int ticket);
    void loadLoopNow(const juce::File& file, int ticket, int track);  // le travail du chargement (fil de chargement, ou export)  // même loop, pistes séparées : sans couper la lecture
    // dernières loops jouées, prêtes (pistes séparées) : les rejouer est immédiat
    struct Cached {
        juce::File file;
        juce::Time modified;
        juce::int64 size = 0;
        std::shared_ptr<Current> c;
        size_t bytes = 0;
    };
    std::mutex cacheMu;
    std::list<Cached> cache;
    size_t cacheBytes = 0;
    std::shared_ptr<Current> fromCache(const juce::File& f);
    void addToCache(const std::shared_ptr<Current>& c);

    std::array<std::unique_ptr<africanloops::Looper>, africanloops::kNumTracks> lanes;  // un lecteur par tranche
    africanloops::Looper* lane(int i) const { return i >= 0 && i < africanloops::kNumTracks ? lanes[(size_t)i].get() : nullptr; }
    void makeLanes(int sampleRate);
    std::atomic<int> target{0};
    std::array<std::atomic<int>, africanloops::kNumTracks> trackTicket{};
    std::atomic<bool> closing{false};
    int startWait = 0;  // départ : attente (échantillons) que les loops soient prêtes au tempo joué
    double rate = 44100;
    int maxBlock = 512;
    juce::AudioBuffer<float> work;

    // Accès direct aux réglages depuis le fil audio (aucun texte créé, aucune recherche).
    struct Raw {
        std::atomic<float>*master, *masterPan, *masterMute, *metroVol, *lp, *hp, *warmth, *bpm, *presetBpm, *syncHost, *link, *masterFx,
            *sendFx, *modFx, *fade, *metronome, *signature, *feel, *mono;
        std::array<std::atomic<float>*, africanloops::kNumTracks> gain, pan, mute, solo, send, tLow, tMid, tHigh;
        std::atomic<float>*switchQ, *eqLow, *eqLowFreq, *eqLowMid, *eqHighMid, *eqHigh, *compThr, *compRatio, *compAtk, *compRel,
            *makeup, *ceiling, *revSize, *revDamp, *revWidth, *revPre, *revLowCut, *revHighCut, *revLevel, *modType, *modRate,
            *modDepth, *modFb, *modMix, *echo, *echoDiv, *echoFb, *echoMix, *echoPing, *echoLowCut, *fadeIn, *fadeOut, *xfade,
            *xfadeLen;
    } raw{};
    FxChain fx;
    std::vector<std::vector<float>> trackBuf;  // une piste par tampon (2 canaux × 8 pistes)
    std::vector<float> clickL, clickR;

    // Un seul fil pour charger les loops (seule la dernière choisie compte) et
    // un fil de basse priorité pour analyser le dossier : le logiciel hôte garde
    // toujours la main.
    std::atomic<bool> scanStop{false};  // fermeture : l'analyse s'arrête proprement
    juce::ThreadPool loadPool{juce::ThreadPoolOptions{}.withThreadName("AL load").withNumberOfThreads(1)};
    juce::ThreadPool stretchPool{juce::ThreadPoolOptions{}.withThreadName("AL tempo").withNumberOfThreads(1)};
    std::atomic<bool> stretchBusy{false};
    void kickStretch();  // prépare la loop au tempo joué, en arrière-plan
    juce::ThreadPool scanPool{juce::ThreadPoolOptions{}.withThreadName("AL scan").withNumberOfThreads(1)
                                  .withDesiredThreadPriority(juce::Thread::Priority::low)};
    // Ableton Link : activé depuis la minuterie (jamais depuis le fil audio)
    void timerCallback() override;
    void parameterChanged(const juce::String& id, float v) override;
    void handleAsyncUpdate() override;
    LiveSet live;
    juce::TimeSliceThread recThread{"AL rec"};
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> recWriter;
    std::atomic<juce::AudioFormatWriter::ThreadedWriter*> recActive{nullptr};
    juce::CriticalSection recLock;
    std::atomic<bool> recArmed{false};
    juce::File recFile, recLast;
    mutable std::mutex recMu;
    mutable std::mutex tableMu;
    juce::StringArray loopTable;      // loops utilisées dans ce projet (n° = position + 1), gardées avec le projet
    std::atomic<int> loopToLoad{0};   // n° demandé par l'automation, chargé par le fil de l'interface
    juce::String lastChosen;          // dernière loop demandée (pas de double chargement)
    bool restoring = false;           // projet en cours de réouverture : la loop enregistrée décide
    std::atomic<int> slotToLaunch{0};  // case demandée (automation, note MIDI), lancée par le fil de l'interface
    int launchedSlot = 0;
    int licenceTicks = 0;
    LinkSync link;
    std::atomic<bool> linkOn{false}, linkPush{false}, followingDaw{false};
    std::atomic<int> autoMeterValue{-1};   // mesure de la loop chargée, posée sur la signature (signature automatique)
    std::atomic<bool> meterStale{false};   // signature pas encore mise à jour (fil de l'interface)
    double pushedBpm = 0;  // minuterie : dernier tempo de loop envoyé à Ableton
    int pushedPeers = 0;
    std::atomic<int> peerCount{0};
    bool lastLinkWant = false;  // fil audio : dernière demande lecture/arrêt envoyée à Link
    float lastBpmParam = -1;    // minuterie : tempo réglé à la main, à envoyer à Link

    juce::uint32 lastScanMs = 0;
    juce::File lastScanDir;
    mutable std::mutex stateMu;  // protège cur, lib, error, folder
    std::array<std::shared_ptr<Current>, africanloops::kNumTracks> curs;  // la loop de chaque tranche
    std::shared_ptr<africanloops::Library> lib;
    juce::String error;
    juce::File folder;
    std::atomic<bool> loading{false}, scanning{false};
    std::atomic<int> loads{0}, libs{0}, scanDone{0}, scanTotal{0};
    std::atomic<int> loadTicket{0};

    std::atomic<bool> wantPlay{false}, hostSynced{false};
    std::atomic<double> shownBPM{120}, loopBpm{0};
    std::atomic<float> outPeakL{0}, outPeakR{0}, reduction{0};
    bool lastHostPlaying = false;

    // effets
    juce::dsp::Limiter<float> safety;  // protection finale, toujours active : jamais au-dessus de -0,3 dB
    juce::SmoothedValue<float> fadeGain{1.f};
    bool stopAfterFade = false;
    bool looperPlaying = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AfricanLoopsProcessor)
};
