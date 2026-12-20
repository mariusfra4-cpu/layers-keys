#include "PluginProcessor.h"
#include "AppFolder.h"
#include "BuiltIn.h"
#include "Lang.h"
#include "Licence.h"

#include "PluginEditor.h"

using namespace africanloops;

namespace {
using APF = juce::AudioParameterFloat;
using APB = juce::AudioParameterBool;
using APC = juce::AudioParameterChoice;
using PID = juce::ParameterID;

juce::File toFile(const std::string& utf8) { return juce::File(juce::String::fromUTF8(utf8.c_str())); }
std::string toUtf8(const juce::File& f) { return f.getFullPathName().toStdString(); }

float lpToHz(float x) { return 200.f * std::pow(100.f, juce::jlimit(0.f, 1.f, x)); }  // 200 Hz .. 20 kHz
float hpToHz(float x) { return 20.f * std::pow(100.f, juce::jlimit(0.f, 1.f, x)); }   // 20 Hz .. 2 kHz
}  // namespace

juce::AudioProcessorValueTreeState::ParameterLayout AfricanLoopsProcessor::layout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    auto pct = juce::AudioParameterFloatAttributes().withStringFromValueFunction(
        [](float v, int) { return juce::String(juce::roundToInt(v * 100)) + " %"; });
    auto db = juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) {
        return v <= 0.0001f ? juce::String("-inf dB") : juce::String(juce::Decibels::gainToDecibels(v), 1) + " dB";
    });
    p.push_back(std::make_unique<APF>(PID{ids::master, 1}, "Master", juce::NormalisableRange<float>(0.f, 1.f), 1.f, pct));
    p.push_back(std::make_unique<APF>(PID{ids::masterPan, 1}, "Master Pan", juce::NormalisableRange<float>(-1.f, 1.f), 0.f));
    p.push_back(std::make_unique<APB>(PID{ids::masterMute, 1}, "Master Mute", false));
    p.push_back(std::make_unique<APF>(PID{ids::lp, 1}, "LP Filter", juce::NormalisableRange<float>(0.f, 1.f), 1.f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) {
            return v >= 0.999f ? juce::String("Off") : juce::String(juce::roundToInt(lpToHz(v))) + " Hz"; })));
    p.push_back(std::make_unique<APF>(PID{ids::hp, 1}, "HP Filter", juce::NormalisableRange<float>(0.f, 1.f), 0.f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) {
            return v <= 0.001f ? juce::String("Off") : juce::String(juce::roundToInt(hpToHz(v))) + " Hz"; })));
    p.push_back(std::make_unique<APF>(PID{ids::warmth, 1}, "Warmth", juce::NormalisableRange<float>(0.f, 1.f), 0.f, pct));
    p.push_back(std::make_unique<APF>(PID{ids::bpm, 1}, "Global BPM", juce::NormalisableRange<float>(40.f, 240.f, 1.f), 120.f));  // tempo toujours entier (affichage et son identiques)
    p.push_back(std::make_unique<APB>(PID{ids::presetBpm, 1}, "Preset BPM", false));  // le tempo choisi reste : une nouvelle loop ne le change pas
    p.push_back(std::make_unique<APB>(PID{ids::syncHost, 1}, "Sync Host", true));
    p.push_back(std::make_unique<APB>(PID{ids::link, 1}, "Ableton Link", true));
    p.push_back(std::make_unique<APB>(PID{ids::masterFx, 1}, "Master FX", false));
    p.push_back(std::make_unique<APB>(PID{ids::sendFx, 1}, "Send FX", false));
    p.push_back(std::make_unique<APB>(PID{ids::modFx, 1}, "Mod FX", false));
    p.push_back(std::make_unique<APB>(PID{ids::fade, 1}, "Fade", false));
    p.push_back(std::make_unique<juce::AudioParameterInt>(PID{ids::liveSlot, 1}, "Set Live", 0, AfricanLoopsProcessor::kLiveSlots, 0));
    p.push_back(std::make_unique<juce::AudioParameterInt>(PID{ids::loopChoice, 1}, "Loop", 0, AfricanLoopsProcessor::kMaxProjectLoops, 0));
    p.push_back(std::make_unique<APC>(PID{ids::switchQ, 1}, "Passage", juce::StringArray{"Mesure", "Temps", "Direct"}, 1));
    p.push_back(std::make_unique<APB>(PID{ids::metronome, 1}, "Metronome", false));
    p.push_back(std::make_unique<APF>(PID{ids::metroVol, 1}, "Metronome Volume", juce::NormalisableRange<float>(0.f, 1.5f), 1.f));
    p.push_back(std::make_unique<APC>(PID{ids::signature, 1}, "Signature", juce::StringArray{"4/4", "3/4", "6/8"}, 0));
    p.push_back(std::make_unique<APB>(PID{ids::autoMeter, 1}, "Auto Signature", true));
    p.push_back(std::make_unique<APC>(PID{ids::feel, 1}, "Feel", juce::StringArray{"NORMAL", "DOUBLE TIME", "HALF TIME"}, 0));
    p.push_back(std::make_unique<APB>(PID{ids::mono, 1}, "Mono", false));
    auto dbs = [](float v, int) { return (v > 0 ? "+" : "") + juce::String(v, 1) + " dB"; };
    auto hz = [](float v, int) { return v >= 1000 ? juce::String(v / 1000, 1) + " kHz" : juce::String(juce::roundToInt(v)) + " Hz"; };
    auto ms = [](float v, int) { return juce::String(juce::roundToInt(v)) + " ms"; };
    auto pc = [](float v, int) { return juce::String(juce::roundToInt(v * 100)) + " %"; };
    auto F = [&](const juce::String& id, const juce::String& name, float lo, float hi, float def, auto fmt, float skew = 1.f) {
        p.push_back(std::make_unique<APF>(PID{id, 1}, name, juce::NormalisableRange<float>(lo, hi, 0.f, skew), def,
                                          juce::AudioParameterFloatAttributes().withStringFromValueFunction(fmt)));
    };
    // égaliseur master
    F(ids::eqLow, "EQ Graves", -12, 12, 0, dbs);
    F(ids::eqLowFreq, "EQ Freq. graves", 40, 250, 80, hz, 0.6f);
    F(ids::eqLowMid, "EQ Bas-medium", -12, 12, 0, dbs);
    F(ids::eqHighMid, "EQ Haut-medium", -12, 12, 0, dbs);
    F(ids::eqHigh, "EQ Aigus", -12, 12, 0, dbs);
    // compresseur / limiteur
    F(ids::compThr, "Comp Seuil", -40, 0, -14, dbs);
    F(ids::compRatio, "Comp Ratio", 1, 10, 3, [](float v, int) { return juce::String(v, 1) + " : 1"; }, 0.6f);
    F(ids::compAtk, "Comp Attaque", 1, 100, 8, ms, 0.5f);
    F(ids::compRel, "Comp Relachement", 20, 600, 120, ms, 0.5f);
    F(ids::makeup, "Gain", 0, 12, 2, dbs);
    F(ids::ceiling, "Limiteur Plafond", -6, 0, -0.3f, dbs);
    // réverbération
    p.push_back(std::make_unique<APC>(PID{ids::revType, 1}, "Reverb Type", juce::StringArray{"Studio", "Salle", "Eglise", "Plaque"}, 2));
    F(ids::revSize, "Reverb Taille", 0, 1, 0.78f, pc);
    F(ids::revDamp, "Reverb Amorti", 0, 1, 0.4f, pc);
    F(ids::revWidth, "Reverb Largeur", 0, 1, 1, pc);
    F(ids::revPre, "Reverb Pre-delai", 0, 150, 25, ms);
    F(ids::revLowCut, "Reverb Coupe-bas", 20, 1000, 150, hz, 0.5f);
    F(ids::revHighCut, "Reverb Coupe-haut", 1500, 18000, 8000, hz, 0.5f);
    F(ids::revLevel, "Reverb Niveau", 0, 1, 0.35f, pc);
    // modulation et écho
    p.push_back(std::make_unique<APC>(PID{ids::modType, 1}, "Mod Type", juce::StringArray{"Chorus", "Flanger", "Phaser", "Tremolo"}, 0));
    F(ids::modRate, "Mod Vitesse", 0.05f, 10, 0.6f, [](float v, int) { return juce::String(v, 2) + " Hz"; }, 0.4f);
    F(ids::modDepth, "Mod Profondeur", 0, 1, 0.3f, pc);
    F(ids::modFb, "Mod Retour", 0, 0.9f, 0, pc);
    F(ids::modMix, "Mod Mix", 0, 1, 0.35f, pc);
    p.push_back(std::make_unique<APB>(PID{ids::echo, 1}, "Echo", false));
    p.push_back(std::make_unique<APC>(PID{ids::echoDiv, 1}, "Echo Division", juce::StringArray{"1/4", "1/8 pointee", "1/8", "1/16"}, 1));
    F(ids::echoFb, "Echo Retour", 0, 0.9f, 0.38f, pc);
    F(ids::echoMix, "Echo Mix", 0, 1, 0.2f, pc);
    p.push_back(std::make_unique<APB>(PID{ids::echoPing, 1}, "Echo Ping-pong", true));
    F(ids::echoLowCut, "Echo Coupe-bas", 20, 1000, 200, hz, 0.5f);
    // fondus (en mesures)
    auto bars = [](float v, int) { return juce::String(v, 2) + lang::tr(v > 1.001f ? " mesures" : " mesure"); };
    F(ids::fadeIn, "Fondu entree", 0, 4, 1, bars);
    F(ids::fadeOut, "Fondu sortie", 0, 4, 2, bars);
    p.push_back(std::make_unique<APB>(PID{ids::xfade, 1}, "Fondu enchaine", false));
    F(ids::xfadeLen, "Fondu enchaine duree", 0.05f, 2, 0.25f, bars);
    for (int i = 0; i < kNumTracks; ++i) {
        juce::String n = "Ch " + juce::String(i + 1) + " ";
        F(ids::send(i), n + "Envoi reverb", 0, 1, 0.25f, pc);
        F(ids::tLow(i), n + "Graves", -12, 12, 0, dbs);
        F(ids::tMid(i), n + "Medium", -12, 12, 0, dbs);
        F(ids::tHigh(i), n + "Aigus", -12, 12, 0, dbs);
    }
    for (int i = 0; i < kNumTracks; ++i) {
        juce::String n = "Ch " + juce::String(i + 1) + " ";
        p.push_back(std::make_unique<APF>(PID{ids::gain(i), 1}, n + "Volume",
                                          juce::NormalisableRange<float>(0.f, 1.5f, 0.f, 0.6f), 1.f, db));
        p.push_back(std::make_unique<APF>(PID{ids::pan(i), 1}, n + "Pan", juce::NormalisableRange<float>(-1.f, 1.f), 0.f));
        p.push_back(std::make_unique<APB>(PID{ids::mute(i), 1}, n + "Mute", false));
        p.push_back(std::make_unique<APB>(PID{ids::solo(i), 1}, n + "Solo", false));
    }
    return {p.begin(), p.end()};
}

