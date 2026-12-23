#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace spacepad
{
using APF = juce::AudioParameterFloat;
using APB = juce::AudioParameterBool;

const juce::StringArray& SpacepadProcessor::crowdFxNames()
{
    static const juce::StringArray n { "chorus", "delay", "dtime", "dfb", "reverb", "width", "dist", "move", "lowcut", "attack", "fade" };
    return n;
}

// réglages enregistrés dans chaque chant de la setlist
static const juce::StringArray& songParamList()
{
    static const juce::StringArray l = []
    {
        juce::StringArray a { "shimmer", "warm", "air", "reverb", "motion", "width", "sub", "lowcut", "attack", "xfade", "chorus", "delay", "dtime", "tempo",
                              "padvol", "crowdvol", "crowdvol2", "blend", "mix", "loop", "freeze", "swell", "crowdlink", "crowdfollow" };
        for (int s = 0; s < 2; ++s) for (auto& n : SpacepadProcessor::crowdFxNames()) a.add (SpacepadProcessor::crowdParam (s, n.toRawUTF8()));
        return a;
    }();
    return l;
}

juce::AudioProcessorValueTreeState::ParameterLayout SpacepadProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100)) + " %"; });
    auto secs = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " s"; });
    auto add = [&] (const char* id, const char* name, float def) { l.add (std::make_unique<APF> (juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (0, 1), def, pct)); };
    add ("shimmer", "Shimmer", 0.45f);
    add ("warm", "Warm", 0.30f);
    add ("air", "Air", 0.25f);
    add ("reverb", "Reverb", 0.55f);
    add ("motion", "Motion", 0.15f);
    add ("width", "Width", 0.60f);
    add ("sub", "Sub", 0.0f);
    add ("lowcut", "Low cut", 0.15f);
    add ("padvol", "Volume Pad", 0.80f);
    add ("crowdvol", "Volume Crowd 1", 0.80f);
    add ("crowdvol2", "Volume Crowd 2", 0.80f);
    add ("blend", "Melange A/B", 0.5f);
    add ("mix", "Dosage Pad/Crowd", 0.5f);
    l.add (std::make_unique<APF> (juce::ParameterID { "attack", 1 }, "Attack", juce::NormalisableRange<float> (0.05f, 8.0f, 0.0f, 0.5f), 1.0f, secs));
    l.add (std::make_unique<APF> (juce::ParameterID { "xfade", 1 }, "Fondu", juce::NormalisableRange<float> (0.1f, 10.0f, 0.0f, 0.5f), 4.0f, secs));
    l.add (std::make_unique<APB> (juce::ParameterID { "loop", 1 }, "Loop", true));
    l.add (std::make_unique<APB> (juce::ParameterID { "freeze", 1 }, "Freeze", false));
    l.add (std::make_unique<APB> (juce::ParameterID { "swell", 1 }, "Swell", false));
    l.add (std::make_unique<APB> (juce::ParameterID { "crowdlink", 1 }, "Crowd lie au pad", false));
    l.add (std::make_unique<APB> (juce::ParameterID { "crowdfollow", 1 }, "Crowd suit la tonalite", true));
    // actions enregistrables par le logiciel de musique (automation)
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "a_key", 1 }, "Tonalite", juce::StringArray { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }, 4));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "a_mode", 1 }, "Majeur / mineur", juce::StringArray { "Majeur", "Mineur" }, 1));
    l.add (std::make_unique<APB> (juce::ParameterID { "a_play", 1 }, "Pad joue", false));
    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "a_song", 1 }, "Chant de la setlist", 0, 200, 0));
    for (int s = 0; s < 2; ++s)
    {
        const auto pre = "Crowd " + juce::String (s + 1);
        l.add (std::make_unique<APB> (juce::ParameterID { "a_c" + juce::String (s + 1), 1 }, pre + " joue", false));
        l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "a_c" + juce::String (s + 1) + "snd", 1 }, pre + " son", 0, 999, 0));
    }
    // volume général (Master), en dB : -60 dB = muet, +6 dB au plus
    l.add (std::make_unique<APF> (juce::ParameterID { "master", 1 }, "Master", juce::NormalisableRange<float> (-60.0f, 6.0f, 0.1f, 2.2f), 0.0f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                  { return v <= -59.9f ? juce::String::fromUTF8 ("\xe2\x88\x92\xe2\x88\x9e") : (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB"; })));
    // chorus et delay du pad, tempo du delay
    add ("chorus", "Chorus", 0.0f);
    add ("delay", "Delay", 0.0f);
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "dtime", 1 }, "Temps du delay", delayDivisionNames(), 1));
    l.add (std::make_unique<APF> (juce::ParameterID { "tempo", 1 }, "Tempo", juce::NormalisableRange<float> (40.0f, 200.0f, 1.0f), 72.0f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " bpm"; })));
    // effets de chaque crowd
    for (int s = 0; s < 2; ++s)
    {
        const auto pre = "Crowd " + juce::String (s + 1) + " ";
        auto addC = [&] (const char* id, const char* name, float def)
        { l.add (std::make_unique<APF> (juce::ParameterID { crowdParam (s, id), 1 }, pre + name, juce::NormalisableRange<float> (0, 1), def, pct)); };
        addC ("chorus", "Chorus", 0.0f);
        addC ("delay", "Delay", 0.0f);
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { crowdParam (s, "dtime"), 1 }, pre + "Temps du delay", delayDivisionNames(), 1));
        addC ("dfb", "Repetitions", 0.35f);
        addC ("reverb", "Reverb", 0.3f);
        addC ("width", "Width", 0.5f);
        addC ("dist", "Distance", 0.0f);
        addC ("move", "Mouvement", 0.0f);
        addC ("lowcut", "Low cut", 0.1f);
        l.add (std::make_unique<APF> (juce::ParameterID { crowdParam (s, "attack"), 1 }, pre + "Attack", juce::NormalisableRange<float> (0.02f, 8.0f, 0.0f, 0.5f), 0.3f, secs));
        l.add (std::make_unique<APF> (juce::ParameterID { crowdParam (s, "fade"), 1 }, pre + "Fondu", juce::NormalisableRange<float> (0.1f, 10.0f, 0.0f, 0.5f), 1.0f, secs));
    }
    return l;
}

SpacepadProcessor::SpacepadProcessor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Sortie", juce::AudioChannelSet::stereo(), true)
                                             .withOutput ("Crowds", juce::AudioChannelSet::stereo(), false)),
      juce::Thread ("Spacepad commandes"),
      params (*this, nullptr, "SPACEPAD", createLayout())
{
    for (auto& m : midiMap) m = -1;
    {
        auto g = [this] (const juce::String& id) { auto* a = params.getRawParameterValue (id); jassert (a != nullptr); return a; };
        raw.padvol = g ("padvol"); raw.crowdvol = g ("crowdvol"); raw.crowdvol2 = g ("crowdvol2"); raw.mix = g ("mix"); raw.master = g ("master");
        raw.blend = g ("blend"); raw.loop = g ("loop"); raw.tempo = g ("tempo");
        raw.shimmer = g ("shimmer"); raw.warm = g ("warm"); raw.air = g ("air"); raw.reverb = g ("reverb"); raw.motion = g ("motion");
        raw.width = g ("width"); raw.sub = g ("sub"); raw.lowcut = g ("lowcut"); raw.freeze = g ("freeze"); raw.swell = g ("swell");
        raw.chorus = g ("chorus"); raw.delay = g ("delay"); raw.dtime = g ("dtime");
        for (int s = 0; s < 2; ++s)
        {
            auto& r = raw.c[s];
            r.chorus = g (crowdParam (s, "chorus")); r.delay = g (crowdParam (s, "delay")); r.dtime = g (crowdParam (s, "dtime"));
            r.dfb = g (crowdParam (s, "dfb")); r.reverb = g (crowdParam (s, "reverb")); r.width = g (crowdParam (s, "width"));
            r.dist = g (crowdParam (s, "dist")); r.move = g (crowdParam (s, "move")); r.lowcut = g (crowdParam (s, "lowcut"));
        }
       #if ! SPACEPAD_TESTS
        // effets retirés du panneau : coupés pour de bon, jamais actifs en cachette (même depuis un ancien réglage)
        static std::atomic<float> off { 0.0f };
        raw.motion = raw.chorus = raw.delay = &off;      // Sub oct. reste (bouton en bas)
        static std::atomic<float> on { 1.0f };
        raw.loop = &on;                               // le pad joue toujours en boucle
        for (auto& r : raw.c) r.chorus = r.delay = r.move = &off;
       #endif
    }
    prefs.load();
   #if ! SPACEPAD_TESTS
    refreshLicence();
   #endif
    ccLast.fill (0);
    autoSelectLibraries();
    refreshMidiSettings();
    startThread (juce::Thread::Priority::normal);
}

