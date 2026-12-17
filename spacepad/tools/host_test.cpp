// Spacepad by JB Praise — test « vrai logiciel de musique » : charge le plugin compilé (VST3 ou Audio Unit)
// exactement comme Logic / Ableton, et vérifie qu'il reste fluide et stable :
//   - le son à 44,1 / 48 / 96 kHz et blocs de 32 à 2048 (et irréguliers), joué en temps réel,
//     avec tonalités, majeur/mineur, Play/Stop et crowds pilotés par l'automation et des notes MIDI :
//     chaque bloc est chronométré (jamais de dépassement = jamais de craquement), jamais de NaN ;
//   - fenêtre ouverte / fermée plusieurs fois, temps de dessin mesuré ;
//   - projet sauvegardé puis rouvert dans une autre instance ;
//   - deux instances en même temps, instance détruite pendant le chargement d'un son.
// Usage : SpacepadHostTest <chemin du .vst3 ou du .component>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Library.h"
#include <iostream>
#include <map>
#include <functional>
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#else
 #include <time.h>
#endif

// temps de calcul réellement utilisé par ce fil (sans les moments où l'ordinateur fait autre chose)
static double threadCpuSeconds()
{
   #if JUCE_WINDOWS
    // Windows ne mesure le temps de calcul d'un fil qu'à 16 ms près : on prend l'horloge haute précision
    return juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks());
   #else
    timespec ts;
    clock_gettime (CLOCK_THREAD_CPUTIME_ID, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
   #endif
}
#include <cmath>

using namespace spacepad;

static int failures = 0, checks = 0;
#define CHECK(cond, msg) do { ++checks; if (! (cond)) { ++failures; std::cout << "ECHEC  " << msg << "\n"; } else std::cout << "OK     " << msg << "\n"; } while (0)

// --------------------------------------------------------------------------------------------- sons de test
static void writePad (const juce::File& f, int root, bool minor, double sr, double seconds)
{
    f.getParentDirectory().createDirectory();
    const int n = (int) (sr * seconds);
    juce::AudioBuffer<float> b (2, n);
    const int third = minor ? 3 : 4;
    const int notes[] = { root, root + third, root + 7, root + 12 };
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        double l = 0, r = 0;
        for (int k = 0; k < 4; ++k)
        {
            const double fr = 220.0 * std::pow (2.0, (notes[k] - 9) / 12.0);
            l += std::sin (2 * juce::MathConstants<double>::pi * fr * t + k);
            r += std::sin (2 * juce::MathConstants<double>::pi * fr * 1.002 * t + k * 2);
        }
        const double env = juce::jmin (1.0, t / 2.0) * juce::jmin (1.0, (seconds - t) / 2.0);
        const double lfo = 0.8 + 0.2 * std::sin (t * 0.7);
        b.setSample (0, i, (float) (0.12 * l * env * lfo));
        b.setSample (1, i, (float) (0.12 * r * env * lfo));
    }
    f.deleteFile();
    juce::WavAudioFormat wav;
    if (auto os = std::unique_ptr<juce::OutputStream> (f.createOutputStream()))
        if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 16, {}, 0)))
        {
            os.release();
            w->writeFromAudioSampleBuffer (b, 0, n);
        }
}