AfricanLoopsProcessor::AfricanLoopsProcessor()
    : juce::AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      params(*this, nullptr, "AfricanLoops", layout()) {
    makeLanes(44100);
    auto r = [this](const juce::String& id) {
        auto* p = params.getRawParameterValue(id);
        jassert(p != nullptr);
        return p;
    };
    raw.master = r(ids::master); raw.masterPan = r(ids::masterPan); raw.masterMute = r(ids::masterMute); raw.metroVol = r(ids::metroVol);
    raw.lp = r(ids::lp); raw.hp = r(ids::hp); raw.warmth = r(ids::warmth);
    raw.bpm = r(ids::bpm); raw.presetBpm = r(ids::presetBpm); raw.syncHost = r(ids::syncHost); raw.link = r(ids::link);
    raw.masterFx = r(ids::masterFx); raw.sendFx = r(ids::sendFx); raw.modFx = r(ids::modFx); raw.fade = r(ids::fade);
    raw.metronome = r(ids::metronome); raw.signature = r(ids::signature); raw.feel = r(ids::feel); raw.mono = r(ids::mono);
    for (size_t i = 0; i < (size_t)kNumTracks; ++i) {
        raw.gain[i] = r(ids::gain((int)i));
        raw.pan[i] = r(ids::pan((int)i));
        raw.mute[i] = r(ids::mute((int)i));
        raw.solo[i] = r(ids::solo((int)i));
        raw.send[i] = r(ids::send((int)i));
        raw.tLow[i] = r(ids::tLow((int)i));
        raw.tMid[i] = r(ids::tMid((int)i));
        raw.tHigh[i] = r(ids::tHigh((int)i));
    }
    raw.switchQ = r(ids::switchQ);
    raw.eqLow = r(ids::eqLow); raw.eqLowFreq = r(ids::eqLowFreq); raw.eqLowMid = r(ids::eqLowMid);
    raw.eqHighMid = r(ids::eqHighMid); raw.eqHigh = r(ids::eqHigh);
    raw.compThr = r(ids::compThr); raw.compRatio = r(ids::compRatio); raw.compAtk = r(ids::compAtk); raw.compRel = r(ids::compRel);
    raw.makeup = r(ids::makeup); raw.ceiling = r(ids::ceiling);
    raw.revSize = r(ids::revSize); raw.revDamp = r(ids::revDamp); raw.revWidth = r(ids::revWidth); raw.revPre = r(ids::revPre);
    raw.revLowCut = r(ids::revLowCut); raw.revHighCut = r(ids::revHighCut); raw.revLevel = r(ids::revLevel);
    raw.modType = r(ids::modType); raw.modRate = r(ids::modRate); raw.modDepth = r(ids::modDepth); raw.modFb = r(ids::modFb);
    raw.modMix = r(ids::modMix);
    raw.echo = r(ids::echo); raw.echoDiv = r(ids::echoDiv); raw.echoFb = r(ids::echoFb); raw.echoMix = r(ids::echoMix);
    raw.echoPing = r(ids::echoPing); raw.echoLowCut = r(ids::echoLowCut);
    raw.fadeIn = r(ids::fadeIn); raw.fadeOut = r(ids::fadeOut); raw.xfade = r(ids::xfade); raw.xfadeLen = r(ids::xfadeLen);
    params.addParameterListener(ids::liveSlot, this);
    params.addParameterListener(ids::loopChoice, this);
    {
        const auto last = LiveSet::lastUsed();
        live = last.isNotEmpty() && LiveSet::folder().getChildFile(juce::File::createLegalFileName(last) + ".alset").existsAsFile()
                   ? LiveSet::load(last)
                   : LiveSet::starter(juce::String::fromUTF8("Mon set live"));
    }
    africanloops::setTrimCountIn(countInTrimSaved());
    Licence::get();  // lit la licence dès le chargement
    startTimerHz(25);  // tempo changé : la préparation part sans attendre
}

void AfricanLoopsProcessor::makeLanes(int sampleRate) {
    for (auto& l : lanes) l = std::make_unique<Looper>(sampleRate);
}

void AfricanLoopsProcessor::kickStretch() {
    if (stretchBusy.exchange(true)) return;
    bool any = false;
    for (auto& l : lanes) any = any || (l && l->stretchWork());
    if (!any) { stretchBusy.store(false); return; }
    stretchPool.addJob([this] {
        // chaque tranche préparée au tempo joué (la tranche choisie d'abord)
        for (bool again = true; again && !closing.load();) {
            again = false;
            const int t = target.load();
            if (auto* l = lane(t)) again = l->updateStretch() || again;
            for (int i = 0; i < kNumTracks && !closing.load(); ++i)
                if (i != t) again = lanes[(size_t)i]->updateStretch() || again;
        }
        stretchBusy.store(false);
    });
}

void AfricanLoopsProcessor::timerCallback() {
    // licence : relue toutes les 10 secondes
    if (++licenceTicks >= 250) {
        licenceTicks = 0;
        Licence::get().status();
    }
    // bibliothèque intégrée : ouverte dès que la licence est là
    if (!packLoading.load() && Licence::get().canPlay()) loadBuiltIn();
    // signature automatique : posée sur la mesure de la loop qu'on vient de charger
    if (meterStale.load()) {
        if (auto* prm = params.getParameter(ids::signature)) {
            const int m = autoMeterValue.load();
            if (m >= 0 && (int)raw.signature->load() != m) prm->setValueNotifyingHost(prm->convertTo0to1((float)m));
        }
        meterStale.store(false);
    }
    // tempo changé (BPM, Ableton, Link, Double / Half) : la loop entière est préparée au nouveau tempo, hors du
    // fil audio ; en attendant, elle suit déjà le tempo en douceur, puis la nouvelle version prend le relais
    kickStretch();
    // Le DAW reste toujours le maître : African Loops ne lui impose jamais son tempo. Le bouton LINK (dans un DAW
    // seulement) fait suivre à African Loops le tempo, le Play et les mesures du DAW (voir processBlock) ;
    // le réseau Ableton Link n'est plus utilisé (ni dans le DAW, ni dans le logiciel seul).
    const bool full = false, push = false;
    link.setEnabled(full || push);
    const bool on = full && link.isEnabled();
    if (on && !linkOn.load()) lastBpmParam = raw.bpm->load();  // on vient d'activer Link
    linkOn.store(on);
    linkPush.store(push && link.isEnabled());
    const int peers = link.isEnabled() ? link.peers() : 0;
    peerCount.store(peers);
    if (linkPush.load()) {
        const double lb = loopBpm.load();
        // nouvelle loop, ou Ableton vient de rejoindre Link : Ableton prend le tempo de la loop
        if (lb > 0 && peers > 0 && (std::abs(lb - pushedBpm) > 0.001 || pushedPeers == 0)) {
            link.setTempo(lb);
            pushedBpm = lb;
        }
    } else {
        pushedBpm = 0;
    }
    pushedPeers = peers;
    // tempo changé à la main (glisser sur l'écran BPM) : tout le monde suit
    if (on) {
        const float b = raw.bpm->load();
        if (std::abs(b - lastBpmParam) > 0.001f) {
            lastBpmParam = b;
            link.setTempo(b);
        }
    }
}

AfricanLoopsProcessor::~AfricanLoopsProcessor() {
    saveLastSession();
    stopRecording();
    recThread.stopThread(2000);
    params.removeParameterListener(ids::liveSlot, this);
    params.removeParameterListener(ids::loopChoice, this);
    cancelPendingUpdate();
    stopTimer();
    ++loadTicket;  // les chargements en attente s'arrêtent tout de suite
    closing.store(true);
    scanStop.store(true);  // l'analyse s'arrête après la loop en cours (ce qui est fait est gardé)
    stretchPool.removeAllJobs(false, 10000);
    loadPool.removeAllJobs(true, 10000);
    scanPool.removeAllJobs(true, 10000);
}

bool AfricanLoopsProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void AfricanLoopsProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    if (std::abs(rate - sampleRate) > 0.5) {
        stretchPool.removeAllJobs(false, 5000);  // les lecteurs vont être remplacés
        std::lock_guard<std::mutex> lk(stateMu);
        makeLanes((int)sampleRate);
        for (int i = 0; i < kNumTracks; ++i)
            if (auto& c = curs[(size_t)i]) lanes[(size_t)i]->load(c->info, c->stems, false);  // au tempo joué juste après
    }
    rate = sampleRate;
    maxBlock = std::max(1, samplesPerBlock);
    work.setSize(2, maxBlock, false, true, true);
    trackBuf.assign((size_t)kNumTracks * 2, std::vector<float>((size_t)maxBlock, 0.f));
    clickL.assign((size_t)maxBlock, 0.f);
    clickR.assign((size_t)maxBlock, 0.f);
    juce::dsp::ProcessSpec spec{sampleRate, (juce::uint32)maxBlock, 2};
    fx.prepare(sampleRate, maxBlock);
    safety.prepare(spec);
    safety.setThreshold(-0.3f);
    safety.setRelease(60.f);
    fadeGain.reset(sampleRate, 0.5);
    fadeGain.setCurrentAndTargetValue(1.f);
}