SpacepadProcessor::~SpacepadProcessor()
{
    stopThread (5000);
    cancelPendingUpdate();
    sampleLoader.shutdown();   // avant tout le reste : aucun son ne doit arriver dans un plugin en train de se fermer
    prefs.saveIfDirty();
}

bool SpacepadProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    // sortie séparée « Crowds » (facultative) : désactivée ou stéréo
    if (layouts.outputBuses.size() > 1)
    {
        const auto& aux = layouts.outputBuses[1];
        if (! aux.isDisabled() && aux != juce::AudioChannelSet::stereo()) return false;
    }
    return layouts.getMainInputChannelSet().isDisabled() || layouts.getMainInputChannelSet() == out;
}

void SpacepadProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    if (! (sampleRate > 0)) sampleRate = 48000;   // valeur absurde donnée par le logiciel de musique : on reste sûr
    maxBlock = juce::jlimit (64, 8192, samplesPerBlock);
    for (auto* b : { &mainBuf, &subBuf, &shimBuf, &bBuf, &bSub, &bShim, &crowdBuf, &crowdBuf2 }) b->setSize (2, maxBlock);
    pad.prepare (sampleRate);
    padB.prepare (sampleRate);
    crowd[0].prepare (sampleRate);
    crowd[1].prepare (sampleRate);
    fx.prepare (sampleRate, maxBlock);
    crowdFx[0].prepare (sampleRate, maxBlock);
    crowdFx[1].prepare (sampleRate, maxBlock);
}

// première librairie de pads majeurs et de pads mineurs, si rien n'est encore choisi
void SpacepadProcessor::autoSelectLibraries()
{
    const juce::ScopedLock sl (stateLock);
    for (int mode = 0; mode < 2; ++mode)
    {
        if (padLibsB[mode].isNotEmpty() && store.find (padLibsB[mode]) == nullptr) padLibsB[mode] = {};
        if (padLibs[mode].isNotEmpty() && store.find (padLibs[mode]) != nullptr) continue;
        padLibs[mode] = {};
        for (auto& l : store.snapshot())
            if (l.type == LibType::Pad && l.countMode (mode) > 0) { padLibs[mode] = l.id; break; }
    }
}

void SpacepadProcessor::refreshMidiSettings()
{
    const auto u = uiSettings();
    keyMode = u.midiKeyMode;
    zoneLow = u.zoneLow;
    for (int i = 0; i < actCount; ++i) midiMap[(size_t) i] = u.midiMap[(size_t) i];
    lastSettingsVersion = settingsVersion();
}

void SpacepadProcessor::copyScope (float* dest, int n) const
{
    n = juce::jmin (n, scopeSize);
    const int end = scopePos.load();
    for (int i = 0; i < n; ++i) dest[i] = scope[(size_t) ((end - n + i + scopeSize * 2) % scopeSize)];
}

FxParams SpacepadProcessor::readFx() const
{
    FxParams f;
    f.shimmer = rv (raw.shimmer); f.warm = rv (raw.warm); f.air = rv (raw.air); f.reverb = rv (raw.reverb);
    f.motion = rv (raw.motion); f.width = rv (raw.width); f.sub = rv (raw.sub); f.lowCut = rv (raw.lowcut);
    f.freeze = rv (raw.freeze) > 0.5f; f.swell = rv (raw.swell) > 0.5f;
    f.chorus = rv (raw.chorus); f.delay = rv (raw.delay); f.delaySeconds = delaySeconds ((int) rv (raw.dtime));
    return f;
}

double SpacepadProcessor::tempoBpm() const
{
    const double h = hostBpm.load();
    return h > 0 ? juce::jlimit (30.0, 300.0, h) : (double) rv (raw.tempo);
}

float SpacepadProcessor::delaySeconds (int division) const { return (float) (60.0 / tempoBpm()) * delayDivision (division); }

CrowdFxParams SpacepadProcessor::readCrowdFx (int s) const
{
    CrowdFxParams c;
    const auto& r = raw.c[s & 1];
    c.chorus = rv (r.chorus); c.delay = rv (r.delay);
    c.delaySeconds = delaySeconds ((int) rv (r.dtime)); c.feedback = rv (r.dfb) * 0.85f;
    c.reverb = rv (r.reverb); c.width = rv (r.width); c.distance = rv (r.dist);
    c.movement = rv (r.move); c.lowCut = rv (r.lowcut);
    return c;
}

void SpacepadProcessor::tapTempoAt (double ms)
{
    if (taps > 0 && ms - tapTimes[(taps - 1) % 8] > 2000.0) taps = 0;      // plus de 2 s : on recommence
    tapTimes[taps % 8] = ms;
    ++taps;
    const int n = juce::jmin (taps, 5);
    if (n < 2) return;
    const double span = tapTimes[(taps - 1) % 8] - tapTimes[(taps - n) % 8];
    const double bpm = 60000.0 / (span / (n - 1));
    setParam ("tempo", (float) juce::jlimit (40.0, 200.0, std::round (bpm)));
}

juce::String SpacepadProcessor::crowdSoundKey (int slot) const
{
    slot &= 1;
    const auto lib = store.find (crowdLibraryId (slot));
    if (lib == nullptr) return {};
    auto* snd = lib->sound (crowdIdx[slot].load());
    return snd != nullptr ? CrowdPrefs::keyFor (lib->id, snd->path) : juce::String();
}

CrowdPrefs::Fx SpacepadProcessor::crowdFxSnapshot (int s) const
{
    CrowdPrefs::Fx m;
    for (auto& n : crowdFxNames())
        if (auto* prm = params.getParameter (crowdParam (s, n.toRawUTF8()))) m[n] = prm->convertFrom0to1 (prm->getValue());
    return m;
}

void SpacepadProcessor::applyCrowdFx (int s, const CrowdPrefs::Fx& m)
{
    for (auto& kv : m) if (crowdFxNames().contains (kv.first)) setParam (crowdParam (s, kv.first.toRawUTF8()), kv.second);
}

// un nouveau son arrive dans ce crowd : il reprend les effets réglés pour lui la dernière fois
void SpacepadProcessor::newCrowdSound (int s)
{
    const auto key = crowdSoundKey (s);
    const juce::ScopedLock sl (fxLock);
    if (key.isNotEmpty())
    {
        prefs.markPlayed (key);
        if (prefs.hasFx (key)) applyCrowdFx (s, prefs.fx (key));
    }
    lastFx[s] = crowdFxSnapshot (s);
}

void SpacepadProcessor::clearCrowdSoundFx (int s)
{
    const auto key = crowdSoundKey (s);
    if (key.isNotEmpty()) prefs.clearFx (key);
}

// un bouton d'effet crowd a été tourné : on le mémorise pour le son qui joue dans ce crowd
void SpacepadProcessor::trackCrowdFx()
{
    const juce::ScopedLock sl (fxLock);
    for (int s = 0; s < 2; ++s)
    {
        if (crowdIdx[s].load() < 0) continue;
        const auto now = crowdFxSnapshot (s);
        bool same = now.size() == lastFx[s].size();
        if (same) for (auto& kv : now) { auto it = lastFx[s].find (kv.first); if (it == lastFx[s].end() || std::abs (it->second - kv.second) > 1e-4f) { same = false; break; } }
        if (same) continue;
        lastFx[s] = now;
        const auto key = crowdSoundKey (s);
        if (key.isNotEmpty()) prefs.setFx (key, now);
    }
}

bool SpacepadProcessor::loopOn() const { return rv (raw.loop) > 0.5f; }