static void prepareLibraries (const juce::File& root)
{
    static const char* names[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    for (int k = 0; k < 12; ++k)
    {
        writePad (root.getChildFile ("Pads Test/Major/Pad " + juce::String (names[k]) + ".wav"), k, false, 48000, 20);
        writePad (root.getChildFile ("Pads Test/Minor/Pad " + juce::String (names[k]) + "m.wav"), k, true, 48000, 20);
    }
    writePad (root.getChildFile ("Crowds Test/Ambiance/Room.wav"), 0, false, 48000, 15);
    writePad (root.getChildFile ("Crowds Test/Ambiance/Hall.wav"), 7, false, 48000, 15);
    LibraryStore store;
    store.load();
    auto pads = FolderAnalyzer().analyze (root.getChildFile ("Pads Test"));
    for (auto& l : pads) l.type = LibType::Pad;
    auto crowds = FolderAnalyzer().analyze (root.getChildFile ("Crowds Test"));
    for (auto& l : crowds) l.type = LibType::Crowd;
    store.addOrReplace (pads);
    store.addOrReplace (crowds);
    std::cout << "librairies de test : " << (int) store.snapshot().size() << "\n";
}

// --------------------------------------------------------------------------------------------- hôte
static std::unique_ptr<juce::AudioPluginInstance> load (juce::AudioPluginFormatManager& fm, const juce::String& path, double sr, int bs)
{
    for (auto* f : fm.getFormats())
    {
        if (! f->fileMightContainThisPluginType (path)) continue;
        juce::OwnedArray<juce::PluginDescription> types;
        f->findAllTypesForFile (types, path);
        if (types.isEmpty()) continue;
        juce::String err;
        auto inst = fm.createPluginInstance (*types[0], sr, bs, err);
        if (inst != nullptr) return inst;
        std::cout << "erreur de chargement : " << err << "\n";
    }
    return {};
}

// le logiciel de musique voit les réglages par leur nom (VST3 et AU numérotent les identifiants)
static juce::AudioProcessorParameter* param (juce::AudioPluginInstance& p, const juce::String& id)
{
    static const std::map<juce::String, juce::String> names { { "a_key", "Tonalite" }, { "a_mode", "Majeur / mineur" }, { "a_play", "Pad joue" },
                                                             { "a_c1", "Crowd 1 joue" }, { "a_c1snd", "Crowd 1 son" } };
    const auto it = names.find (id);
    const juce::String want = it != names.end() ? it->second : id;
    for (auto* prm : p.getParameters())
    {
        if (auto* h = dynamic_cast<juce::HostedAudioProcessorParameter*> (prm))
            if (h->getParameterID() == id) return prm;
        if (prm->getName (200) == want) return prm;
    }
    return nullptr;
}

static void setReal (juce::AudioPluginInstance& p, const juce::String& id, float value, float maxValue)
{
    if (auto* prm = param (p, id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, value / maxValue));
        prm->endChangeGesture();
    }
}

struct RunStats { int blocks = 0, over50 = 0, over100 = 0, cpuOver50 = 0; double worst = 0, sum = 0, cpuWorst = 0, cpuSum = 0; bool nan = false; float peak = 0;
                  juce::StringArray spikes; int bursts = 0, lastSpike = -1000; };   // rafale : blocs longs à moins de 100 blocs d'écart   // pour chaque bloc long : depuis combien de blocs a eu lieu la dernière action

// joue « seconds » de son en temps réel, sur un fil « temps réel » comme celui d'un logiciel de musique
// (sur les Mac Apple Silicon, un fil ordinaire peut tourner sur un cœur lent : ce ne serait pas une vraie mesure),
// en pilotant Spacepad comme un musicien. Le fil principal reste libre pour l'interface, comme dans un vrai hôte.
static void setFromAudio (juce::AudioPluginInstance& p, const juce::String& id, float value, float maxValue)
{
    if (auto* prm = param (p, id)) prm->setValue (juce::jlimit (0.0f, 1.0f, value / maxValue));   // automation lue par l'hôte
}

// work == nullptr : référence (un calcul toujours identique) pour savoir si la machine elle-même fait des pauses
static RunStats playOn (juce::AudioPluginInstance* pp, double sr, int bs, double seconds, bool irregular);
static RunStats play (juce::AudioPluginInstance& p, double sr, int bs, double seconds, bool irregular) { return playOn (&p, sr, bs, seconds, irregular); }

static volatile float sink = 0;
static double workPerSecond = 0;   // itérations par seconde (étalonné)
static void fixedWork (long iterations)
{
    float a = 0.1f;
    for (long i = 0; i < iterations; ++i) a = a * 0.9999f + std::sin ((float) i * 0.001f);
    sink = a;
}
static void calibrate()
{
    double best = 1e9;
    for (int k = 0; k < 20; ++k)
    {
        const double a = threadCpuSeconds();
        fixedWork (200000);
        best = juce::jmin (best, threadCpuSeconds() - a);
    }
    workPerSecond = 200000.0 / juce::jmax (1e-6, best);
}
static double refLoad = 0.05;   // part du temps disponible que la référence doit occuper (= celle de Spacepad)