void AfricanLoopsProcessor::setPlaying(bool on) { wantPlay.store(on); }

void AfricanLoopsProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    // notes MIDI (clavier, pédale, clip MIDI enregistré dans Ableton) : lancent les cases du SET LIVE
    for (const auto m : midi) {
        const auto msg = m.getMessage();
        if (msg.isNoteOn()) {
            const int slot = msg.getNoteNumber() - kFirstNote + 1;
            if (slot >= 1 && slot <= kLiveSlots) {
                slotToLaunch.store(slot);
                triggerAsyncUpdate();
            }
        }
    }
    midi.clear();
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n == 0 || !lanes[0]) return;
    if (!Licence::get().canPlay()) return;  // pas de licence : silence
    if (n > work.getNumSamples()) work.setSize(2, n, false, false, true);  // hôte qui dépasse la taille annoncée


    // --- tempo et lecture du logiciel hôte
    double hostBpm = 0, hostPpq = -1;
    bool hostPlaying = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) hostBpm = *b;
            hostPlaying = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) hostPpq = *q;
        }
    const bool standalone = wrapperType == wrapperType_Standalone;
    // dans un logiciel hôte (Ableton…) : toujours calé sur son Play / Stop, ses mesures et son tempo
    // ; le bouton HOST ne sert plus que dans les vieux projets
    const bool sync = !standalone && hostBpm >= 20;
    hostSynced.store(sync);

    MixSettings s;
    s.globalBPM = sync ? hostBpm : raw.bpm->load();
    // calé sur l'hôte : toujours à son tempo et sur ses mesures (avec PRESET, Ableton a pris celui de la loop)
    // PRESET : chaque loop joue à SON tempo, même dans Ableton (en direct, à la relecture et à l'export) ;
    // le Play / Stop d'Ableton décide toujours du départ et de l'arrêt
    s.presetBPM = raw.presetBpm->load() > 0.5f;
    // PRESET : le tempo de la loop de la tranche choisie, pour TOUTES les tranches (elles restent ensemble)
    if (s.presetBPM && !sync && loopBpm.load() > 0) {
        s.globalBPM = loopBpm.load();
        s.presetBPM = false;
    }
    // LINK (dans un DAW) : toutes les loops prennent le tempo du DAW, calées sur son Play et ses mesures
    const bool followDaw = sync && raw.link->load() > 0.5f;
    followingDaw.store(followDaw);
    if (followDaw) {
        s.globalBPM = hostBpm;
        s.presetBPM = false;
    }
    const int feelIdx = (int)raw.feel->load();
    s.feel = feelIdx == 1 ? 2.0 : feelIdx == 2 ? 0.5 : 1.0;
    const int sig = (int)raw.signature->load();
    // signature automatique : elle montre la mesure de la loop (jouée telle quelle) ; seul un choix fait
    // à la main transforme une loop en 4/4 (valse 3/4, balancement 6/8)
    const bool autoSig = params.getRawParameterValue(ids::autoMeter)->load() > 0.5f;
    const bool fromLoop = autoSig && (meterStale.load() || sig == autoMeterValue.load());
    s.meter = fromLoop ? Meter::M44 : sig == 1 ? Meter::M34 : sig == 2 ? Meter::M68 : Meter::M44;
    const double bpb = barBeats();  // temps par mesure de ce qu'on entend (la tranche choisie)
    s.metronome = raw.metronome->load() > 0.5f;
    s.master = raw.master->load();
    s.masterPan = 0;  // plus de pan général sur la façade (la place est au volume du métronome)
    s.metronomeGain = raw.metroVol->load();
    s.masterMute = raw.masterMute->load() > 0.5f;
    for (int i = 0; i < kNumTracks; ++i) {
        auto& t = s.tracks[(size_t)i];
        t.gain = raw.gain[(size_t)i]->load();
        t.pan = raw.pan[(size_t)i]->load();
        t.mute = raw.mute[(size_t)i]->load() > 0.5f;
        t.solo = raw.solo[(size_t)i]->load() > 0.5f;
    }
    // --- Ableton Link : tempo, barres de mesure et départ/arrêt partagés
    const bool useLink = linkOn.load();
    LinkSync::State ls;
    if (useLink) {
        const auto latency = (std::int64_t)((getLatencySamples() + n) / rate * 1e6);
        const bool asked = wantPlay.load();
        if (asked != lastLinkWant) {  // Play / Stop appuyé ici : pour tout le monde, à la prochaine mesure
            link.audioRequestPlay(asked, bpb, latency);
            lastLinkWant = asked;
        }
        ls = link.audioState(bpb, latency);
        if (ls.playing != asked) wantPlay.store(ls.playing);  // départ ou arrêt venu d'Ableton
        lastLinkWant = ls.playing;
        s.globalBPM = ls.tempo;
        s.presetBPM = false;  // le tempo de Link a été réglé sur celui de la loop
        hostSynced.store(false);
    }

    // tempo affiché : celui qu'on entend (jamais de verrou ici, on est dans le fil audio)
    const double orig = loopBpm.load();
    shownBPM.store((s.presetBPM && orig > 0 ? orig : s.globalBPM) * s.feel);

    // --- lecture : bouton Play, Link, ou lecture du logiciel hôte quand on est calé dessus
    const bool hostDrives = !useLink && sync && hostPlaying;
    if (!useLink && sync && lastHostPlaying && !hostPlaying) wantPlay.store(false);  // l'hôte s'arrête : on s'arrête
    if (hostDrives && !lastHostPlaying) wantPlay.store(true);
    lastHostPlaying = hostPlaying;
    const bool want = useLink ? ls.playing : (wantPlay.load() || hostDrives);
    const bool fade = raw.fade->load() > 0.5f;
    // durée des fondus : en mesures, au tempo joué
    const double barSec = bpb * 60.0 / std::max(20.0, (s.presetBPM && orig > 0 ? orig : s.globalBPM) * s.feel);
    // départ (hors horloge d'Ableton / Link) : on attend que les loops soient prêtes au tempo joué
    // (quelques centaines de millisecondes au plus) plutôt que de partir avec un son accéléré ou ralenti
    bool waitStretch = false;
    if (want && !looperPlaying && !useLink && !hostDrives) {
        bool pending = false;
        for (auto& l : lanes) pending = pending || l->stretchPending();
        if (pending && startWait < (int)(1.5 * rate)) { startWait += n; waitStretch = true; }
    }
    if (!want || looperPlaying) startWait = 0;
    if (want && !looperPlaying && !waitStretch) {
        startWait = 0;
        looperPlaying = true;
        stopAfterFade = false;
        const double secs = raw.fadeIn->load() * barSec;
        if (fade && secs > 0.005) { fadeGain.reset(rate, secs); fadeGain.setCurrentAndTargetValue(0.f); fadeGain.setTargetValue(1.f); }
        else fadeGain.setCurrentAndTargetValue(1.f);
    } else if (!want && looperPlaying && !stopAfterFade) {
        const double secs = raw.fadeOut->load() * barSec;
        if (fade && secs > 0.005) {
            stopAfterFade = true;
            const float now = fadeGain.getCurrentValue();
            fadeGain.reset(rate, secs);
            fadeGain.setCurrentAndTargetValue(now);
            fadeGain.setTargetValue(0.f);
        } else {
            looperPlaying = false;
        }
    } else if (want && stopAfterFade) {  // relancé pendant le fondu de fin
        stopAfterFade = false;
        fadeGain.setTargetValue(1.f);
    }
    if (stopAfterFade && !fadeGain.isSmoothing()) {
        looperPlaying = false;
        stopAfterFade = false;
        fadeGain.setCurrentAndTargetValue(1.f);
    }
    s.playing = looperPlaying;
    s.crossfade = raw.xfade->load() > 0.5f ? raw.xfadeLen->load() * barSec : 0.0;
    s.switchQuantize = (int)raw.switchQ->load();
    // calage sur la position du logiciel hôte : seulement si on joue à son tempo
    // (sinon les deux tempos diffèrent et la lecture sauterait sans cesse)
    if (useLink) {
        s.hostClock = ls.playing;
        s.hostBeats = ls.beat;
    } else if (hostDrives && hostPpq >= 0 && !s.presetBPM) {
        s.hostClock = true;
        s.hostBeats = hostPpq;
    }

    float* L = work.getWritePointer(0);
    float* R = work.getWritePointer(1);
    // chaque piste dans son tampon, le métronome à part
    if ((int)clickL.size() < n) {  // hôte qui dépasse la taille annoncée (rare)
        for (auto& v : trackBuf) v.assign((size_t)n, 0.f);
        clickL.assign((size_t)n, 0.f);
        clickR.assign((size_t)n, 0.f);
    }
    std::array<africanloops::Bus, kNumTracks> buses;
    std::array<bool, kNumTracks> active{};
    for (size_t i = 0; i < (size_t)kNumTracks; ++i) {
        buses[i] = africanloops::Bus{trackBuf[2 * i].data(), trackBuf[2 * i + 1].data()};
        active[i] = true;
    }
    // chaque tranche joue sa loop dans son tampon ; solo : les autres tranches se taisent
    bool anySolo = false;
    for (const auto& t : s.tracks) anySolo = anySolo || t.solo;
    for (int i = 0; i < kNumTracks; ++i) {
        MixSettings si = s;
        si.tracks = {};
        si.tracks[0] = s.tracks[(size_t)i];
        si.tracks[0].solo = false;
        si.tracks[0].mute = s.tracks[(size_t)i].mute || (anySolo && !s.tracks[(size_t)i].solo);
        si.metronome = i == 0 && s.metronome;  // un seul métronome
        std::array<africanloops::Bus, kNumTracks> one{};
        one[0] = buses[(size_t)i];
        lanes[(size_t)i]->processTracks(si, one, i == 0 ? africanloops::Bus{clickL.data(), clickR.data()} : africanloops::Bus{}, n);
    }

    // effets : égaliseur de chaque piste, réverbération, master
    FxChain::Settings fs;
    for (size_t i = 0; i < (size_t)kNumTracks; ++i) {
        fs.trackLow[i] = raw.tLow[i]->load();
        fs.trackMid[i] = raw.tMid[i]->load();
        fs.trackHigh[i] = raw.tHigh[i]->load();
        fs.send[i] = raw.send[i]->load();
    }
    fs.master = s.master; fs.masterPan = s.masterPan; fs.masterMute = s.masterMute;
    fs.lp = raw.lp->load(); fs.hp = raw.hp->load(); fs.warmth = raw.warmth->load();
    // MIX BUS éteint : égaliseur, compresseur et limiteur du mix sont tous coupés (bouton MIX BUS de la façade)
    const bool mixBus = raw.masterFx->load() > 0.5f;
    fs.eqLow = mixBus ? raw.eqLow->load() : 0.f; fs.eqLowFreq = raw.eqLowFreq->load(); fs.eqLowMid = mixBus ? raw.eqLowMid->load() : 0.f;
    fs.eqHighMid = mixBus ? raw.eqHighMid->load() : 0.f; fs.eqHigh = mixBus ? raw.eqHigh->load() : 0.f;
    fs.dynamics = mixBus;
    fs.compThreshold = raw.compThr->load(); fs.compRatio = raw.compRatio->load(); fs.compAttack = raw.compAtk->load();
    fs.compRelease = raw.compRel->load(); fs.makeup = raw.makeup->load(); fs.ceiling = raw.ceiling->load();
    fs.reverbOn = raw.sendFx->load() > 0.5f;
    fs.revSize = raw.revSize->load(); fs.revDamping = raw.revDamp->load(); fs.revWidth = raw.revWidth->load();
    fs.revPredelay = raw.revPre->load(); fs.revLowCut = raw.revLowCut->load(); fs.revHighCut = raw.revHighCut->load();
    fs.revLevel = raw.revLevel->load();
    fs.modOn = raw.modFx->load() > 0.5f;
    fs.modType = (int)raw.modType->load();
    fs.modRate = raw.modRate->load(); fs.modDepth = raw.modDepth->load(); fs.modFeedback = raw.modFb->load(); fs.modMix = raw.modMix->load();
    fs.echoOn = raw.echo->load() > 0.5f;
    static constexpr float divs[4] = {1.f, 0.75f, 0.5f, 0.25f};
    fs.echoBeats = divs[juce::jlimit(0, 3, (int)raw.echoDiv->load())];
    fs.echoFeedback = raw.echoFb->load(); fs.echoMix = raw.echoMix->load(); fs.echoPingPong = raw.echoPing->load() > 0.5f;
    fs.echoLowCut = raw.echoLowCut->load();
    fs.bpm = (s.presetBPM && orig > 0 ? orig : s.globalBPM) * s.feel;
    fx.process(buses, active, L, R, n, fs);
    reduction.store(fx.gainReduction());

    juce::AudioBuffer<float> view(work.getArrayOfWritePointers(), 2, n);

    // fondu d'entrée / de sortie
    if (fadeGain.isSmoothing() || fadeGain.getCurrentValue() < 1.f) {
        for (int i = 0; i < n; ++i) {
            float g = fadeGain.getNextValue();
            L[i] *= g;
            R[i] *= g;
        }
    }
    if (raw.mono->load() > 0.5f)
        for (int i = 0; i < n; ++i) L[i] = R[i] = 0.5f * (L[i] + R[i]);
    for (int i = 0; i < n; ++i) {  // métronome : par-dessus, sans effets
        L[i] += clickL[(size_t)i];
        R[i] += clickR[(size_t)i];
    }

    // protection : le son ne dépasse jamais le maximum (pas de grésillement
    // dans le logiciel de musique, même avec tous les effets et le volume à fond)
    {
        juce::dsp::AudioBlock<float> blk(view);
        juce::dsp::ProcessContextReplacing<float> ctx(blk);
        safety.process(ctx);
    }
    // plafond doux à -0,3 dB : arrondit les toutes petites crêtes au lieu de les écrêter
    constexpr float knee = 0.8f, ceiling = 0.966f;
    for (auto* ch : {L, R})
        for (int i = 0; i < n; ++i) {
            float a = std::abs(ch[i]);
            if (a > knee) ch[i] = std::copysign(knee + (ceiling - knee) * std::tanh((a - knee) / (ceiling - knee)), ch[i]);
        }

    float pl = outPeakL.load() * 0.85f, pr = outPeakR.load() * 0.85f;
    for (int i = 0; i < n; ++i) {
        // protection : jamais de valeur invalide envoyée au logiciel hôte
        if (!std::isfinite(L[i])) L[i] = 0;
        if (!std::isfinite(R[i])) R[i] = 0;
        pl = std::max(pl, std::abs(L[i]));
        pr = std::max(pr, std::abs(R[i]));
    }
    outPeakL.store(pl);
    outPeakR.store(pr);

    if (buffer.getNumChannels() >= 2) {
        buffer.copyFrom(0, 0, L, n);
        buffer.copyFrom(1, 0, R, n);
    } else if (buffer.getNumChannels() == 1) {
        for (int i = 0; i < n; ++i) buffer.getWritePointer(0)[i] = 0.5f * (L[i] + R[i]);
    }
    // REC : seulement pendant la lecture (le fichier commence pile au premier temps joué)
    if (looperPlaying && recActive.load() != nullptr) {
        const juce::GenericScopedTryLock<juce::CriticalSection> lk(recLock);  // jamais d'attente sur le fil audio
        if (lk.isLocked())
            if (auto* w = recActive.load()) {
                const float* chans[2] = {L, R};
                w->write(chans, n);
            }
    }
}