void SpacepadProcessor::setParam (const char* id, float v)
{
    if (auto* prm = params.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

// ---------------------------------------------------------------------------------------------
// Son
// ---------------------------------------------------------------------------------------------
void SpacepadProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    // appelé avant la préparation (certains logiciels de musique le font au chargement) : silence, jamais de plantage
    if (mainBuf.getNumSamples() < maxBlock || buffer.getNumChannels() == 0) { buffer.clear(); midi.clear(); return; }
    {
        double bpm = 0;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                if (auto b = pos->getBpm()) bpm = *b;
                if (! testHost.load())
                {
                    hostPlaying = pos->getIsPlaying();
                    hostRecording = pos->getIsRecording();
                    if (auto q = pos->getPpqPosition()) hostPpq = *q;
                    if (auto ts = pos->getTimeSignature()) if (ts->denominator > 0) hostBeatsPerBar = ts->numerator * 4.0 / ts->denominator;
                }
            }
        hostBpm = bpm;
    }
    // MIDI : pédales et boutons assignés, puis notes qui choisissent la tonalité (selon le réglage)
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        int code = -1;
        if (msg.isController()) code = 1000 + msg.getControllerNumber();
        else if (msg.isNoteOn()) code = 2000 + msg.getNoteNumber();
        else if (msg.isProgramChange()) { midiProgram = msg.getProgramChangeNumber(); midiSeen = true; continue; }
        else continue;
        midiSeen = true;
        if (msg.isNoteOn() && learnZoneFlag.load()) { learnedZone = msg.getNoteNumber(); learnZoneFlag = false; continue; }
        if (learnAction.load() >= 0) { learnedCode = code; continue; }
        int action = -1;
        for (int a = 0; a < actCount; ++a) if (midiMap[(size_t) a].load() == code) { action = a; break; }
        if (action >= 0)
        {
            if (action >= actPadVolume)
            {
                const float v = msg.isController() ? msg.getControllerValue() / 127.0f : 1.0f;
                contValue[(size_t) (action - actPadVolume)] = v;
                contFlags.fetch_or (1u << (action - actPadVolume));
            }
            else if (msg.isController())
            {
                const int cc = msg.getControllerNumber(), v = msg.getControllerValue();
                if (v >= 64 && ccLast[(size_t) cc] < 64) pendingActions.fetch_or (1u << action);   // pédale enfoncée
            }
            else
                pendingActions.fetch_or (1u << action);
        }
        if (msg.isController()) { ccLast[(size_t) msg.getControllerNumber()] = msg.getControllerValue(); continue; }
        if (action >= 0) continue;                       // une note assignée à une action ne change pas la tonalité
        const int note = msg.getNoteNumber(), km = keyMode.load(), z = zoneLow.load();
        if (km == 2 || (km == 0 && note >= z && note < z + 12)) midiKey = note % 12;
    }
    midi.clear();

    const bool loop = loopOn();
    if (loop != lastLoop.load()) { pad.setLoop (loop); padB.setLoop (loop); crowd[0].setLoop (loop); crowd[1].setLoop (loop); lastLoop = loop; }

    const int total = buffer.getNumSamples();
    auto mainOut = getBusBuffer (buffer, false, 0);
    const bool auxOn = getBusCount (false) > 1 && getBus (false, 1) != nullptr && getBus (false, 1)->isEnabled() && getBus (false, 1)->getNumberOfChannels() >= 2;
    juce::AudioBuffer<float> auxOut;
    if (auxOn) auxOut = getBusBuffer (buffer, false, 1);
    const auto fxp = readFx();
    const float padVol = rv (raw.padvol), cv1 = rv (raw.crowdvol), cv2 = rv (raw.crowdvol2);
    const float mix = rv (raw.mix);
    const float masterDb = rv (raw.master);
    const float masterGain = masterDb <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (masterDb);
    const float m0 = lastMaster;
    const float padMix = soloOn.load() ? 0.0f : juce::jmin (1.0f, 2.0f * (1.0f - mix)), crowdMix = juce::jmin (1.0f, 2.0f * mix);
    const CrowdFxParams cfx[2] = { readCrowdFx (0), readCrowdFx (1) };
    float cpk[2] = { 0, 0 };
    // mélange A/B à puissance constante (B absent : A seul)
    const bool hasB = padB.isPlaying();
    const float blend = rv (raw.blend);
    const float gA = hasB ? std::cos (blend * juce::MathConstants<float>::halfPi) * 1.41421356f : 1.0f;
    const float gB = hasB ? std::sin (blend * juce::MathConstants<float>::halfPi) * 1.41421356f : 0.0f;
    float peak = 0, guard = 0;
    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = juce::jmin (maxBlock, total - start);
        for (auto* b : { &mainBuf, &subBuf, &shimBuf, &bBuf, &bSub, &bShim, &crowdBuf, &crowdBuf2 }) b->clear (0, n);
        pad.render (mainBuf, &subBuf, &shimBuf, 0, n);
        padB.render (bBuf, &bSub, &bShim, 0, n);
        // A et B passent ensemble dans les effets
        for (int ch = 0; ch < 2; ++ch)
        {
            mainBuf.applyGainRamp (ch, 0, n, lastGA, juce::jmin (gA, 1.0f));
            subBuf.applyGainRamp (ch, 0, n, lastGA, juce::jmin (gA, 1.0f));
            shimBuf.applyGainRamp (ch, 0, n, lastGA, juce::jmin (gA, 1.0f));
            mainBuf.addFromWithRamp (ch, 0, bBuf.getReadPointer (ch), n, lastGB, juce::jmin (gB, 1.0f));
            subBuf.addFromWithRamp (ch, 0, bSub.getReadPointer (ch), n, lastGB, juce::jmin (gB, 1.0f));
            shimBuf.addFromWithRamp (ch, 0, bShim.getReadPointer (ch), n, lastGB, juce::jmin (gB, 1.0f));
        }
        lastGA = juce::jmin (gA, 1.0f); lastGB = juce::jmin (gB, 1.0f);
        fx.process (mainBuf, subBuf, shimBuf, n, fxp);
        crowd[0].render (crowdBuf, nullptr, nullptr, 0, n);
        crowd[1].render (crowdBuf2, nullptr, nullptr, 0, n);
        crowdFx[0].process (crowdBuf, n, cfx[0]);
        crowdFx[1].process (crowdBuf2, n, cfx[1]);
        cpk[0] = juce::jmax (cpk[0], crowdBuf.getMagnitude (0, n) * cv1 * crowdMix);
        cpk[1] = juce::jmax (cpk[1], crowdBuf2.getMagnitude (0, n) * cv2 * crowdMix);
        for (int ch = 0; ch < 2; ++ch)
        {
            float* d = mainBuf.getWritePointer (ch);
            float* c = crowdBuf.getWritePointer (ch);
            const float* c2 = crowdBuf2.getReadPointer (ch);
            for (int i = 0; i < n; ++i)
            {
                // Master : glisse en douceur d'un bloc à l'autre (pas de craquement quand on le bouge)
                const float mg = m0 + (masterGain - m0) * (float) (start + i + 1) / (float) total;
                float pv = d[i] * padVol * padMix * mg;
                float cr = (c[i] * cv1 + c2[i] * cv2) * crowdMix * mg;
                // limiteur doux : jamais de saturation dure en sortie
                auto limit = [] (float x) { const float a = std::abs (x); return a > 0.8f ? std::copysign (0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f), x) : x; };
                if (auxOn) { d[i] = limit (pv); c[i] = limit (cr); }
                else { d[i] = limit (pv + cr); c[i] = 0; }
                peak = juce::jmax (peak, std::abs (d[i]), std::abs (c[i]));
                guard += d[i] + c[i];
            }
        }
        // filet de sécurité : une valeur invalide (NaN / infini) ne sort jamais ; les effets repartent à zéro
        if (! std::isfinite (guard))
        {
            mainBuf.clear (0, n); crowdBuf.clear (0, n);
            fx.reset(); crowdFx[0].reset(); crowdFx[1].reset();
            guard = 0; peak = 0;
            ++safetyResets;
        }
        // copie pour le visualiseur (tout ce qui sonne)
        {
            int w = scopePos.load();
            const float* l = mainBuf.getReadPointer (0); const float* r = mainBuf.getReadPointer (1);
            const float* cl = crowdBuf.getReadPointer (0); const float* cr = crowdBuf.getReadPointer (1);
            for (int i = 0; i < n; ++i) { scope[(size_t) w] = 0.5f * (l[i] + r[i] + cl[i] + cr[i]); w = (w + 1) % scopeSize; }
            scopePos = w;
        }
        const int outCh = mainOut.getNumChannels();
        if (outCh >= 2)
        {
            mainOut.copyFrom (0, start, mainBuf, 0, 0, n);
            mainOut.copyFrom (1, start, mainBuf, 1, 0, n);
        }
        else if (outCh == 1)
        {
            mainOut.copyFrom (0, start, mainBuf, 0, 0, n);
            mainOut.addFrom (0, start, mainBuf, 1, 0, n);
            mainOut.applyGain (0, start, n, 0.5f);
        }
        if (auxOn)
        {
            auxOut.copyFrom (0, start, crowdBuf, 0, 0, n);
            auxOut.copyFrom (1, start, crowdBuf, 1, 0, n);
        }
    }
    for (int ch = mainOut.getNumChannels() + (auxOn ? 2 : 0); ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, total);
    lastMaster = masterGain;
    // pas encore activé (ni démo) : rien ne sort
    if (licState.load() == (int) Licence::State::Locked) { buffer.clear(); peak = 0; }
    level = juce::jmax (peak, level.load() * 0.85f);
    for (int s = 0; s < 2; ++s) crowdLvl[s] = juce::jmax (cpk[s], crowdLvl[s].load() * 0.85f);
}