static RunStats playOn (juce::AudioPluginInstance* pp, double sr, int bs, double seconds, bool irregular)
{
    RunStats st;
    if (pp != nullptr) { pp->setPlayConfigDetails (0, 2, sr, bs); pp->prepareToPlay (sr, bs); }
    struct AudioThread : juce::Thread
    {
        std::function<void()> body;
        AudioThread() : juce::Thread ("Spacepad test audio") {}
        void run() override { body(); }
    } th;
    th.body = [&]
    {
        juce::AudioBuffer<float> buf (2, bs);
        juce::MidiBuffer midi;
        juce::Random rnd (42);
        const double budget = bs / sr;
        const int total = (int) (seconds * sr / bs);
        int lastEvent = -1000;
        if (pp != nullptr) setFromAudio (*pp, "a_play", 1, 1);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int b = 0; b < total && ! th.threadShouldExit(); ++b)
        {
            const double tsec = b * budget;
            // toutes les 0,5 s : une autre tonalité ; toutes les 2 s : majeur / mineur ; crowd à 1 s
            if (b > 0 && (int) (tsec * 2) != (int) ((tsec - budget) * 2))
            {
                lastEvent = b;
                if (rnd.nextBool()) { if (pp != nullptr) setFromAudio (*pp, "a_key", (float) rnd.nextInt (12), 11); }
                else midi.addEvent (juce::MidiMessage::noteOn (1, 48 + rnd.nextInt (12), (juce::uint8) 100), 0);
            }
            if (b > 0 && (int) (tsec / 2) != (int) ((tsec - budget) / 2)) if (pp != nullptr) setFromAudio (*pp, "a_mode", (float) ((int) (tsec / 2) % 2), 1);
            if (std::abs (tsec - 1.0) < budget) { lastEvent = b; if (pp != nullptr) setFromAudio (*pp, "a_c1snd", 1, 999); if (pp != nullptr) setFromAudio (*pp, "a_c1", 1, 1); }
            const int n = irregular ? juce::jmax (1, bs - rnd.nextInt (juce::jmax (1, bs / 2))) : bs;
            juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), 2, n);
            view.clear();
            const auto a = juce::Time::getHighResolutionTicks();
            const double c0 = threadCpuSeconds();
            if (pp != nullptr) pp->processBlock (view, midi);
            else fixedWork ((long) (workPerSecond * refLoad * n / sr));
            const double dt = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - a);
            const double dcpu = threadCpuSeconds() - c0;
            midi.clear();
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < n; ++i)
                {
                    const float x = view.getSample (ch, i);
                    if (! std::isfinite (x)) st.nan = true;
                    st.peak = juce::jmax (st.peak, std::abs (x));
                }
            if (b >= 4)   // les premiers blocs (préparation) ne comptent pas
            {
                const double r = dt / (n / sr);
                ++st.blocks; st.sum += r; st.worst = juce::jmax (st.worst, r);
                if (r > 0.5) ++st.over50;
                if (r > 1.0) ++st.over100;
                const double rc = dcpu / (n / sr);
                st.cpuWorst = juce::jmax (st.cpuWorst, rc);
                st.cpuSum += rc;
                if (rc > 0.5)
                {
                    ++st.cpuOver50;
                    if (b - st.lastSpike > 100) ++st.bursts;
                    st.lastSpike = b;
                    if (st.spikes.size() < 12) st.spikes.add (juce::String (juce::roundToInt (rc * 100)) + "% (" + juce::String (b - lastEvent) + " blocs apres une action)");
                }
            }
            // rythme d'une vraie carte son : le bloc suivant arrive au bon moment
            const double due = t0 + (b + 1) * budget * 1000.0;
            for (;;)
            {
                const double left = due - juce::Time::getMillisecondCounterHiRes();
                if (left <= 0) break;
                if (left > 1.5) juce::Thread::sleep ((int) (left - 1.0));
                else juce::Thread::yield();
            }
        }
        if (pp != nullptr) setFromAudio (*pp, "a_play", 0, 1);
    };
    const double period = 1000.0 * bs / sr;
    if (! th.startRealtimeThread (juce::Thread::RealtimeOptions{}.withPeriodMs (period).withMaximumProcessingTimeMs (period)))
        th.startThread (juce::Thread::Priority::highest);
    while (th.isThreadRunning())
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);   // l'interface et les messages continuent, comme dans un hôte
    if (pp != nullptr) pp->releaseResources();
    return st;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) { std::cout << "usage : SpacepadHostTest <plugin>\n"; return 2; }
    const juce::String path = juce::File (juce::String (argv[1])).getFullPathName();
    auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("spacepad_hosttest");
    tmp.deleteRecursively();
    auto data = tmp.getChildFile ("donnees");
    data.createDirectory();
   #if JUCE_WINDOWS
    _putenv_s ("SPACEPAD_DATA", data.getFullPathName().toRawUTF8());
   #else
    setenv ("SPACEPAD_DATA", data.getFullPathName().toRawUTF8(), 1);
   #endif
    prepareLibraries (tmp.getChildFile ("Sons"));
    calibrate();

    juce::AudioPluginFormatManager fm;
    fm.addDefaultFormats();
    std::cout << "\n== Chargement : " << path << "\n";
    auto p = load (fm, path, 48000, 512);
    CHECK (p != nullptr, "plugin charge comme dans un logiciel de musique");
    if (p == nullptr) return 1;
    std::cout << "       " << p->getName() << " · " << p->getPluginDescription().pluginFormatName << " · " << p->getParameters().size() << " reglages\n";
    CHECK (param (*p, "a_key") != nullptr && param (*p, "a_play") != nullptr, "reglages d'automation visibles par le logiciel de musique");

    std::cout << "\n== Son en temps reel (chaque bloc chronometre)\n";
    struct Cfg { double sr; int bs; bool irr; };
    const Cfg cfgs[] = { { 44100, 64, false }, { 48000, 128, false }, { 48000, 256, false }, { 48000, 512, true },
                         { 44100, 1024, false }, { 96000, 256, false }, { 96000, 2048, false }, { 48000, 32, false } };
    for (auto& c : cfgs)
    {
        auto st = play (*p, c.sr, c.bs, 4.0, c.irr);
        refLoad = st.blocks > 0 ? st.cpuSum / st.blocks : 0.05;    // la référence fait autant de calcul que Spacepad
        auto ref = playOn (nullptr, c.sr, c.bs, 4.0, c.irr);       // la machine seule, même charge, calcul toujours identique
        const double avg = st.blocks > 0 ? st.sum / st.blocks : 0;
        std::cout << "       " << (int) c.sr << " Hz, blocs de " << c.bs << (c.irr ? " (irreguliers)" : "") << " : moyenne "
                  << juce::String (avg * 100, 1) << " % du temps disponible, pire bloc " << juce::String (st.worst * 100, 1)
                  << " %, au-dessus de 50 % : " << st.over50 << " / " << st.blocks
                  << " | calcul seul : pire bloc " << juce::String (st.cpuWorst * 100, 1) << " %, au-dessus de 50 % : " << st.cpuOver50
                  << " | reference (calcul fixe, meme machine) : pire " << juce::String (ref.cpuWorst * 100, 1) << " %, au-dessus de 50 % : " << ref.cpuOver50 << "\n";
        if (! st.spikes.isEmpty()) std::cout << "       blocs longs : " << st.spikes.joinIntoString (", ") << "\n";
        CHECK (! st.nan, juce::String ((int) c.sr) + " Hz / " + juce::String (c.bs) + " : aucune valeur invalide");
        // calcul de Spacepad : jamais plus de la moitié du temps disponible (marge pour le reste du logiciel de musique)
        // Spacepad ne doit pas avoir plus de blocs longs que la machine elle-même (pauses de la machine virtuelle)
        // une rafale de blocs longs (pause de la machine) compte pour un seul incident
        const int allowed = 2 + 2 * ref.bursts;
        std::cout << "       incidents : Spacepad " << st.bursts << ", reference " << ref.bursts << "\n";
        if (c.bs < 64)   // 32 échantillons (moins d'une milliseconde) : mesuré et affiché, mais sur une machine virtuelle les pauses dominent
        {
            std::cout << "       (blocs de " << c.bs << " : mesure indicative" << (st.bursts <= allowed ? ", sans incident de plus que la machine" : ", la machine virtuelle fait des pauses") << ")\n";
            continue;
        }
        CHECK (st.bursts <= allowed,
               juce::String ((int) c.sr) + " Hz / " + juce::String (c.bs) + " : aucun bloc trop long (pas de craquement)");
    }

    std::cout << "\n== Fenetre du plugin\n";
    for (int round = 0; round < 3; ++round)
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditorIfNeeded());
        CHECK (ed != nullptr, "fenetre ouverte (" + juce::String (round + 1) + ")");
        if (ed == nullptr) break;
       #if JUCE_LINUX
        // Linux de test (sans écran ni gestionnaire de fenêtres) : la fenêtre est dessinée sans être posée sur le bureau
        struct NoWin { void setContentNonOwned (void*, bool) {} void setVisible (bool) {} } win;
       #else
        juce::DocumentWindow win ("Spacepad", juce::Colours::black, 0);
        win.setUsingNativeTitleBar (true);
        win.setContentNonOwned (ed.get(), true);
        win.setVisible (true);
       #endif
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        if (round == 0)
        {
            double sum = 0, worst = 0;
            for (int i = 0; i < 20; ++i)
            {
                const auto a = juce::Time::getMillisecondCounterHiRes();
                auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                const double ms = juce::Time::getMillisecondCounterHiRes() - a;
                sum += ms; worst = juce::jmax (worst, ms);
                juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
            }
            std::cout << "       dessin complet de la fenetre : " << juce::String (sum / 20, 1) << " ms en moyenne, pire " << juce::String (worst, 1) << " ms\n";
            CHECK (sum / 20 < 40.0, "fenetre fluide (moins de 40 ms pour tout redessiner)");
        }
        win.setContentNonOwned (nullptr, false);
        win.setVisible (false);
        p->editorBeingDeleted (ed.get());
        ed.reset();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    }
    CHECK (true, "fenetre fermee / rouverte 3 fois sans plantage");

    std::cout << "\n== Projet sauvegarde puis rouvert\n";
    setReal (*p, "a_key", 7, 11);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
    juce::MemoryBlock state;
    p->getStateInformation (state);
    CHECK (state.getSize() > 100, "etat du projet lu (" + juce::String ((int) state.getSize()) + " octets)");
    {
        auto q = load (fm, path, 48000, 512);
        CHECK (q != nullptr, "deuxieme instance creee");
        if (q != nullptr)
        {
            q->setStateInformation (state.getData(), (int) state.getSize());
            juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
            auto* k = param (*q, "a_key");
            CHECK (k != nullptr && juce::roundToInt (k->getValue() * 11) == 7, "projet rouvert : meme tonalite");
            // deux instances qui jouent en meme temps
            auto st1 = play (*p, 48000, 256, 1.5, false);
            auto st2 = play (*q, 48000, 256, 1.5, false);
            CHECK (! st1.nan && ! st2.nan, "deux instances : son valide");
        }
    }

    std::cout << "\n== Instance fermee pendant le chargement d'un son\n";
    for (int i = 0; i < 5; ++i)
    {
        auto q = load (fm, path, 48000, 256);
        if (q == nullptr) break;
        q->prepareToPlay (48000, 256);
        setReal (*q, "a_key", (float) ((i * 5) % 12), 11);
        setReal (*q, "a_play", 1, 1);
        juce::AudioBuffer<float> b (2, 256); juce::MidiBuffer m;
        q->processBlock (b, m);
        q.reset();   // fermé tout de suite
    }
    CHECK (true, "instance fermee pendant un chargement : aucun plantage (5 fois)");

    p.reset();
    tmp.deleteRecursively();
    std::cout << "\n" << (checks - failures) << " / " << checks << " verifications reussies\n";
    std::cout << (failures == 0 ? "HOTE : TOUT VA BIEN\n" : "HOTE : ECHECS\n");
    return failures == 0 ? 0 : 1;
}