// ------------------------------------------------------------------ chargement

namespace {
// MP3 en mémoire (fichier .mp3, ou MP3 caché dans un .wav) → son prêt à boucler.
bool decodeMp3(const uint8_t* p, size_t size, Audio& out, juce::String& err) {
    const std::vector<uint8_t> bytes(p, p + size);
    // le son commence après les étiquettes (pochette, titre…, parfois plusieurs) : on
    // l'y prend directement, sinon le décodeur ajoute du silence ou abandonne
    const size_t start = mp3AudioStart(bytes);
    if (start == SIZE_MAX) {
        err = juce::String::fromUTF8("ce MP3 ne contient pas de son lisible (fichier abîmé ou mal nommé)");
        return false;
    }
    // toujours le décodeur MP3 de JUCE (même comportement sur Windows et Mac) : la
    // coupe exacte du silence de l'encodeur dépend de lui
    juce::MP3AudioFormat fmt;
    std::unique_ptr<juce::AudioFormatReader> reader(
        fmt.createReaderFor(new juce::MemoryInputStream(p + start, size - start, false), true));
    if (!reader) {
        err = juce::String::fromUTF8("le décodeur MP3 n'arrive pas à lire ce fichier");
        return false;
    }
    const auto maxLen = (juce::int64)(reader->sampleRate * kMaxSeconds);
    auto gap = readMp3Gapless(bytes);
    juce::int64 total = reader->lengthInSamples;
    // la longueur annoncée par le décodeur est fausse pour les MP3 à 22 kHz (il compte
    // 1152 échantillons par bloc au lieu de 576) : on prend le nombre de blocs écrit dans le fichier
    if (gap.frames > 0) total = std::min<juce::int64>(total, gap.frames * (reader->sampleRate >= 32000 ? 1152 : 576));
    const int len = (int)std::min(total, maxLen);
    if (len <= 0 || reader->sampleRate < 1000) { err = juce::String::fromUTF8("MP3 vide ou abîmé"); return false; }
    // lecture par morceaux : pour certains MP3 (22 kHz…), la longueur annoncée est
    // fausse ; on garde tout ce qui se lit vraiment
    out = Audio{};
    out.rate = (int)std::lround(reader->sampleRate);
    out.L.reserve((size_t)len);
    out.R.reserve((size_t)len);
    const int chans = (int)std::max(1u, std::min(2u, reader->numChannels));
    juce::AudioBuffer<float> buf(chans, 16384);
    for (int pos = 0, step = 16384; pos < len;) {
        const int n = std::min(step, len - pos);
        if (!reader->read(&buf, 0, n, pos, true, true)) {
            if (step <= 64) break;  // vraie fin du son
            step /= 4;              // on s'approche de la fin par petits morceaux : rien n'est perdu
            continue;
        }
        out.L.insert(out.L.end(), buf.getReadPointer(0), buf.getReadPointer(0) + n);
        const float* r = buf.getReadPointer(chans > 1 ? 1 : 0);
        out.R.insert(out.R.end(), r, r + n);
        pos += n;
    }
    if (out.frames() == 0) { err = juce::String::fromUTF8("lecture du MP3 impossible"); return false; }
    for (auto* v : {&out.L, &out.R})
        for (auto& x : *v)
            if (!std::isfinite(x)) x = 0;
    out.metaBPM = readMp3Bpm(bytes);  // tempo écrit dans l'étiquette
    if (!gap.found) {
        out.lengthUncertain = true;  // le silence de fin de l'encodeur est inconnu
        // pas de chiffres écrits par l'encodeur (MP3 dans un WAV, vieux encodeurs) : le
        // retard habituel est de 576 échantillons ; on le retire s'il ne contient presque rien
        float peak = 0, head = 0;
        for (size_t i = 0; i < out.L.size(); ++i) {
            const float v = std::max(std::abs(out.L[i]), std::abs(out.R[i]));
            peak = std::max(peak, v);
            if (i < 1105) head = std::max(head, v);
        }
        if (out.frames() > 4 * 1105 && head < 0.03f * peak) {
            gap.found = true;
            gap.delay = 576;
        }
    }
    trimMp3(out, gap);  // silence de l'encodeur coupé à l'échantillon près : boucle sans trou
    prepareLoop(out, !gap.found);  // sinon : on le retire à l'oreille
    if (out.frames() == 0) { err = juce::String::fromUTF8("MP3 vide"); return false; }
    return true;
}
}  // namespace