// ---------------------------------------------------------------------------------------------
// Pads
// ---------------------------------------------------------------------------------------------
juce::String SpacepadProcessor::padLibraryId() const { return padLibraryId (modeNow.load()); }
juce::String SpacepadProcessor::padLibraryId (int mode) const { const juce::ScopedLock sl (stateLock); return padLibs[mode == 1 ? 1 : 0]; }
juce::String SpacepadProcessor::padLibraryIdB (int mode) const { const juce::ScopedLock sl (stateLock); return padLibsB[mode == 1 ? 1 : 0]; }
bool SpacepadProcessor::missingPadLibrary() const { return store.find (padLibraryId()) == nullptr; }
juce::String SpacepadProcessor::crowdSoundName (int s) const { const juce::ScopedLock sl (stateLock); return crowdName[s & 1]; }
juce::String SpacepadProcessor::crowdLibraryId (int s) const { const juce::ScopedLock sl (stateLock); return crowdLib[s & 1]; }
juce::String SpacepadProcessor::padSoundName() const { const juce::ScopedLock sl (stateLock); return padSoundNow; }
// nom de dossier à afficher : le dossier du son, en sautant les dossiers de rangement (« Major », « Mineur »…)
juce::String SpacepadProcessor::displayFolder (const juce::File& soundFile, const juce::String& libFolder)
{
    static const juce::StringArray generic { "major", "majors", "majeur", "majeurs", "minor", "minors", "mineur", "mineurs", "maj", "min",
                                             "wav", "wavs", "audio", "samples", "sons", "sounds", "keys", "tonalites", "pads" };
    const juce::File root (libFolder);
    auto d = soundFile.getParentDirectory();
    while (generic.contains (d.getFileName().toLowerCase().trim()) && d != root && d.getParentDirectory() != d && d.isAChildOf (root))
        d = d.getParentDirectory();
    if (generic.contains (d.getFileName().toLowerCase().trim()) && root.getFileName().isNotEmpty()) return root.getFileName();
    return d.getFileName();
}

juce::String SpacepadProcessor::padFolderName() const
{
    {
        const juce::ScopedLock sl (stateLock);
        if (padOn.load() && padFolderNow.isNotEmpty()) return padFolderNow;
    }
    // à l'arrêt : le dossier de la librairie choisie
    if (auto lib = store.find (padLibraryId()))
        return lib->folder.isNotEmpty() ? juce::File (lib->folder).getFileName() : lib->name;
    return {};
}

void SpacepadProcessor::startPadKey (int key, int mode, bool fromSilence)
{
    auto lib = store.find (padLibraryId (mode));
    auto libB = store.find (padLibraryIdB (mode));
    const int gen = ++generation;
    const float attack = p ("attack"), xf = p ("xfade");
    const bool loop = loopOn();
    if (lib == nullptr || key < 0)
    {
        // pas de librairie pour ce mode : on ne joue jamais un accord du mauvais mode
        pad.stop (0.6f);
        padB.stop (0.6f);
        return;
    }
    auto play = [&] (const Library& l, PadChannel& ch, bool isA)
    {
        auto slot = l.slotFor (key, mode);
        auto* s = l.sound (slot.sound);
        if (s == nullptr) { ch.stop (0.6f); return; }
        if (isA)
        {
            const juce::ScopedLock sl (stateLock);
            padSoundNow = s->name;
            padFolderNow = displayFolder (juce::File (s->path), l.folder);   // nom du dossier (affiché en haut)
        }
        ++pendingLoads;
        sampleLoader.request (s->path, [this, gen, slot, attack, xf, loop, fromSilence, &ch] (std::shared_ptr<const SampleData> d)
        {
            if (gen == generation.load())
            {
                if (d != nullptr) ch.start (d, slot.semitones, loop, attack, fromSilence ? 0.01f : xf, true);
                else ch.stop (juce::jmax (0.3f, xf));   // fichier illisible (disque débranché…) : jamais l'accord de l'ancienne tonalité
            }
            --pendingLoads;
        }, isA ? 0 : 1);
    };
    play (*lib, pad, true);
    if (libB != nullptr) play (*libB, padB, false);
    else padB.stop (juce::jmax (0.3f, xf));
    retransposeCrowds();
}

void SpacepadProcessor::selectPadLibrary (const juce::String& id, int mode)
{
    mode = mode == 1 ? 1 : 0;
    {
        const juce::ScopedLock sl (stateLock);
        if (padLibs[mode] == id) return;
        padLibs[mode] = id;
    }
    if (padOn && mode == modeNow.load()) startPadKey (keyNow, modeNow, false); // la nouvelle librairie prend le relais en fondu
}

void SpacepadProcessor::selectPadLibraryB (const juce::String& id, int mode)
{
    mode = mode == 1 ? 1 : 0;
    {
        const juce::ScopedLock sl (stateLock);
        if (padLibsB[mode] == id) return;
        padLibsB[mode] = id;
    }
    if (padOn && mode == modeNow.load()) startPadKey (keyNow, modeNow, false);
}

void SpacepadProcessor::pressKey (int key)
{
    AutoScope automation (*this);
    key = ((key % 12) + 12) % 12;
    if (padOn && key == keyNow.load())
    {
        stopPad();
        return;
    }
    const bool fromSilence = ! padOn.load();
    keyNow = key;
    padOn = true;
    startPadKey (key, modeNow, fromSilence);
    if (fromSilence && p ("crowdlink") > 0.5f)
        for (int s = 0; s < 2; ++s) if (crowdIdx[s].load() >= 0 && ! crowd[s].isPlaying()) startCrowdSlot (s, p (crowdParam (s, "attack")), 0.5f);
}

void SpacepadProcessor::setMode (int mode)
{
    AutoScope automation (*this);
    mode = mode == 1 ? 1 : 0;
    if (modeNow.exchange (mode) == mode) return;
    if (padOn) startPadKey (keyNow, mode, false);
    else retransposeCrowds();
}

void SpacepadProcessor::playPad()
{
    AutoScope automation (*this);
    if (padOn) return;
    padOn = true;
    startPadKey (keyNow, modeNow, true);
    if (p ("crowdlink") > 0.5f)
        for (int s = 0; s < 2; ++s) if (crowdIdx[s].load() >= 0 && ! crowd[s].isPlaying()) startCrowdSlot (s, p (crowdParam (s, "attack")), 0.5f);
}

void SpacepadProcessor::stopPad()
{
    AutoScope automation (*this);
    padOn = false;
    ++generation;
    const float t = juce::jmax (0.3f, p ("xfade") * 0.5f);
    pad.stop (t);
    padB.stop (t);
    if (p ("crowdlink") > 0.5f) { crowd[0].stop (t); crowd[1].stop (t); }   // crowd lié : s'arrête avec le pad (sa sélection est gardée)
}

void SpacepadProcessor::fadeOutAll()
{
    AutoScope automation (*this);
    const float t = juce::jlimit (1.0f, 30.0f, uiSettings().fadeSeconds);
    padOn = false;
    ++generation;
    pad.stop (t); padB.stop (t); crowd[0].stop (t); crowd[1].stop (t);
}

void SpacepadProcessor::stopAll()
{
    AutoScope automation (*this);
    stopPad();
    stopCrowd();
}

// ---------------------------------------------------------------------------------------------
// Crowds
// ---------------------------------------------------------------------------------------------
void SpacepadProcessor::startCrowdSlot (int slot, float fadeIn, float xfade)
{
    juce::String libId; int index;
    {
        const juce::ScopedLock sl (stateLock);
        libId = crowdLib[slot];
    }
    index = crowdIdx[slot].load();
    auto lib = store.find (libId);
    if (lib == nullptr || index < 0) return;
    auto* s = lib->sound (index);
    if (s == nullptr) return;
    // suit la tonalité du pad : un crowd enregistré en C joue en Em si le pad est en Em (transposition la plus courte)
    int semis = 0;
    if (p ("crowdfollow") > 0.5f && s->key >= 0)
    {
        const int d = ((keyNow.load() - s->key) % 12 + 12) % 12;
        semis = d > 6 ? d - 12 : d;
    }
    {
        const juce::ScopedLock sl (stateLock);
        crowdName[slot] = s->name; crowdKey[slot] = s->key; crowdMode[slot] = s->mode;
    }
    crowdSemis[slot] = semis;
    const bool loop = loopOn();
    ++pendingLoads;
    sampleLoader.request (s->path, [this, slot, semis, loop, fadeIn, xfade] (std::shared_ptr<const SampleData> d)
    {
        if (d != nullptr) crowd[slot].start (d, semis, loop, fadeIn, xfade);
        --pendingLoads;
    }, 2 + slot);
}

void SpacepadProcessor::retransposeCrowds()
{
    if (p ("crowdfollow") <= 0.5f) return;
    for (int s = 0; s < 2; ++s)
    {
        int k;
        { const juce::ScopedLock sl (stateLock); k = crowdKey[s]; }
        if (k < 0 || crowdIdx[s].load() < 0 || ! crowd[s].isPlaying()) continue;
        const int d = ((keyNow.load() - k) % 12 + 12) % 12;
        if ((d > 6 ? d - 12 : d) != crowdSemis[s].load()) startCrowdSlot (s, 0.05f, juce::jmax (0.3f, p ("xfade")));
    }
}

void SpacepadProcessor::playCrowd (const juce::String& libId, int index, int slot)
{
    AutoScope automation (*this);
    slot &= 1;
    if (crowd[slot].isPlaying() && crowdIdx[slot].load() == index && crowdLibraryId (slot) == libId)
    {
        stopCrowd (slot);
        return;
    }
    if (store.find (libId) == nullptr) return;
    {
        const juce::ScopedLock sl (stateLock);
        crowdLib[slot] = libId;
    }
    crowdIdx[slot] = index;
    newCrowdSound (slot);
    startCrowdSlot (slot, p (crowdParam (slot, "attack")), p (crowdParam (slot, "fade")));
}

void SpacepadProcessor::stopCrowd (int slot)
{
    AutoScope automation (*this);
    slot &= 1;
    crowdIdx[slot] = -1;
    crowd[slot].stop (p (crowdParam (slot, "fade")));
}

void SpacepadProcessor::stopCrowd() { stopCrowd (0); stopCrowd (1); }

// ---------------------------------------------------------------------------------------------
// Setlist
// ---------------------------------------------------------------------------------------------
Song SpacepadProcessor::captureSong (const juce::String& name) const
{
    Song s;
    s.name = name;
    s.key = keyNow.load();
    s.mode = modeNow.load();
    {
        const juce::ScopedLock sl (stateLock);
        for (int m = 0; m < 2; ++m) { s.padA[m] = padLibs[m]; s.padB[m] = padLibsB[m]; s.crowdLib[m] = crowdLib[m]; }
    }
    for (int i = 0; i < 2; ++i) s.crowdIndex[i] = crowdIdx[i].load();
    for (auto& id : songParamList())
        if (auto* prm = params.getParameter (id)) s.params[id] = prm->convertFrom0to1 (prm->getValue());
    return s;
}

void SpacepadProcessor::addSongFromCurrent (const juce::String& name) { AutoScope automation (*this); songs.add (captureSong (name)); }
void SpacepadProcessor::updateSongFromCurrent (int index) { AutoScope automation (*this); songs.update (index, captureSong ({})); }

void SpacepadProcessor::gotoSong (int index)
{
    AutoScope automation (*this);
    auto list = songs.songs();
    if (index < 0 || index >= (int) list.size()) return;
    const auto& s = list[(size_t) index];
    songs.setCurrent (index);
    for (auto& kv : s.params) setParam (kv.first.toRawUTF8(), kv.second);
    const bool playing = padOn.load();
    {
        const juce::ScopedLock sl (stateLock);
        for (int m = 0; m < 2; ++m)
        {
            if (s.padA[m].isNotEmpty() && store.find (s.padA[m]) != nullptr) padLibs[m] = s.padA[m];
            padLibsB[m] = store.find (s.padB[m]) != nullptr ? s.padB[m] : juce::String();
        }
    }
    keyNow = s.key;
    modeNow = s.mode;
    // crowds du chant
    for (int c = 0; c < 2; ++c)
    {
        const bool has = s.crowdIndex[c] >= 0 && store.find (s.crowdLib[c]) != nullptr;
        const bool wasPlaying = crowd[c].isPlaying();
        if (! has) { if (wasPlaying || crowdIdx[c].load() >= 0) stopCrowd (c); continue; }
        { const juce::ScopedLock sl (stateLock); crowdLib[c] = s.crowdLib[c]; }
        crowdIdx[c] = s.crowdIndex[c];
        { const juce::ScopedLock fl (fxLock); lastFx[c] = crowdFxSnapshot (c); }   // les effets du chant priment
        if (wasPlaying || (playing && p ("crowdlink") > 0.5f)) startCrowdSlot (c, p (crowdParam (c, "attack")), juce::jmax (0.3f, p (crowdParam (c, "fade"))));
    }
    if (playing) startPadKey (s.key, s.mode, false);     // le chant suivant arrive en fondu
}

void SpacepadProcessor::nextSong()
{
    const int n = (int) songs.songs().size();
    if (n == 0) return;
    gotoSong (juce::jmin (n - 1, songs.current() + 1));
}

void SpacepadProcessor::prevSong()
{
    if (songs.songs().empty()) return;
    gotoSong (juce::jmax (0, songs.current() - 1));
}

// ---------------------------------------------------------------------------------------------
// Fil de commande
// ---------------------------------------------------------------------------------------------
// ---------------------------------------------------------------------------------------------
// Automation : enregistrer et rejouer les actions dans le logiciel de musique
// ---------------------------------------------------------------------------------------------
void SpacepadProcessor::setAuto (const char* id, float v)
{
    auto* prm = params.getParameter (id);
    if (prm == nullptr) return;
    const float n = prm->convertTo0to1 (v);
    if (std::abs (prm->getValue() - n) < 1e-4f) return;
    // la valeur écrite par le logiciel de musique veut déjà dire la même chose (ex. Play à 0,78 = joue) :
    // on n'y touche pas (Logic / auval vérifient qu'une valeur posée reste telle quelle)
    if (juce::roundToInt (prm->convertFrom0to1 (prm->getValue())) == juce::roundToInt (v)) return;
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();
    if (mm == nullptr || mm->isThisTheMessageThread())
    {
        prm->beginChangeGesture();           // geste : Ableton enregistre le changement pendant l'enregistrement
        prm->setValueNotifyingHost (n);
        prm->endChangeGesture();
        return;
    }
    // action venue du clavier MIDI, d'une pédale ou de la setlist (fil de fond) : la valeur change tout de suite,
    // le geste (sans lequel Ableton n'enregistre pas) est envoyé dans un instant depuis le fil principal
    prm->setValueNotifyingHost (n);
    for (size_t b = 0; b < autoIds.size(); ++b)
        if (prm->getParameterID() == autoIds[b]) gesturePending.fetch_or (1u << b);
    triggerAsyncUpdate();
}