bool AfricanLoopsProcessor::loadAudio(const juce::File& f, Audio& out, juce::String& err) {
    // loop intégrée : déchiffrée et décodée en mémoire, déjà préparée (premier temps, boucle)
    if (isBuiltIn(f)) return BuiltInPack::get().decode(f, out, err);
    if (!f.existsAsFile()) { err = juce::String::fromUTF8("fichier introuvable"); return false; }
    if (f.getSize() > 400 * 1024 * 1024) { err = juce::String::fromUTF8("fichier trop gros pour une loop"); return false; }
    juce::MemoryBlock data;
    if (!f.loadFileAsData(data) || data.getSize() == 0) { err = juce::String::fromUTF8("impossible d'ouvrir le fichier"); return false; }
    auto* p = static_cast<const uint8_t*>(data.getData());
    if (f.hasFileExtension("mp3")) return decodeMp3(p, data.getSize(), out, err);

    // WAV : lu par le moteur (tempo et points de boucle écrits dans le fichier, PCM,
    // flottant, A-law, µ-law, ADPCM)
    std::string e;
    const std::vector<uint8_t> bytes(p, p + data.getSize());
    if (parseWAV(bytes, out, e) && out.frames() > 0) {
        prepareLoop(out, false);
        return true;
    }
    // « WAV » qui contient en fait du MP3
    size_t off = 0, len = 0;
    if (wavMp3Payload(bytes, off, len) && decodeMp3(p + off, len, out, err)) return true;
    // dernier essai : les lecteurs de JUCE (RF64, AIFF mal nommé…)
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(std::make_unique<juce::MemoryInputStream>(data, false)));
    if (!reader || reader->lengthInSamples <= 0 || reader->sampleRate < 1000) {
        err = e.empty() ? juce::String::fromUTF8("format non reconnu (WAV ou MP3)") : juce::String::fromUTF8(e.c_str());
        return false;
    }
    const int n = (int)std::min(reader->lengthInSamples, (juce::int64)(reader->sampleRate * kMaxSeconds));
    juce::AudioBuffer<float> buf((int)std::max(1u, std::min(2u, reader->numChannels)), n);
    if (!reader->read(&buf, 0, n, 0, true, true)) { err = juce::String::fromUTF8("lecture impossible"); return false; }
    out = Audio{};
    out.rate = (int)std::lround(reader->sampleRate);
    out.L.assign(buf.getReadPointer(0), buf.getReadPointer(0) + n);
    const float* r = buf.getReadPointer(buf.getNumChannels() > 1 ? 1 : 0);
    out.R.assign(r, r + n);
    for (auto* v : {&out.L, &out.R})
        for (auto& x : *v)
            if (!std::isfinite(x)) x = 0;
    prepareLoop(out, false);
    return out.frames() > 0;
}

void AfricanLoopsProcessor::loadLoopAsync(const juce::File& file, int track) {
    if (track < 0 || track >= kNumTracks) track = target.load();
    const int ticket = ++trackTicket[(size_t)track];
    loading.store(true);
    loadPool.addJob([this, file, ticket, track] { loadLoopNow(file, ticket, track); });
}

void AfricanLoopsProcessor::loadLoopNow(const juce::File& file, int ticket, int track) {
    auto stale = [&] { return closing.load() || ticket != trackTicket[(size_t)track].load(); };
    if (stale()) return;  // une autre loop a déjà été choisie pour cette tranche : rien à faire
    // déjà jouée il y a peu : tout est prêt, elle part tout de suite
    if (auto hit = fromCache(file)) {
        publishLoad(hit, track, ticket);
        return;
    }
    auto c = std::make_shared<Current>();
    c->file = file;
    // loop déjà analysée avec le dossier : on réutilise tout (tempo, coups, calage), rien à recalculer
    std::shared_ptr<const Library> lib0;
    const Entry* known = findEntry(file, lib0);
    Audio a;
    juce::String err;
    bool loaded;
    if (known) {
        africanloops::AlignHint hint(known->info.alignShift, known->info.alignLen);
        loaded = loadAudio(file, a, err);
    } else {
        loaded = loadAudio(file, a, err);
    }
    if (!loaded) {
        if (!stale()) {
            std::lock_guard<std::mutex> lk(stateMu);
            error = file.getFileName() + " : " + lang::tr(err);
            loading.store(false);
            ++loads;
        }
        return;
    }
    if (stale()) return;
    if (known) c->info = known->info;
    else c->info = analyse(a, toUtf8(file));
    if (stale()) return;
    // forme d'onde réduite (affichage)
    const int points = 1200, frames = a.frames();
    c->overview.assign(points, 0.f);
    for (int i = 0; i < frames; ++i) {
        auto p = (size_t)((juce::int64)i * points / std::max(1, frames));
        auto j = (size_t)i;
        c->overview[p] = std::max(c->overview[p], 0.5f * std::abs(a.L[j] + a.R[j]));
    }
    // la loop entière, telle quelle, sur sa tranche (pas de découpage en percussions)
    c->stems = {Stem{"LOOP", std::make_shared<Audio>(std::move(a))}};
    if (stale()) return;
    publishLoad(c, track, ticket);
    addToCache(c);
}

std::shared_ptr<AfricanLoopsProcessor::Current> AfricanLoopsProcessor::fromCache(const juce::File& f) {
    std::lock_guard<std::mutex> lk(cacheMu);
    for (auto it = cache.begin(); it != cache.end(); ++it)
        if (it->file == f) {
            if (it->modified != f.getLastModificationTime() || it->size != f.getSize()) {  // fichier modifié
                cacheBytes -= it->bytes;
                cache.erase(it);
                return nullptr;
            }
            cache.splice(cache.begin(), cache, it);  // la plus récente en tête
            return cache.front().c;
        }
    return nullptr;
}

void AfricanLoopsProcessor::addToCache(const std::shared_ptr<Current>& c) {
    size_t bytes = 0;
    for (const auto& s : c->stems)
        if (s.audio) bytes += (s.audio->L.size() + s.audio->R.size()) * sizeof(float);
    constexpr size_t budget = 300u * 1024 * 1024;  // 300 Mo au plus pour les loops récentes
    if (bytes > budget / 3) return;                // très longue loop : pas gardée
    std::lock_guard<std::mutex> lk(cacheMu);
    for (auto it = cache.begin(); it != cache.end(); ++it)
        if (it->file == c->file) {
            cacheBytes -= it->bytes;
            cache.erase(it);
            break;
        }
    cache.push_front({c->file, c->file.getLastModificationTime(), c->file.getSize(), c, bytes});
    cacheBytes += bytes;
    while (cacheBytes > budget && cache.size() > 1) {
        cacheBytes -= cache.back().bytes;
        cache.pop_back();
    }
}

void AfricanLoopsProcessor::publishLoad(std::shared_ptr<Current> c, int track, int ticket) {
    const bool chosen = track == target.load();
    // préparation de la lecture d'abord, sans bloquer l'interface (elle lit « curs » pendant ce temps)
    if (chosen && params.getRawParameterValue(ids::autoMeter)->load() > 0.5f) {  // la signature suit la loop
        autoMeterValue.store(juce::jlimit(0, 2, c->info.meter));
        meterStale.store(true);
    }
    if (ticket != trackTicket[(size_t)track].load()) return;
    // en lecture : elle entre sur le temps (à la mesure, au temps ou en direct, au choix), calée sur les autres
    lanes[(size_t)track]->load(c->info, c->stems, false);
    kickStretch();  // puis préparée au tempo joué, en arrière-plan
    {
        std::lock_guard<std::mutex> lk(stateMu);
        curs[(size_t)track] = std::move(c);
        if (chosen) {
            loopBpm.store(curs[(size_t)track]->info.tempo.bpm);
            if (linkOn.load() && curs[(size_t)track]->info.tempo.bpm > 0)
                link.setTempo(curs[(size_t)track]->info.tempo.bpm);  // tout le monde prend le tempo de la loop
        }
        error.clear();
    }
    loading.store(false);
    ++loads;
}

std::shared_ptr<const AfricanLoopsProcessor::Current> AfricanLoopsProcessor::current() const { return currentOf(target.load()); }

std::shared_ptr<const AfricanLoopsProcessor::Current> AfricanLoopsProcessor::currentOf(int track) const {
    if (track < 0 || track >= kNumTracks) return nullptr;
    std::lock_guard<std::mutex> lk(stateMu);
    return curs[(size_t)track];
}

void AfricanLoopsProcessor::setTargetTrack(int track) {
    if (track < 0 || track >= kNumTracks) return;
    target.store(track);
    if (auto c = currentOf(track)) {
        loopBpm.store(c->info.tempo.bpm);
        if (params.getRawParameterValue(ids::autoMeter)->load() > 0.5f) {
            autoMeterValue.store(juce::jlimit(0, 2, c->info.meter));
            meterStale.store(true);
        }
    }
    ++loads;
}

void AfricanLoopsProcessor::clearTrack(int track) {
    if (track < 0 || track >= kNumTracks) return;
    ++trackTicket[(size_t)track];  // un chargement en cours pour cette tranche est abandonné
    lanes[(size_t)track]->unload();
    {
        std::lock_guard<std::mutex> lk(stateMu);
        curs[(size_t)track].reset();
    }
    ++loads;
}

int AfricanLoopsProcessor::trackOf(const juce::File& f) const {
    std::lock_guard<std::mutex> lk(stateMu);
    for (int i = 0; i < kNumTracks; ++i)
        if (curs[(size_t)i] && curs[(size_t)i]->file == f) return i;
    return -1;
}

int AfricanLoopsProcessor::firstFreeTrack() const {
    std::lock_guard<std::mutex> lk(stateMu);
    for (int i = 0; i < kNumTracks; ++i)
        if (!curs[(size_t)i]) return i;
    return -1;
}

juce::String AfricanLoopsProcessor::loadError() const {
    std::lock_guard<std::mutex> lk(stateMu);
    return error;
}

// dossier de loops partagé : le dernier choisi (logiciel seul ou plugin) sert à tout nouveau projet
static juce::File lastFolderFile() {
    return africanloops::appFolder().getChildFile("dernier_dossier.txt");
}

void AfricanLoopsProcessor::openFolder(const juce::File& dir) {
    if (dir.isDirectory() && dir != libraryFolder()) {
        {
            std::lock_guard<std::mutex> lk(stateMu);
            folder = dir;
        }
        // l'index déjà fait est lu à côté (une grosse bibliothèque prend une demi-seconde) :
        // la fenêtre s'ouvre tout de suite, les loops apparaissent juste après
        scanPool.addJob([this, dir] {
            auto l = std::make_shared<Library>();
            if (Library::loadIndex(toUtf8(dir), *l)) {
                l->root = toUtf8(dir);
                std::lock_guard<std::mutex> lk(stateMu);
                if (!lib) {
                    l->buildIndex();
                    lib = l;
                    ++libs;
                }
            }
        });
        // puis on regarde si des loops ont été ajoutées ou modifiées depuis
        // (seules celles-là sont analysées ; même fil, donc après la lecture de l'index)
        scanFolderAsync(dir);
    } else if (dir.isDirectory()) {
        scanFolderAsync(dir);
    }
}

// toute la dernière session (loops des 8 tranches, mixer, tempo, effets, dossier) : un nouveau projet,
// le plugin comme le logiciel seul, s'ouvre avec ce que tu avais en fermant
static juce::File lastSessionFile() {
    return africanloops::appFolder().getChildFile("derniere_session.xml");
}

void AfricanLoopsProcessor::saveLastSession() {
    bool any = false;
    for (int i = 0; i < kNumTracks; ++i) any = any || currentOf(i) != nullptr;
    if (!any) return;  // un plugin vide ne remplace pas la dernière vraie session
    if (auto xml = fullState().createXml()) {
        const auto text = xml->toString();
        if (text == lastSessionText) return;  // rien n'a changé (certains logiciels demandent l'état très souvent)
        lastSessionFile().getParentDirectory().createDirectory();
        const auto tmp = lastSessionFile().getSiblingFile("derniere_session.tmp");
        if (tmp.replaceWithText(text) && tmp.moveFileTo(lastSessionFile())) lastSessionText = text;
    }
}

void AfricanLoopsProcessor::useLastSessionIfNew() {
    if (stateApplied.load()) return;  // projet rouvert : il garde ce qui a été enregistré avec lui
    if (auto xml = juce::XmlDocument::parse(lastSessionFile()))
        if (xml->hasTagName(params.state.getType())) applyState(juce::ValueTree::fromXml(*xml));
    // le tempo ne change jamais tout seul en changeant de loop (ORIGINAL éteint : la loop prend le tempo choisi)
    if (auto* prm = params.getParameter(ids::presetBpm)) prm->setValueNotifyingHost(0.f);
    // nouveau projet dans un DAW : les loops suivent toujours son tempo, sans rien toucher (LINK allumé)
    if (wrapperType != wrapperType_Standalone)
        if (auto* prm = params.getParameter(ids::link)) prm->setValueNotifyingHost(1.f);
}

void AfricanLoopsProcessor::useLastFolderIfNone() {
    if (libraryFolder() != juce::File()) return;
    const juce::File dir(lastFolderFile().loadFileAsString().trim());
    if (juce::File::isAbsolutePath(dir.getFullPathName()) && dir.isDirectory()) openFolder(dir);
}

void AfricanLoopsProcessor::scanFolderAsync(const juce::File& dir, bool force) {
    if (!dir.isDirectory()) return;
    // le logiciel hôte peut rouvrir le projet plusieurs fois de suite : une
    // vérification du même dossier toutes les 30 secondes suffit
    const auto now = juce::Time::getMillisecondCounter();
    if (!force && library() && dir == lastScanDir && now - lastScanMs < 30000) return;
    if (scanning.exchange(true)) return;
    lastScanDir = dir;
    lastScanMs = now;
    scanDone.store(0);
    scanTotal.store(0);
    {
        std::lock_guard<std::mutex> lk(stateMu);
        folder = dir;
    }
    if (lastFolderFile().loadFileAsString().trim() != dir.getFullPathName()) {
        lastFolderFile().getParentDirectory().createDirectory();
        lastFolderFile().replaceWithText(dir.getFullPathName());
    }
    ++libs;
    const bool firstTime = library() == nullptr;
    scanPool.addJob([this, dir, firstTime] {
        auto l = std::make_shared<Library>();
        std::string err;
        // première analyse : jusqu'à 4 fils (la moitié des cœurs : le son garde l'autre moitié) ;
        // ensuite (vérification) : 1 seul, pour ne jamais gêner le son
        const int threads = firstTime ? std::max(1, std::min(6, juce::SystemStats::getNumCpus() / 2)) : 1;
        // gros dossier (600 loops et plus) : les loops déjà analysées s'affichent toutes les 2 secondes,
        // on peut choisir et jouer sans attendre la fin
        auto partial = [this](const Library& snap) {
            if (scanStop.load()) return;
            auto p = std::make_shared<Library>();
            p->root = snap.root;
            p->styles = snap.styles;
            for (const auto& e : snap.entries)
                if (e.size >= 0 && e.error.empty()) p->entries.push_back(e);
            std::sort(p->entries.begin(), p->entries.end(), [](const Entry& a, const Entry& b) {
                if (a.category != b.category) return a.category < b.category;
                return juce::String::fromUTF8(a.path.c_str()).compareIgnoreCase(juce::String::fromUTF8(b.path.c_str())) < 0;
            });
            p->buildIndex();
            std::lock_guard<std::mutex> lk(stateMu);
            if (lib && lib->root == p->root && lib->entries.size() >= p->entries.size()) return;  // rien de nouveau à montrer
            lib = std::move(p);
            ++libs;
        };
        bool ok = Library::scan(
            toUtf8(dir), *l, err,
            [this](int d, int t, const std::string&) { scanDone.store(d); scanTotal.store(t); },
            [](const std::string& path, Audio& out, std::string& e) {
                juce::String je;
                bool r = loadAudio(toFile(path), out, je);
                e = je.toStdString();
                return r;
            },
            threads, &scanStop, partial);
        if (scanStop.load()) { scanning.store(false); return; }
        {
            std::lock_guard<std::mutex> lk(stateMu);
            if (ok) { l->buildIndex(); lib = l; }
            else error = lang::tr(juce::String::fromUTF8(err.c_str()));
        }
        scanning.store(false);
        ++libs;
    });
}

std::shared_ptr<const Library> AfricanLoopsProcessor::library() const {
    std::lock_guard<std::mutex> lk(stateMu);
    return lib;
}

juce::File AfricanLoopsProcessor::libraryFolder() const {
    std::lock_guard<std::mutex> lk(stateMu);
    return folder;
}

void AfricanLoopsProcessor::editLibrary(const std::function<bool(Library&)>& change) {
    std::lock_guard<std::mutex> lk(stateMu);
    if (!lib) return;
    auto copy = std::make_shared<Library>(*lib);
    if (change(*copy)) {
        copy->save();
        copy->buildIndex();
        lib = copy;
        ++libs;
    }
}

void AfricanLoopsProcessor::setFavorite(const juce::String& path, bool on, bool builtIn) {
    if (!builtIn) {
        editLibrary([&](Library& l) { return l.setFavorite(path.toStdString(), on); });
        return;
    }
    // loops intégrées : les étoiles sont gardées à part (le paquet ne change jamais)
    std::lock_guard<std::mutex> lk(stateMu);
    if (!packLib) return;
    auto copy = std::make_shared<Library>(*packLib);
    if (!copy->setFavorite(path.toStdString(), on)) return;
    juce::StringArray favs;
    for (const auto& e : copy->entries)
        if (e.favorite) favs.add(juce::String::fromUTF8(e.path.c_str()));
    appFolder().createDirectory();
    appFolder().getChildFile("favoris-inclus.txt").replaceWithText(favs.joinIntoString("\n"));
    copy->buildIndex();
    packLib = copy;
    ++libs;
}

bool AfricanLoopsProcessor::isBuiltIn(const juce::File& f) { return BuiltInPack::get().contains(f); }

bool AfricanLoopsProcessor::loopExists(const juce::File& f) { return isBuiltIn(f) ? BuiltInPack::get().has(f) : f.existsAsFile(); }

std::shared_ptr<const Library> AfricanLoopsProcessor::builtInLibrary() const {
    std::lock_guard<std::mutex> lk(stateMu);
    return packLib;
}

const Entry* AfricanLoopsProcessor::findEntry(const juce::File& f, std::shared_ptr<const Library>& holder) const {
    const bool builtIn = isBuiltIn(f);
    {
        std::lock_guard<std::mutex> lk(stateMu);
        holder = builtIn ? packLib : lib;
    }
    if (!holder) return nullptr;
    const Entry* e = holder->find(toUtf8(f));
    if (e && !builtIn && !holder->upToDate(*e)) return nullptr;
    return e;
}