void SpacepadProcessor::handleAsyncUpdate()
{
    // geste complet sur le fil principal pour chaque réglage changé en fond : Ableton l'enregistre (valeur déjà à jour)
    const auto mask = gesturePending.exchange (0);
    auto& all = getParameters();
    for (int i = 0; i < all.size(); ++i)
        if (auto* prm = dynamic_cast<juce::RangedAudioParameter*> (all[i]))
            for (size_t b = 0; b < autoIds.size(); ++b)
                if ((mask & (1u << b)) != 0 && prm->getParameterID() == autoIds[b])
                {
                    prm->beginChangeGesture();
                    prm->setValueNotifyingHost (prm->getValue());
                    prm->endChangeGesture();
                }
}

void SpacepadProcessor::pushAuto()
{

    auto send = [this] (const char* id, int& sent, int now)
    {
        if (now == sent) return false;
        const bool first = sent == -999;
        sent = now;
        setAuto (id, (float) now);
        return ! first;
    };
    // chaque changement fait par Spacepad est aussi gardé dans l'enregistrement du DAW (s'il enregistre)
    if (send ("a_key", sentKey, keyNow.load())) recordEvent (evKey, keyNow.load());
    if (send ("a_mode", sentMode, modeNow.load())) recordEvent (evMode, modeNow.load());
    if (send ("a_play", sentPlay, padOn.load() ? 1 : 0)) recordEvent (evPlay, padOn.load() ? 1 : 0);
    const bool songChanged = send ("a_song", sentSong, songs.current() + 1);
    lastSongParam = sentSong;                      // y compris au premier envoi : ce n'est pas une demande du DAW
    if (songChanged && songs.current() >= 0) recordEvent (evSong, songs.current());
    for (int s = 0; s < 2; ++s)
    {
        const auto id = "a_c" + juce::String (s + 1);
        const int idx = crowdIdx[s].load();
        const bool onChanged = send (id.toRawUTF8(), sentOn[s], idx >= 0 ? 1 : 0);
        const bool sndChanged = idx >= 0 && send ((id + "snd").toRawUTF8(), sentSnd[s], idx + 1);
        if (onChanged || sndChanged) recordEvent (evCrowd, s, idx, crowdLibraryId (s));
    }
}

void SpacepadProcessor::pullAuto()
{

    // chant d'abord (il règle la tonalité, le mode, les pads et les crowds)
    // (le chant réagit au changement de la valeur : rejouer « chant 1 » le rappelle même s'il était déjà le chant en cours)
    const int song = juce::roundToInt (p ("a_song"));
    if (song != lastSongParam)
    {
        lastSongParam = song;
        if (song > 0 && song - 1 < (int) songs.songs().size())
        {
            gotoSong (song - 1);
            pushAuto();      // la tonalité, le mode et les crowds du chant deviennent les valeurs à jour
            return;
        }
    }
    const int m = juce::roundToInt (p ("a_mode"));
    if (m != modeNow.load()) setMode (m);
    const int k = juce::jlimit (0, 11, juce::roundToInt (p ("a_key")));
    if (k != keyNow.load())
    {
        keyNow = k;
        if (padOn) startPadKey (k, modeNow, false);
        else retransposeCrowds();
    }
    const bool play = p ("a_play") > 0.5f;
    if (play && ! padOn.load()) playPad();
    if (! play && padOn.load()) stopPad();
    for (int s = 0; s < 2; ++s)
    {
        const auto id = "a_c" + juce::String (s + 1);
        const bool on = p (id) > 0.5f;
        const int snd = juce::roundToInt (p (id + "snd")) - 1;
        const int idx = crowdIdx[s].load();
        if (on && snd >= 0 && snd != idx) playCrowd (crowdLibraryId (s), snd, s);
        else if (! on && idx >= 0) stopCrowd (s);
    }
}

// Préparer d'avance : d'abord les sons de la tonalité en cours (majeur et mineur, pads A et B) et les crowds choisis,
// puis les autres tonalités si la mémoire le permet. Ainsi Play et les changements de tonalité partent tout de suite.
void SpacepadProcessor::preloadLikelySounds()
{
    juce::String pa[2], pb[2], cl[2];
    { const juce::ScopedLock sl (stateLock); for (int i = 0; i < 2; ++i) { pa[i] = padLibs[i]; pb[i] = padLibsB[i]; cl[i] = crowdLib[i]; } }
    const int key = keyNow.load(), mode = modeNow.load();
    const auto sig = pa[0] + pa[1] + pb[0] + pb[1] + cl[0] + cl[1] + juce::String (key) + juce::String (mode)
                   + juce::String (crowdIdx[0].load()) + juce::String (crowdIdx[1].load()) + juce::String (store.changeCount());
    if (sig == lastPreloadSig) return;
    lastPreloadSig = sig;
    juce::StringArray paths;
    double bytes = 0;
    auto addSound = [&] (const Library& l, int index)
    {
        if (auto* s = l.sound (index))
            if (! paths.contains (s->path))
            {
                const double b = juce::jmax (1.0, s->seconds) * 48000.0 * 2 * sizeof (float);
                if (bytes + b > 900.0 * 1024 * 1024) return;          // on reste raisonnable en mémoire
                bytes += b;
                paths.add (s->path);
            }
    };
    auto padFor = [&] (const juce::String& id, int k, int m) { if (auto lib = store.find (id)) addSound (*lib, lib->slotFor (k, m).sound); };
    for (int m : { mode, 1 - mode }) { padFor (pa[m], key, m); padFor (pb[m], key, m); }
    for (int s = 0; s < 2; ++s) if (auto lib = store.find (cl[s])) if (crowdIdx[s].load() >= 0) addSound (*lib, crowdIdx[s].load());
    for (int d = 1; d <= 6; ++d)                                       // tonalités voisines d'abord
        for (int k : { (key + d) % 12, (key + 12 - d) % 12 }) { padFor (pa[mode], k, mode); padFor (pb[mode], k, mode); }
    for (int k = 0; k < 12; ++k) padFor (pa[1 - mode], k, 1 - mode);
    sampleLoader.preload (paths);
}

// ---------------------------------------------------------------------------------------------
// Enregistrement automatique avec le logiciel de musique
// ---------------------------------------------------------------------------------------------
void SpacepadProcessor::recordEvent (int type, int a, int b, const juce::String& lib)
{
    if (! recActive.load() || replaying.load()) return;
    RecEvent e;
    e.ppq = hostPpq.load(); e.type = type; e.a = a; e.b = b; e.lib = lib;
    const juce::ScopedLock sl (recLock);
    // deux actions du même genre au même instant : on garde la dernière
    takeEvents.erase (std::remove_if (takeEvents.begin(), takeEvents.end(), [&] (const RecEvent& x)
                      { return x.type == type && (type != evCrowd || x.a == a) && std::abs (x.ppq - e.ppq) < 1e-6; }), takeEvents.end());
    takeEvents.push_back (e);
}

void SpacepadProcessor::snapshotEvents (double ppq, std::vector<RecEvent>& out)
{
    // l'état au début de la prise : ainsi la lecture repart toujours du bon son
    out.push_back ({ ppq, evMode, modeNow.load(), 0, {} });
    out.push_back ({ ppq, evKey, keyNow.load(), 0, {} });
    for (int s = 0; s < 2; ++s) out.push_back ({ ppq, evCrowd, s, crowdIdx[s].load(), crowdLibraryId (s) });
    out.push_back ({ ppq, evPlay, padOn.load() ? 1 : 0, 0, {} });
}