// La bibliothèque intégrée s'ouvre dès que la licence est là (déchiffrée en mémoire, hors du fil de l'interface).
void AfricanLoopsProcessor::loadBuiltIn() {
    if (packLoading.exchange(true)) return;
    loadPool.addJob([this] {
        auto base = BuiltInPack::get().library();
        if (base) {
            auto l = std::make_shared<Library>(*base);
            const auto favs = juce::StringArray::fromLines(appFolder().getChildFile("favoris-inclus.txt").loadFileAsString());
            for (auto& e : l->entries) e.favorite = favs.contains(juce::String::fromUTF8(e.path.c_str()));
            l->buildIndex();
            std::lock_guard<std::mutex> lk(stateMu);
            packLib = std::move(l);
            ++libs;
        } else {
            packLoading.store(false);  // pas encore de licence : on réessaiera
        }
    });
}

juce::File AfricanLoopsProcessor::styleFolder(const juce::String& style) const {
    return libraryFolder().getChildFile(juce::File::createLegalFileName(style.trim()));
}

bool AfricanLoopsProcessor::addStyle(const juce::String& name) {
    bool ok = false;
    editLibrary([&](Library& l) { return ok = l.addStyle(name.trim().toStdString()); });
    if (ok) styleFolder(name).createDirectory();  // les loops importées iront dans ce dossier
    return ok;
}

int AfricanLoopsProcessor::importLoops(const juce::Array<juce::File>& files, const juce::String& style) {
    const auto dir = libraryFolder();
    if (!dir.isDirectory() || style.trim().isEmpty()) return 0;
    auto target = styleFolder(style);
    target.createDirectory();
    int n = 0;
    for (const auto& f : files) {
        if (!f.existsAsFile() || !f.hasFileExtension("wav;wave;mp3")) continue;
        auto dest = target.getChildFile(f.getFileName());
        if (dest == f) continue;
        if (dest.existsAsFile()) dest = target.getNonexistentChildFile(f.getFileNameWithoutExtension(), f.getFileExtension(), false);
        n += f.copyFileTo(dest) ? 1 : 0;
    }
    if (n > 0) {
        // le dossier porte déjà le nom du style ; s'il a été renommé à la main, on range les loops dedans
        scanFolderAsync(dir, true);
    }
    return n;
}

void AfricanLoopsProcessor::setCategory(const juce::String& path, const juce::String& category) {
    std::lock_guard<std::mutex> lk(stateMu);
    if (!lib) return;
    auto copy = std::make_shared<Library>(*lib);
    if (copy->setCategory(path.toStdString(), category.toStdString())) {
        copy->save();
        copy->buildIndex();
        lib = copy;
        ++libs;
    }
}

void AfricanLoopsProcessor::renameCategory(const juce::String& from, const juce::String& to) {
    std::lock_guard<std::mutex> lk(stateMu);
    if (!lib || to.trim().isEmpty()) return;
    auto copy = std::make_shared<Library>(*lib);
    if (copy->renameCategory(from.toStdString(), to.trim().toStdString()) > 0) {
        copy->save();
        copy->buildIndex();
        lib = copy;
        ++libs;
    }
}

void AfricanLoopsProcessor::removeCategory(const juce::String& name) {
    std::lock_guard<std::mutex> lk(stateMu);
    if (!lib) return;
    auto copy = std::make_shared<Library>(*lib);
    if (copy->removeCategory(name.toStdString()) > 0) {
        copy->save();
        copy->buildIndex();
        lib = copy;
        ++libs;
    }
}

float AfricanLoopsProcessor::trackPeak(int i) const {
    auto* l = lane(i);
    return l ? l->trackPeak(0) : 0.f;
}

// ------------------------------------------------------------------ glisser-déposer

juce::File AfricanLoopsProcessor::bounceToFile(int trackIndex) {
    std::shared_ptr<Audio> a;
    double bpm = 0;
    std::shared_ptr<Current> c;
    {
        std::lock_guard<std::mutex> lk(stateMu);
        if (trackIndex >= 0) {  // une tranche seule
            if (trackIndex >= kNumTracks || !curs[(size_t)trackIndex]) return {};
            c = curs[(size_t)trackIndex];
            a = lanes[(size_t)trackIndex]->bounce(0, 1, bpm);
        } else {  // tout le mélange : la boucle la plus longue, les autres loops se répètent dessus
            const bool anySolo = std::any_of(raw.solo.begin(), raw.solo.end(), [](auto* v) { return v->load() > 0.5f; });
            double len = 0;
            for (int i = 0; i < kNumTracks; ++i)
                if (curs[(size_t)i]) {
                    len = std::max(len, lanes[(size_t)i]->loopLength());
                    if (!c || i == target.load()) c = curs[(size_t)i];
                }
            if (!c || len <= 0) return {};
            const int frames = (int)std::lround(len);
            for (int i = 0; i < kNumTracks; ++i) {
                if (!curs[(size_t)i]) continue;
                if (raw.mute[(size_t)i]->load() > 0.5f || (anySolo && raw.solo[(size_t)i]->load() <= 0.5f)) continue;
                double b = 0;
                auto one = lanes[(size_t)i]->bounce(-1, 1, b, frames);
                if (!one) continue;
                bpm = b;
                if (!a) { a = one; continue; }
                for (size_t k = 0; k < a->L.size() && k < one->L.size(); ++k) { a->L[k] += one->L[k]; a->R[k] += one->R[k]; }
            }
        }
    }
    if (!a || a->frames() == 0) return {};
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("African Loops");
    dir.createDirectory();
    // ménage : fichiers de plus d'un jour
    for (const auto& old : dir.findChildFiles(juce::File::findFiles, false, "*.wav"))
        if (old.getLastModificationTime() < juce::Time::getCurrentTime() - juce::RelativeTime::days(1)) old.deleteFile();
    juce::String part = trackIndex >= 0 ? "LOOP" : "Mix";
    juce::String bpmText = std::abs(bpm - std::round(bpm)) < 0.01 ? juce::String((int)std::lround(bpm)) : juce::String(bpm, 2);
    auto name = juce::File::createLegalFileName(c->file.getFileNameWithoutExtension() + " " + part + " " + bpmText + " BPM.wav");
    auto f = dir.getChildFile(name);
    const int beats = (int)std::lround(a->seconds() * bpm / 60.0);
    auto bytes = encodeWAV(*a, bpm, beats);
    if (!f.replaceWithData(bytes.data(), bytes.size())) return {};
    return f;
}

// ------------------------------------------------------------------ état

juce::ValueTree AfricanLoopsProcessor::fullState() {
    auto state = params.copyState();
    if (auto c = current()) state.setProperty("loop", c->file.getFullPathName(), nullptr);
    // la loop de chaque tranche, et la tranche choisie
    for (int i = 0; i < kNumTracks; ++i) {
        auto c = currentOf(i);
        state.setProperty("loop" + juce::String(i + 1), c ? c->file.getFullPathName() : juce::String(), nullptr);
    }
    state.setProperty("track", target.load(), nullptr);
    {
        // la liste des loops du projet (pour relire l'automation « Loop »)
        juce::ValueTree t("LOOPTABLE");
        std::lock_guard<std::mutex> lk(tableMu);
        for (const auto& p : loopTable) t.appendChild(juce::ValueTree("L").setProperty("p", p, nullptr), nullptr);
        state.removeChild(state.getChildWithName("LOOPTABLE"), nullptr);
        state.appendChild(t, nullptr);
    }
    state.setProperty("folder", libraryFolder().getFullPathName(), nullptr);
    return state;
}

void AfricanLoopsProcessor::applyState(const juce::ValueTree& state) {
    stateApplied.store(true);
    {
        std::lock_guard<std::mutex> lk(tableMu);
        if (auto t = state.getChildWithName("LOOPTABLE"); t.isValid()) {
            loopTable.clear();
            for (const auto& l : t) loopTable.add(l.getProperty("p").toString());
        }
    }
    {
        auto copy = state.createCopy();
        copy.removeChild(copy.getChildWithName("LOOPTABLE"), nullptr);
        restoring = true;  // la loop enregistrée avec le projet décide (pas l'ancienne valeur d'automation)
        params.replaceState(copy);
        restoring = false;
        lastChosen = state.getProperty("loop").toString();
    }
    openFolder(juce::File(state.getProperty("folder").toString()));
    if (state.hasProperty("loop1")) {  // une loop par tranche
        target.store(juce::jlimit(0, kNumTracks - 1, (int)state.getProperty("track", 0)));
        for (int i = 0; i < kNumTracks; ++i) {
            juce::String path = state.getProperty("loop" + juce::String(i + 1)).toString();
            // « loop » (la loop de la tranche choisie) a le dernier mot : un hôte ou un ancien outil peut ne
            // changer que celle-là
            if (i == target.load() && state.hasProperty("loop") && state.getProperty("loop").toString() != path)
                path = state.getProperty("loop").toString();
            juce::File f(path);
            auto c = currentOf(i);
            if (loopExists(f)) {
                if (!c || c->file != f) loadLoopAsync(f, i);  // en lecture : entre sur le temps
            } else if (c) {
                clearTrack(i);
            }
        }
        return;
    }
    // ancien projet / setup : une seule loop, sur la première tranche
    juce::File loop(state.getProperty("loop").toString());
    auto c = current();
    if (loopExists(loop) && (!c || c->file != loop)) loadLoopAsync(loop);  // en lecture : entre à la mesure suivante
}

void AfricanLoopsProcessor::getStateInformation(juce::MemoryBlock& dest) {
    if (auto xml = fullState().createXml()) copyXmlToBinary(*xml, dest);
    saveLastSession();
}

void AfricanLoopsProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (!xml || !xml->hasTagName(params.state.getType())) return;
    applyState(juce::ValueTree::fromXml(*xml));
}

// ------------------------------------------------------------------ setups

juce::File AfricanLoopsProcessor::setupsFolder() {
    return africanloops::appFolder().getChildFile("Setups");
}

namespace {
juce::File setupFile(const juce::String& name) {
    return AfricanLoopsProcessor::setupsFolder().getChildFile(juce::File::createLegalFileName(name.trim()) + ".alsetup");
}
}  // namespace