void SpacepadProcessor::applyEvent (const RecEvent& e)
{
    replaying = true;
    switch (e.type)
    {
        case evKey:
            if (e.a != keyNow.load())
            {
                keyNow = juce::jlimit (0, 11, e.a);
                if (padOn) startPadKey (keyNow, modeNow, false); else retransposeCrowds();
            }
            break;
        case evMode: setMode (e.a); break;
        case evPlay: if (e.a && ! padOn.load()) playPad(); else if (! e.a && padOn.load()) stopPad(); break;
        case evSong: if (e.a != songs.current()) gotoSong (e.a); break;
        case evCrowd:
            if (e.b < 0) { if (crowdIdx[e.a & 1].load() >= 0) stopCrowd (e.a & 1); }
            else if (e.b != crowdIdx[e.a & 1].load() || e.lib != crowdLibraryId (e.a & 1)) playCrowd (e.lib, e.b, e.a & 1);
            break;
        default: break;
    }
    replaying = false;
}

void SpacepadProcessor::dawFollow()
{
    if (uiSettings().dawRecord == 1) { recActive = replayActive = false; return; }
    const bool playing = hostPlaying.load(), recNow = hostRecording.load() && playing;
    const double ppq = hostPpq.load();
    AutoScope automation (*this);
    // début d'une prise
    if (recNow && ! wasRecording)
    {
        const juce::ScopedLock sl (recLock);
        takeEvents.clear();
        takeStart = ppq;
        snapshotEvents (ppq, takeEvents);
        recActive = true;
    }
    // fin d'une prise : elle remplace ce qui était enregistré au même endroit
    if (! recNow && wasRecording)
    {
        recActive = false;
        const juce::ScopedLock sl (recLock);
        const double takeEnd = juce::jmax (lastPlayPpq, takeStart);
        recEvents.erase (std::remove_if (recEvents.begin(), recEvents.end(), [&] (const RecEvent& x) { return x.ppq >= takeStart - 1e-9 && x.ppq <= takeEnd + 1e-9; }), recEvents.end());
        for (auto& e : takeEvents) recEvents.push_back (e);
        std::stable_sort (recEvents.begin(), recEvents.end(), [] (const RecEvent& x, const RecEvent& y) { return x.ppq < y.ppq; });
        takeEvents.clear();
    }
    wasRecording = recNow;
    // lecture : les actions enregistrées entre la position précédente et la position actuelle sont rejouées
    const bool replay = playing && ! recNow;
    replayActive = replay && recordingCount() > 0;
    if (replay)
    {
        std::vector<RecEvent> todo;
        {
            const juce::ScopedLock sl (recLock);
            const bool jumped = ! wasPlaying || lastPlayPpq < 0 || ppq < lastPlayPpq - 1e-6 || ppq > lastPlayPpq + 64;
            if (jumped)
            {
                // départ ou saut dans le morceau : on se met dans l'état enregistré à cet endroit
                RecEvent last[5]; bool have[5] {}; RecEvent lastCrowd[2]; bool haveCrowd[2] {};
                for (auto& e : recEvents)
                {
                    if (e.ppq > ppq + 1e-9) break;
                    if (e.type == evCrowd) { lastCrowd[e.a & 1] = e; haveCrowd[e.a & 1] = true; }
                    else { last[e.type] = e; have[e.type] = true; }
                }
                for (int t : { (int) evSong, (int) evMode, (int) evKey }) if (have[t]) todo.push_back (last[t]);
                for (int c = 0; c < 2; ++c) if (haveCrowd[c]) todo.push_back (lastCrowd[c]);
                if (have[evPlay]) todo.push_back (last[evPlay]);
            }
            else
                for (auto& e : recEvents) if (e.ppq > lastPlayPpq + 1e-9 && e.ppq <= ppq + 1e-9) todo.push_back (e);
        }
        for (auto& e : todo) applyEvent (e);
    }
    if (playing) lastPlayPpq = ppq; else lastPlayPpq = -1;
    wasPlaying = playing;
}

std::vector<SpacepadProcessor::RecEvent> SpacepadProcessor::recording() const { const juce::ScopedLock sl (recLock); return recEvents; }
int SpacepadProcessor::recordingCount() const { const juce::ScopedLock sl (recLock); return (int) recEvents.size(); }
int SpacepadProcessor::takeCount() const { const juce::ScopedLock sl (recLock); return (int) takeEvents.size(); }

void SpacepadProcessor::clearRecording (bool keepKeysOnly)
{
    const juce::ScopedLock sl (recLock);
    if (keepKeysOnly) recEvents.erase (std::remove_if (recEvents.begin(), recEvents.end(), [] (const RecEvent& e) { return e.type != evKey && e.type != evMode; }), recEvents.end());
    else recEvents.clear();
}

juce::String SpacepadProcessor::describeEvent (const RecEvent& e, const Setlist& sl, const LibraryStore& st)
{
    static const char* n[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    switch (e.type)
    {
        case evKey: return L ("Tonalit\xc3\xa9 ", "Key ", "Tonalidad ") + n[juce::jlimit (0, 11, e.a)];
        case evMode: return e.a == 1 ? L ("Mineur", "Minor", "Menor") : L ("Majeur", "Major", "Mayor");
        case evPlay: return e.a ? L ("Pad joue", "Pad plays", "Pad suena") : L ("Pad arr\xc3\xaat\xc3\xa9", "Pad stopped", "Pad detenido");
        case evSong:
        {
            auto list = sl.songs();
            return L ("Chant ", "Song ", "Canci\xc3\xb3n ") + juce::String (e.a + 1) + (e.a >= 0 && e.a < (int) list.size() ? juce::String::fromUTF8 (" \xc2\xab ") + list[(size_t) e.a].name + juce::String::fromUTF8 (" \xc2\xbb") : juce::String());
        }
        case evCrowd:
        {
            juce::String name;
            if (auto lib = st.find (e.lib)) if (auto* snd = lib->sound (e.b)) name = snd->name;
            return "Crowd " + juce::String (e.a + 1) + " : " + (e.b < 0 ? L ("arr\xc3\xaat", "stop", "parado") : name);
        }
        default: return {};
    }
}

void SpacepadProcessor::refreshLicence()
{
    const auto st = lic.status();
    demoLeft = st.demoLeft.inSeconds();
    licState = (int) st.state;
}

void SpacepadProcessor::waitIdleForTests (int ms)
{
    auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
    while (pendingLoads.load() > 0 && juce::Time::getMillisecondCounter() < end)
        juce::Thread::sleep (5);
}

void SpacepadProcessor::runControlForTests() { controlStep(); dawFollow(); trackCrowdFx(); }

void SpacepadProcessor::controlStep()
{
    // sons qui ne jouent plus : leur mémoire est rendue ici, jamais pendant le calcul du son
    pad.releaseRetired(); padB.releaseRetired(); crowd[0].releaseRetired(); crowd[1].releaseRetired();
    AutoScope automation (*this);
    pullAuto();
    if (settingsVersion() != lastSettingsVersion) refreshMidiSettings();
    // apprentissage : la prochaine pédale / le prochain bouton touché est assigné à l'action choisie
    const int code = learnedCode.exchange (-1);
    const int act = learnAction.load();
    if (code >= 0 && act >= 0)
    {
        auto u = uiSettings();
        for (auto& m : u.midiMap) if (m == code) m = -1;
        u.midiMap[(size_t) act] = code;
        setUiSettings (u);
        learnAction = -1;
        refreshMidiSettings();
    }
    const int zn = learnedZone.exchange (-1);
    if (zn >= 0) { auto u = uiSettings(); u.zoneLow = zn; u.midiKeyMode = 0; setUiSettings (u); refreshMidiSettings(); }

    // actions des pédales
    const auto pend = pendingActions.exchange (0);
    if (pend & (1u << actPlayStop)) { if (padOn) stopPad(); else playPad(); }
    if (pend & (1u << actNextSong)) nextSong();
    if (pend & (1u << actPrevSong)) prevSong();
    if (pend & (1u << actModeToggle)) setMode (modeNow.load() == 1 ? 0 : 1);
    if (pend & (1u << actFreeze)) setParam ("freeze", p ("freeze") > 0.5f ? 0.0f : 1.0f);
    if (pend & (1u << actSwell)) setParam ("swell", p ("swell") > 0.5f ? 0.0f : 1.0f);
    if (pend & (1u << actFadeEnd)) fadeOutAll();
    if (pend & (1u << actStopAll)) stopAll();
    const auto cf = contFlags.exchange (0);
    if (cf & 1u) setParam ("padvol", contValue[0].load());
    if (cf & 2u) { setParam ("crowdvol", contValue[1].load()); setParam ("crowdvol2", contValue[1].load()); }
    if (cf & 4u) setParam ("mix", contValue[2].load());

    // touche de la zone de commande : choisit la tonalité
    const int k = midiKey.exchange (-1);
    if (k >= 0 && ! (padOn && k == keyNow.load()))
    {
        const bool fromSilence = ! padOn.load();
        keyNow = k; padOn = true;
        startPadKey (k, modeNow, fromSilence);
    }
    // changement de programme MIDI : chant N de la setlist (sinon librairie suivante)
    const int prog = midiProgram.exchange (-1);
    if (prog >= 0)
    {
        if (! songs.songs().empty()) gotoSong (juce::jmin (prog, (int) songs.songs().size() - 1));
        else
        {
            const int m = modeNow.load();
            std::vector<juce::String> pads;
            for (auto& l : store.snapshot()) if (l.type == LibType::Pad && l.countMode (m) > 0) pads.push_back (l.id);
            if (! pads.empty()) selectPadLibrary (pads[(size_t) prog % pads.size()], m);
        }
    }
}

void SpacepadProcessor::run()
{
    // rythmes en temps réel (et non en tours de boucle : sous Windows une petite attente dure ~16 ms)
    juce::uint32 lastLib = 0, lastFx = 0, lastPre = 0, lastPrefs = 0, lastFiles = 0, lastMySounds = juce::Time::getMillisecondCounter();
   #if ! SPACEPAD_TESTS
    // pads livrés avec Spacepad : ajoutés à la Pad Library au premier lancement (dans ce fil, jamais dans le fil audio)
    try
    {
        auto stopNow = [this] { return threadShouldExit(); };
        if (installFactoryLibraries (store, stopNow) + importPersonalFolder (store, stopNow) > 0)
            autoSelectLibraries();
    }
    catch (...) {}
   #endif
    auto due = [] (juce::uint32& last, juce::uint32 now, juce::uint32 everyMs)
    {
        if (now - last < everyMs) return false;
        last = now; return true;
    };
    while (! threadShouldExit())
    {
        wait (5);
        try
        {
            const auto now = juce::Time::getMillisecondCounter();
            // librairie enregistrée dans l'application (ou un autre plugin) : reconnue ici en moins d'un quart de seconde
            if (due (lastLib, now, 250) && store.reloadIfChanged()) { autoSelectLibraries(); lastPreloadSig = {}; }
           #if ! SPACEPAD_TESTS
            // dossier Musique/Spacepad : un nouveau dossier posé dedans apparaît sans rien faire
            if (due (lastMySounds, now, 20000) && importPersonalFolder (store, [this] { return threadShouldExit(); }) > 0)
                { autoSelectLibraries(); lastPreloadSig = {}; }
           #endif
            controlStep();
            dawFollow();
            if (due (lastFx, now, 200)) trackCrowdFx();
            if (due (lastPre, now, 100)) preloadLikelySounds();
            if (due (lastPrefs, now, 500)) prefs.saveIfDirty();
            if (due (lastFiles, now, 1000))   // setlist ou réglages changés ailleurs
            {
                songs.reloadIfChanged();
                prefs.reloadIfChanged();
               #if ! SPACEPAD_TESTS
                refreshLicence();     // activée dans l'application : le plugin le voit aussi
               #endif
            }
        }
        catch (...) {}   // une erreur inattendue (fichier abîmé, disque plein…) ne doit jamais faire tomber le logiciel de musique
    }
}

// ---------------------------------------------------------------------------------------------
// Sauvegarde dans le projet (Logic, Ableton…)
// ---------------------------------------------------------------------------------------------
void SpacepadProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = params.copyState();
    state.setProperty ("padLibraryMajor", padLibraryId (0), nullptr);
    state.setProperty ("padLibraryMinor", padLibraryId (1), nullptr);
    state.setProperty ("padLibraryBMajor", padLibraryIdB (0), nullptr);
    state.setProperty ("padLibraryBMinor", padLibraryIdB (1), nullptr);
    state.setProperty ("crowdLibrary", crowdLibraryId (0), nullptr);
    state.setProperty ("crowdIndex", crowdIdx[0].load(), nullptr);
    state.setProperty ("crowdLibrary2", crowdLibraryId (1), nullptr);
    state.setProperty ("crowdIndex2", crowdIdx[1].load(), nullptr);
    state.setProperty ("key", keyNow.load(), nullptr);
    state.setProperty ("mode", modeNow.load(), nullptr);
    state.setProperty ("attackV2", true, nullptr);
    state.setProperty ("attackV3", true, nullptr);
    {
        // les actions enregistrées avec le DAW sont gardées dans le projet
        juce::ValueTree rec ("DawRecording");
        for (auto& e : recording())
        {
            juce::ValueTree ev ("Ev");
            ev.setProperty ("q", e.ppq, nullptr); ev.setProperty ("t", e.type, nullptr); ev.setProperty ("a", e.a, nullptr);
            ev.setProperty ("b", e.b, nullptr); ev.setProperty ("l", e.lib, nullptr);
            rec.appendChild (ev, nullptr);
        }
        state.removeChild (state.getChildWithName ("DawRecording"), nullptr);
        state.appendChild (rec, nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void SpacepadProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (! state.isValid() || ! state.hasType (params.state.getType())) return;
        AutoScope automation (*this);     // après chargement : les paramètres reprennent l'état réel (le pad ne part pas tout seul)
        params.replaceState (state);
        {
            const juce::ScopedLock rl (recLock);
            recEvents.clear();
            auto rec = state.getChildWithName ("DawRecording");
            for (auto ev : rec)
                recEvents.push_back ({ (double) ev.getProperty ("q"), (int) ev.getProperty ("t"), (int) ev.getProperty ("a"), (int) ev.getProperty ("b"), ev.getProperty ("l").toString() });
        }
        // anciens réglages d'usine (2 s, puis 0,8 s) : entrée douce d'1 seconde
        if (! state.hasProperty ("attackV3") && (std::abs (p ("attack") - 2.0f) < 0.01f || std::abs (p ("attack") - 0.8f) < 0.01f)) setParam ("attack", 1.0f);
        sentKey = sentMode = sentPlay = sentSong = sentOn[0] = sentOn[1] = sentSnd[0] = sentSnd[1] = -999;   // tout renvoyer
        {
            const juce::ScopedLock sl (stateLock);
            const char* keys[] = { "padLibraryMajor", "padLibraryMinor" };
            const char* keysB[] = { "padLibraryBMajor", "padLibraryBMinor" };
            for (int m = 0; m < 2; ++m)
            {
                auto lib = state.getProperty (keys[m]).toString();
                if (lib.isEmpty()) lib = state.getProperty ("padLibrary").toString();   // projets de la première version
                if (lib.isNotEmpty() && store.find (lib) != nullptr) padLibs[m] = lib;
                auto libB = state.getProperty (keysB[m]).toString();
                padLibsB[m] = store.find (libB) != nullptr ? libB : juce::String();
            }
            crowdLib[0] = state.getProperty ("crowdLibrary").toString();
            crowdLib[1] = state.getProperty ("crowdLibrary2").toString();
            keyNow = juce::jlimit (0, 11, (int) state.getProperty ("key", 4));
            modeNow = (int) state.getProperty ("mode", 1) == 1 ? 1 : 0;
        }
        crowdIdx[0] = (int) state.getProperty ("crowdIndex", -1);
        crowdIdx[1] = (int) state.getProperty ("crowdIndex2", -1);
        autoSelectLibraries();
    }
}

juce::AudioProcessorEditor* SpacepadProcessor::createEditor()
{
    return new SpacepadEditor (*this);
}
}

// point d'entrée des plugins
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new spacepad::SpacepadProcessor();
}