bool AfricanLoopsProcessor::saveSetup(const juce::String& name) {
    if (name.trim().isEmpty()) return false;
    auto state = fullState();
    state.setProperty("setupName", name.trim(), nullptr);
    state.setProperty("setupBpm", displayedBPM(), nullptr);
    setupsFolder().createDirectory();
    auto xml = state.createXml();
    return xml && xml->writeTo(setupFile(name));
}

bool AfricanLoopsProcessor::loadSetup(const juce::String& name) {
    auto xml = juce::XmlDocument::parse(setupFile(name));
    if (!xml || !xml->hasTagName(params.state.getType())) return false;
    applyState(juce::ValueTree::fromXml(*xml));
    return true;
}

bool AfricanLoopsProcessor::renameSetup(const juce::String& from, const juce::String& to) {
    auto src = setupFile(from), dst = setupFile(to);
    if (!src.existsAsFile() || to.trim().isEmpty() || dst.existsAsFile()) return false;
    auto xml = juce::XmlDocument::parse(src);
    if (!xml) return false;
    xml->setAttribute("setupName", to.trim());
    return xml->writeTo(dst) && src.deleteFile();
}

bool AfricanLoopsProcessor::deleteSetup(const juce::String& name) { return setupFile(name).moveToTrash() || setupFile(name).deleteFile(); }

juce::Array<AfricanLoopsProcessor::SetupInfo> AfricanLoopsProcessor::setups() const {
    juce::Array<SetupInfo> out;
    for (const auto& f : setupsFolder().findChildFiles(juce::File::findFiles, false, "*.alsetup")) {
        auto xml = juce::XmlDocument::parse(f);
        if (!xml) continue;
        SetupInfo si;
        si.name = xml->getStringAttribute("setupName", f.getFileNameWithoutExtension());
        si.loop = juce::File(xml->getStringAttribute("loop")).getFileNameWithoutExtension();
        si.bpm = xml->getDoubleAttribute("setupBpm");
        si.saved = f.getLastModificationTime();
        out.add(si);
    }
    std::sort(out.begin(), out.end(), [](const SetupInfo& a, const SetupInfo& b) { return a.saved > b.saved; });
    return out;
}

juce::AudioProcessorEditor* AfricanLoopsProcessor::createEditor() {
    useLastSessionIfNew();
    useLastFolderIfNone();
    return new AfricanLoopsEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AfricanLoopsProcessor(); }

// ====================================================================== SET LIVE

void AfricanLoopsProcessor::requestLiveSlot(int row, int pad) {
    // la loop de la case : jouée et notée dans l'automation « Loop » (la même que pour la bibliothèque)
    if (row < 0 || row >= (int)live.rows.size() || pad < 0 || pad >= LiveSet::kPads) return;
    const juce::File f(live.rows[(size_t)row].pads[(size_t)pad]);
    if (!loopExists(f)) return;
    launchedSlot = row * LiveSet::kPads + pad + 1;
    launchLoopOnTrack(f, true);
}

void AfricanLoopsProcessor::launchLoopOnTrack(const juce::File& f, bool viaAutomation) {
    // SET LIVE : une case qui joue déjà → elle s'arrête ; sinon elle part avec les autres, sur une tranche libre
    if (const int t = trackOf(f); t >= 0 && isPlaying()) {
        clearTrack(t);
        return;
    }
    if (trackOf(f) < 0) {
        int t = firstFreeTrack();
        if (t < 0) t = target.load();  // toutes les tranches prises : la tranche choisie
        target.store(t);
        if (viaAutomation) chooseLoop(f);
        else loadLoopAsync(f, t);
    }
    if (!isPlaying() && !isHostSynced()) setPlaying(true);  // dans Ableton, c'est son Play qui décide
}

void AfricanLoopsProcessor::parameterChanged(const juce::String& id, float v) {
    if (id == ids::loopChoice) {
        if (restoring) return;
        if (isNonRealtime()) {
            // export d'Ableton / Logic (plus rapide que le temps réel) : la loop est préparée tout de suite,
            // ici, pour tomber exactement à sa place dans le fichier exporté
            const int n = juce::roundToInt(v);
            juce::String path;
            {
                std::lock_guard<std::mutex> lk(tableMu);
                path = n > 0 ? loopTable[n - 1] : juce::String();
            }
            const juce::File f(path);
            auto c = current();
            if (path.isNotEmpty() && loopExists(f) && !(c && c->file == f)) {
                lastChosen = path;
                loading.store(true);
                const int t = target.load();
                loadLoopNow(f, ++trackTicket[(size_t)t], t);
            }
            return;
        }
        // l'automation d'Ableton / Logic change de loop (souvent sur le fil audio) : chargée par l'interface
        const int n = juce::roundToInt(v);
        if (n > 0) {
            loopToLoad.store(n);
            triggerAsyncUpdate();
        }
        return;
    }
    if (id != ids::liveSlot) return;
    const int slot = juce::roundToInt(v);
    if (slot <= 0) return;
    slotToLaunch.store(slot);
    triggerAsyncUpdate();  // l'automation d'Ableton arrive sur le fil audio : on lance depuis l'interface
}

void AfricanLoopsProcessor::handleAsyncUpdate() {
    const int slot = slotToLaunch.exchange(0);
    if (slot > 0) launchLiveSlot(slot);
    if (const int n = loopToLoad.exchange(0); n > 0) {
        juce::String path;
        {
            std::lock_guard<std::mutex> lk(tableMu);
            path = loopTable[n - 1];
        }
        const juce::File f(path);
        if (path.isEmpty() || !loopExists(f) || path == lastChosen) return;  // déjà demandée : rien à faire
        lastChosen = path;
        auto c = current();
        if (!(c && c->file == f)) loadLoopAsync(f);
    }
}

void AfricanLoopsProcessor::chooseLoop(const juce::File& f) {
    if (!loopExists(f)) return;
    const auto path = f.getFullPathName();
    int n;
    {
        std::lock_guard<std::mutex> lk(tableMu);
        n = loopTable.indexOf(path) + 1;
        if (n == 0 && loopTable.size() < kMaxProjectLoops) {
            loopTable.add(path);
            n = loopTable.size();
        }
    }
    lastChosen = path;
    loadLoopAsync(f);
    if (n <= 0) return;
    // geste complet : Ableton / Logic l'enregistrent pendant l'enregistrement (Automation Arm / Latch)
    auto* prm = params.getParameter(ids::loopChoice);
    prm->beginChangeGesture();
    prm->setValueNotifyingHost(prm->convertTo0to1((float)n));
    prm->endChangeGesture();
    cancelPendingUpdate();
    loopToLoad.store(0);
}

juce::StringArray AfricanLoopsProcessor::projectLoops() const {
    std::lock_guard<std::mutex> lk(tableMu);
    return loopTable;
}

void AfricanLoopsProcessor::launchLiveSlot(int slot) {
    const int row = (slot - 1) / LiveSet::kPads, pad = (slot - 1) % LiveSet::kPads;
    if (row < 0 || row >= (int)live.rows.size()) return;
    const juce::File f(live.rows[(size_t)row].pads[(size_t)pad]);
    if (!loopExists(f)) return;
    launchedSlot = slot;
    launchLoopOnTrack(f, false);
}

// ====================================================================== REC

juce::File AfricanLoopsProcessor::recordingsFolder() {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("African Loops").getChildFile("Enregistrements");
}

juce::File AfricanLoopsProcessor::lastRecording() const {
    std::lock_guard<std::mutex> lk(recMu);
    return recLast;
}

void AfricanLoopsProcessor::startRecording() {
    if (recArmed.load()) return;
    auto dir = recordingsFolder();
    dir.createDirectory();
    const auto bpmTxt = juce::String((int)std::lround(displayedBPM()));
    auto f = dir.getNonexistentChildFile("Enregistrement " + juce::Time::getCurrentTime().formatted("%Y-%m-%d %Hh%M") + " - " + bpmTxt + " BPM",
                                         ".wav", false);
    std::unique_ptr<juce::FileOutputStream> out(f.createOutputStream());
    if (!out) return;
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(out.get(), rate > 0 ? rate : 44100.0, 2, 24, {}, 0));
    if (!w) return;
    out.release();  // le writer possède maintenant le flux
    recThread.startThread();
    auto tw = std::make_unique<juce::AudioFormatWriter::ThreadedWriter>(w.release(), recThread, 65536);
    {
        const juce::ScopedLock sl(recLock);
        recWriter = std::move(tw);
        recActive.store(recWriter.get());
    }
    {
        std::lock_guard<std::mutex> lk(recMu);
        recFile = f;
    }
    recArmed.store(true);
}

void AfricanLoopsProcessor::stopRecording() {
    if (!recArmed.exchange(false)) return;
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> done;
    {
        const juce::ScopedLock sl(recLock);
        recActive.store(nullptr);
        done = std::move(recWriter);
    }
    done.reset();  // écrit la fin du fichier et le ferme
    std::lock_guard<std::mutex> lk(recMu);
    if (recFile.getSize() > 100) recLast = recFile;
    else recFile.deleteFile();  // rien joué : pas de fichier vide
}

// ====================================================================== décompte aux baguettes

static juce::File countInFile() {
    return africanloops::appFolder().getChildFile("decompte.txt");
}

bool AfricanLoopsProcessor::countInTrimSaved() { return countInFile().loadFileAsString().trim() != "0"; }

void AfricanLoopsProcessor::setCountInTrim(bool on) {
    if (on == africanloops::trimCountIn()) return;
    countInFile().getParentDirectory().createDirectory();
    countInFile().replaceWithText(on ? "1" : "0");
    africanloops::setTrimCountIn(on);
    {
        std::lock_guard<std::mutex> lk(cacheMu);  // loops préparées avec l'ancien réglage
        cache.clear();
        cacheBytes = 0;
    }
    if (auto c = current()) loadLoopAsync(c->file);
    const auto dir = libraryFolder();
    if (dir.isDirectory()) scanFolderAsync(dir, true);  // nouvelle analyse (l'index note le réglage)
}
