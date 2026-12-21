// Visite guidée : pilote la vraie application étape par étape et photographie
// chaque écran (interface vide, analyse d'un dossier, loops rangées, lecture…).
#include "TestLoops.h"
#include "../Licence.h"
#include "../SetLive.h"
#include "../Lang.h"
#include "../FxPage.h"
#include "../AudioOut.h"
#include "../LicencePanel.h"
#include "../Licence.h"
#include "../SetLive.h"
#include "../Settings.h"
#include "../BuiltIn.h"

#include <atomic>
#include <cstdio>
#include <thread>
#include <cstdarg>
#include <random>
#include <mutex>
#include <deque>

namespace {

void snapshot(juce::Component& c, const juce::File& out, float scale = 1.0f) {
    auto img = c.createComponentSnapshot(c.getLocalBounds(), true, scale);
    out.deleteFile();
    juce::FileOutputStream os(out);
    juce::PNGImageFormat png;
    if (os.openedOk()) png.writeImageToStream(img, os);
    std::printf("capture : %s\n", out.getFileName().toRawUTF8());
}

template <typename T>
T* findChild(juce::Component& root, const juce::String& name = {}) {
    for (auto* c : root.getChildren()) {
        if (auto* t = dynamic_cast<T*>(c); t && (name.isEmpty() || c->getName() == name)) return t;
        if (auto* r = findChild<T>(*c, name)) return r;
    }
    return nullptr;
}

void setParam(AfricanLoopsProcessor& p, const juce::String& id, float plain) {
    auto* prm = p.params.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(plain));
}

void pause(int ms) { waitFor([] { return false; }, ms); }

}  // namespace

// --presentation : photos pour les réseaux (interface complète et SET LIVE), en français et en anglais,
// avec une bibliothèque aux noms familiers des clients (Highlife, I Love, Afrobeat, Jazz Swing, Worship, Zben…)
int presentation(const juce::File& shots) {
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("Loops JB Praise");
    dir.deleteRecursively();
    struct L { const char* path; double bpm; int bars; };
    const L loops[] = {
        {"Highlife/Ghana Highlife Classic 118bpm.wav", 118, 4}, {"Highlife/Palm Wine Highlife.wav", 112, 4},
        {"Highlife/Kumasi Highlife Groove.wav", 120, 4},        {"I Love/I Love Ghana Praise 120bpm.wav", 120, 4},
        {"I Love/I Love Jesus Shout.wav", 126, 4},              {"I Love/I Love Adoration 90bpm.wav", 90, 4},
        {"Afrobeat/Afrobeat Lagos 104bpm.wav", 104, 4},         {"Afrobeat/Afrobeat Naija Bounce.wav", 108, 4},
        {"Afrobeat/Afrobeat Praise Party.wav", 102, 4},         {"Jazz/Jazz Swing Brushes 120bpm.wav", 120, 4},
        {"Jazz/Jazz Swing Gospel.wav", 132, 4},                 {"Worship/Worship Slow 68bpm.wav", 68, 4},
        {"Worship/Worship Adoration Soft.wav", 64, 4},          {"Worship/Worship Praise Night 72bpm.wav", 72, 4},
        {"Worship/Worship 6-8 Ternaire.wav", 66, 2},            {"Zben/Zben Kinshasa 140bpm.wav", 140, 4},
        {"Zben/Zben Seben Fire.wav", 136, 4},                   {"Zben/Zben Louange Congo.wav", 132, 4},
        {"Rumba/Rumba Congolaise Douce 90bpm.wav", 90, 4},      {"Gospel/Church Shout 150bpm.wav", 150, 4},
        {"Gospel/Gospel Sunday Service 100bpm.wav", 100, 4},    {"Coupe-Decale/Coupe-Decale Abidjan 128bpm.wav", 128, 4},
        {"Makossa/Makossa Douala Groove 118bpm.wav", 118, 4},   {"Amapiano/Amapiano Log Drum 112bpm.wav", 112, 4},
    };
    unsigned seed = 7;
    for (auto& l : loops) writeLoop(dir.getChildFile(juce::String::fromUTF8(l.path)), l.bpm, l.bars, seed++);
    auto f = [&](const char* p) { return dir.getChildFile(juce::String::fromUTF8(p)).getFullPathName(); };

    AfricanLoopsProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000, 512);
    proc.prepareToPlay(48000, 512);
    setParam(proc, ids::syncHost, 0);
    std::atomic<bool> run{true};
    std::thread audio([&] {
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        while (run) {
            proc.processBlock(buf, midi);
            std::this_thread::sleep_for(std::chrono::microseconds(10667));
        }
    });
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(AfricanLoopsEditor::kW, AfricanLoopsEditor::kH);
    pause(300);
    proc.scanFolderAsync(dir);
    waitFor([&] { return !proc.isScanning(); }, 60000);
    pause(300);
    auto* styles = findChild<juce::ListBox>(*ed, "styles");
    auto* list = findChild<juce::ListBox>(*ed, "loops");
    if (styles) styles->selectRow(1);  // « Toutes les loops »
    proc.loadLoopAsync(dir.getChildFile("Highlife/Ghana Highlife Classic 118bpm.wav"));
    waitFor([&] { return !proc.isLoading(); }, 20000);
    proc.setPlaying(true);
    setParam(proc, ids::sendFx, 1);
    setParam(proc, ids::warmth, 0.35f);
    if (list) list->scrollToEnsureRowIsOnscreen(0);
    pause(2200);

    auto* live = findChild<SetLivePage>(*ed);
    const struct { lang::Id id; const char* tag; const char* set; const char* rows[4]; } langs[] = {
        {lang::Fr, "FR", "Culte du dimanche", {"ENTRÉE", "LOUANGE", "ADORATION", "SORTIE"}},
        {lang::En, "EN", "Sunday Service", {"OPENING", "PRAISE", "WORSHIP", "CLOSING"}},
    };
    for (auto& L : langs) {
        lang::set(L.id);
        if (live) live->setVisible(false);
        pause(400);
        if (list) list->repaint();
        // la fin de la liste des styles : Highlife, I Love, Jazz, Worship… (les noms que les clients connaissent)
        if (styles) styles->scrollToEnsureRowIsOnscreen(styles->getModel()->getNumRows() - 1);
        pause(200);
        snapshot(*ed, shots.getChildFile(juce::String("African-Loops-Pro-interface-") + L.tag + ".png"), 2.0f);
        if (live) {
            LiveSet set = LiveSet::starter(juce::String::fromUTF8(L.set));
            for (int r = 0; r < 4; ++r) set.rows[(size_t)r].name = juce::String::fromUTF8(L.rows[r]);
            set.rows[0].pads = {f("Gospel/Gospel Sunday Service 100bpm.wav"), f("Highlife/Ghana Highlife Classic 118bpm.wav"),
                                f("Afrobeat/Afrobeat Praise Party.wav"), f("Jazz/Jazz Swing Gospel.wav")};
            set.rows[1].pads = {f("I Love/I Love Ghana Praise 120bpm.wav"), f("Zben/Zben Kinshasa 140bpm.wav"), f("Zben/Zben Seben Fire.wav"),
                                f("Highlife/Palm Wine Highlife.wav"), f("Afrobeat/Afrobeat Lagos 104bpm.wav"), f("Coupe-Decale/Coupe-Decale Abidjan 128bpm.wav"),
                                f("Gospel/Church Shout 150bpm.wav")};
            set.rows[2].pads = {f("Worship/Worship Praise Night 72bpm.wav"), f("Worship/Worship Slow 68bpm.wav"), f("Worship/Worship 6-8 Ternaire.wav"),
                                f("I Love/I Love Adoration 90bpm.wav"), f("Rumba/Rumba Congolaise Douce 90bpm.wav")};
            set.rows[3].pads = {f("Highlife/Kumasi Highlife Groove.wav"), f("Makossa/Makossa Douala Groove 118bpm.wav"),
                                f("Amapiano/Amapiano Log Drum 112bpm.wav")};
            live->set() = set;
            live->setVisible(true);
            live->toFront(false);
            live->launch(1, 1);
            waitFor([&] { return proc.current() && proc.current()->file.getFileName() == "Zben Kinshasa 140bpm.wav" && !proc.switchPending(); }, 15000);
            pause(1500);
            snapshot(*ed, shots.getChildFile(juce::String("African-Loops-Pro-Set-Live-") + L.tag + ".png"), 2.0f);
            live->setVisible(false);
            proc.loadLoopAsync(dir.getChildFile("Highlife/Ghana Highlife Classic 118bpm.wav"));
            waitFor([&] { return proc.current() && proc.current()->file.getFileName() == "Ghana Highlife Classic 118bpm.wav" && !proc.switchPending(); }, 15000);
            pause(1500);
        }
    }
    lang::set(lang::Fr);
    run = false;
    audio.join();
    ed.reset();
    dir.deleteRecursively();
    return 0;
}

// --audit : contrôle complet (rapidité des changements de loop, trous et clics dans le son, calage, réglages)
juce::String fmt(const char* f, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, f);
    std::vsnprintf(buf, sizeof buf, f, ap);
    va_end(ap);
    return juce::String::fromUTF8(buf);
}

int audit(const juce::File& outDir) {
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("Audit Loops");
    dir.deleteRecursively();
    struct T { juce::String name; double bpm; int bars; double start; };  // vérité : premier temps (s) dans le fichier
    std::vector<T> truth;
    auto put = [&](const juce::String& name, Audio a, double bpm, int bars, double start) {
        auto f = dir.getChildFile(name);
        f.getParentDirectory().createDirectory();
        auto b = encodeWAV(a, 0, 0);
        f.replaceWithData(b.data(), b.size());
        truth.push_back({name, bpm, bars, start});
    };
    auto lead = [](Audio a, const std::vector<float>& pre) {
        a.L.insert(a.L.begin(), pre.begin(), pre.end());
        a.R = a.L;
        return a;
    };
    // nappes continues (pour entendre le moindre trou ou clic au changement)
    auto pad = [](double bpm, int bars, double hz) {
        Audio a; a.rate = 44100;
        const double len = bars * 4 * 60.0 / bpm;
        const int n = (int)std::lround(len * 44100);
        const double f = std::round(hz * len) / len;  // nombre entier de périodes : la boucle elle-même est sans couture
        a.L.resize((size_t)n);
        for (int i = 0; i < n; ++i) a.L[(size_t)i] = 0.3f * (float)std::sin(2 * 3.14159265358979 * f * i / 44100.0);
        a.R = a.L;
        return a;
    };
    put("P/Nappe 70.wav", pad(70, 2, 220), 70, 2, 0);
    put("P/Nappe 140.wav", pad(140, 4, 330), 140, 4, 0);
    put("P/Nappe 120.wav", pad(120, 16, 262), 120, 16, 0);
    put("P/Nappe 96.wav", pad(96, 4, 196), 96, 4, 0);
    put("P/Nappe 88.wav", pad(88, 4, 294), 88, 4, 0);
    put("A/Propre 96.wav", drums(96, 4, 1), 96, 4, 0);
    put("A/Silence debut 104.wav", lead(drums(104, 2, 2), std::vector<float>((size_t)(0.35 * 44100), 0.f)), 104, 2, 0.35);
    {
        const double six = 60.0 / 92 / 4;
        std::vector<float> pre((size_t)std::lround(six * 44100), 0.f);
        for (size_t i = 0; i < pre.size() && i < 2500; ++i) pre[i] = 0.3f * (float)std::sin(2 * 3.14159 * 330.0 * (double)i / 44100) * (float)std::exp(-(double)i / 1500.0);
        put("A/Levee 92.wav", lead(drums(92, 2, 3), pre), 92, 2, six);
    }
    {
        Audio a = drums(88, 4, 4);
        std::mt19937 rng(9);
        std::uniform_real_distribution<double> nz(-1, 1);
        for (int i = 0; i < (int)(0.8 * 44100); ++i) a.L.push_back(0.06f * (float)nz(rng) * (float)std::exp(-i / (0.2 * 44100)));
        a.R = a.L;
        put("A/Reverb fin 88.wav", a, 88, 4, 0);
    }
    put("A/Long 16 mesures 120.wav", drums(120, 16, 5), 120, 16, 0);
    put("A/Lent 70.wav", drums(70, 2, 6), 70, 2, 0);
    put("A/Rapide 140.wav", drums(140, 4, 7), 140, 4, 0);
    // MP3 de test (vraies loops encodées)
    if (auto mp3 = juce::File(juce::SystemStats::getEnvironmentVariable("AL_TEST_MP3", {})); mp3.isDirectory())
        for (auto& f : mp3.findChildFiles(juce::File::findFiles, false, "loop_*.mp3")) {
            auto parts = juce::StringArray::fromTokens(f.getFileNameWithoutExtension(), "_", "");
            if (parts.size() >= 3) {
                dir.getChildFile("MP3").createDirectory();
                f.copyFileTo(dir.getChildFile("MP3/" + f.getFileName()));
                truth.push_back({"MP3/" + f.getFileName(), parts[1].getDoubleValue(), parts[2].getIntValue() / 4, 0});
            }
        }

    AfricanLoopsProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000, 512);
    proc.prepareToPlay(48000, 512);
    setParam(proc, ids::syncHost, 0);
    // fil audio en temps réel ; on garde le niveau de chaque bloc et les sauts brusques d'échantillon
    std::atomic<bool> run{true};
    std::mutex mu;
    std::vector<std::pair<double, float>> levels;  // (ms, rms)
    float lastL = 0;
    float maxJump = 0;
    std::atomic<bool> watchJumps{false};
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    std::thread audio([&] {
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        while (run) {
            proc.processBlock(buf, midi);
            double e = 0;
            float jump = 0, prev = lastL;
            for (int i = 0; i < 512; ++i) {
                const float v = buf.getSample(0, i);
                e += v * v;
                jump = std::max(jump, std::abs(v - prev));
                prev = v;
            }
            lastL = prev;
            {
                std::lock_guard<std::mutex> lk(mu);
                levels.push_back({juce::Time::getMillisecondCounterHiRes() - t0, (float)std::sqrt(e / 512)});
                if (watchJumps) maxJump = std::max(maxJump, jump);
            }
            std::this_thread::sleep_for(std::chrono::microseconds(10667));
        }
    });

    juce::String report;
    auto line = [&](const juce::String& t) { std::printf("%s\n", t.toRawUTF8()); report << t << "\n"; };

    // 1. bibliothèque : tempo et longueur trouvés à l'analyse
    proc.scanFolderAsync(dir);
    waitFor([&] { return proc.library() != nullptr && !proc.isScanning(); }, 120000);
    line("== 1. BIBLIOTHÈQUE (tempo trouvé à l'analyse, et décalage du premier temps à la lecture)");
    auto lib = proc.library();
    for (auto& t : truth) {
        const auto f = dir.getChildFile(t.name);
        const Entry* e = lib ? lib->find(f.getFullPathName().toStdString()) : nullptr;
        double bpm = e ? e->info.tempo.bpm : 0;
        int beats = e ? e->info.tempo.beats : 0;
        // à la lecture, la loop commence au début du fichier préparé : où tombe le vrai premier temps ?
        Audio a;
        juce::String err;
        AfricanLoopsProcessor::loadAudio(f, a, err);
        Audio raw;
        {
            africanloops::KeepCountIn keep;
            AfricanLoopsProcessor::loadAudio(f, raw, err);
        }
        const double cut = raw.seconds() - a.seconds();  // ce que la préparation a retiré au début
        const double off = t.start - cut;
        const bool tempoOk = std::abs(bpm - t.bpm) < 0.3, lenOk = beats == t.bars * 4, startOk = std::abs(off) < 0.012;
        line(fmt("  %-34s %s tempo %6.2f (vrai %6.1f) %s | temps %2d (vrai %2d) %s | 1er temps à %+6.0f ms %s",
                                     t.name.toRawUTF8(), e ? "" : "[ABSENTE]", bpm, t.bpm, tempoOk ? "OK " : "FAUX", beats, t.bars * 4, lenOk ? "OK " : "FAUX",
                                     off * 1000, startOk ? "OK" : "DÉCALÉ"));
        // et le calage de l'éditeur
        auto g = africanloops::fitGrid(raw, f.getFileName().toStdString(), true);
        const bool gOk = std::abs(g.start - t.start) < 0.006 && std::abs(g.bpm - t.bpm) < 0.06 && g.bars == t.bars;
        line(fmt("      éditeur : début %.4f (vrai %.4f), %.2f BPM, %d mesures, grille %.0f %% %s", g.start, t.start, g.bpm, g.bars,
                                     g.onGrid * 100, gOk ? "OK" : "<< À CORRIGER"));
    }

    // 2. rapidité des changements de loop et continuité du son
    line("");
    line("== 2. CHANGEMENT DE LOOP (temps de réaction, trous, clics)");
    proc.loadLoopAsync(dir.getChildFile("P/Nappe 96.wav"));
    waitFor([&] { return !proc.isLoading(); }, 10000);
    proc.setPlaying(true);
    waitFor([] { return false; }, 1500);
    const char* modes[] = {"MESURE", "TEMPS", "DIRECT"};
    const juce::String order[] = {"P/Nappe 70.wav", "P/Nappe 140.wav", "P/Nappe 120.wav", "P/Nappe 96.wav", "P/Nappe 88.wav", "P/Nappe 70.wav"};
    for (int m = 2; m >= 0; --m) {
        setParam(proc, ids::switchQ, (float)m);
        for (int k = 0; k < 6; ++k) {
            const auto f = dir.getChildFile(order[k]);
            {
                std::lock_guard<std::mutex> lk(mu);
                maxJump = 0;
            }
            watchJumps = true;
            const double s0 = juce::Time::getMillisecondCounterHiRes() - t0;
            proc.chooseLoop(f);
            waitForFast([&] { return proc.switchPending() || (proc.current() && proc.current()->file == f); }, 15000);
            const double pend = juce::Time::getMillisecondCounterHiRes() - t0 - s0;
            const bool wasPending = proc.switchPending();
            waitForFast([&] { return !proc.isLoading(); }, 15000);
            std::printf("     (attente au son : %.0f ms, en file : %d, tempo %.1f)\n", pend, (int)wasPending, proc.displayedBPM());
            const double ready = juce::Time::getMillisecondCounterHiRes() - t0 - s0;
            waitForFast([&] { return proc.current() && proc.current()->file == f && !proc.switchPending(); }, 15000);
            const double heard = juce::Time::getMillisecondCounterHiRes() - t0 - s0;
            waitFor([] { return false; }, 700);
            watchJumps = false;
            // plus long silence pendant le changement
            double gap = 0, run0 = -1;
            float jump;
            {
                std::lock_guard<std::mutex> lk(mu);
                jump = maxJump;
                for (auto& [ms, rms] : levels) {
                    if (ms < s0 || ms > s0 + heard + 700) continue;
                    if (rms < 0.05f) { if (run0 < 0) run0 = ms; gap = std::max(gap, ms - run0 + 10.7); }
                    else run0 = -1;
                }
            }
            line(fmt("  %-7s → %-28s prête en %5.0f ms, entendue en %5.0f ms | silence max %4.0f ms %s | saut max %.2f %s", modes[m],
                                         order[k].fromFirstOccurrenceOf("/", false, false).toRawUTF8(), ready, heard, gap, gap > 25 ? "<< TROU" : "",
                                         jump, jump > 0.04f ? "<< CLIC ?" : ""));
        }
    }

    // 3. réglages
    line("");
    line("== 3. RÉGLAGES");
    auto level = [&](int ms) {
        waitFor([] { return false; }, ms);
        std::lock_guard<std::mutex> lk(mu);
        double e = 0; int n = 0;
        for (auto it = levels.rbegin(); it != levels.rend() && n < 20; ++it, ++n) e += it->second;
        return n ? e / n : 0.0;
    };
    {
        setParam(proc, ids::switchQ, 2);
        const double before = level(600);
        setParam(proc, ids::masterMute, 1);
        const double muted = level(400);
        setParam(proc, ids::masterMute, 0);
        line(fmt("  Master Mute : %.3f → %.4f %s", before, muted, muted < before * 0.05 ? "OK" : "<< NE COUPE PAS"));
        setParam(proc, ids::master, 0.5f);
        const double half = level(400);
        setParam(proc, ids::master, 1.f);
        line(fmt("  Volume Master 50 %% : %.3f → %.3f %s", before, half, half < before * 0.8 && half > before * 0.2 ? "OK" : "<< ?"));
        setParam(proc, ids::metronome, 1);
        proc.setPlaying(false);
        waitFor([] { return false; }, 1500);
        proc.setPlaying(true);
        const double metro = level(800);
        setParam(proc, ids::metronome, 0);
        line(fmt("  Métronome : niveau %.3f %s", metro, metro > 0.001 ? "OK" : "<< MUET"));
        setParam(proc, ids::presetBpm, 0);
        setParam(proc, ids::bpm, 100);
        waitFor([] { return false; }, 300);
        const double shown = proc.displayedBPM();
        setParam(proc, ids::presetBpm, 1);
        waitFor([] { return false; }, 300);
        const double own = proc.displayedBPM();
        line(fmt("  PRESET éteint : tempo %.1f (attendu 100) %s ; PRESET allumé : %.1f (tempo de la loop) %s", shown,
                                     std::abs(shown - 100) < 0.5 ? "OK" : "<< FAUX", own, std::abs(own - 100) > 0.5 ? "OK" : "<< ?"));
        // coupe du décompte
        const bool trim = africanloops::trimCountIn();
        line(fmt("  Couper le décompte : %s", trim ? "allumé (par défaut)" : "éteint"));
    }
    run = false;
    audio.join();
    outDir.getChildFile("audit.txt").replaceWithText(report);
    dir.deleteRecursively();
    return 0;
}

// --lecture <fichier> : joue la loop (à son tempo puis à d'autres) et vérifie que chaque coup tombe sur le temps
int lecture(const juce::File& outDir, const juce::File& file) {
    juce::String report;
    auto line = [&](const juce::String& t) { std::printf("%s\n", t.toRawUTF8()); report << t << "\n"; };
    for (double target : {0.0, 90.0, 120.0}) {
        AfricanLoopsProcessor proc;
        proc.setPlayConfigDetails(0, 2, 48000, 512);
        proc.prepareToPlay(48000, 512);
        setParam(proc, ids::syncHost, 0);
        proc.loadLoopAsync(file);
        waitFor([&] { return !proc.isLoading() && proc.current() != nullptr; }, 20000);
        pause(300);
        const double own = proc.current()->info.tempo.bpm;
        if (target == 0) {
            const char* m[] = {"4/4", "3/4", "6/8"};
            line(fmt("mesure reconnue : %s (%d temps par mesure), signature : %s", m[juce::jlimit(0, 2, proc.current()->info.meter)],
                     proc.current()->info.beatsPerBar, m[(int)proc.params.getRawParameterValue(ids::signature)->load()]));
        }
        if (target > 0) {
            setParam(proc, ids::presetBpm, 0);
            setParam(proc, ids::bpm, (float)target);
        }
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        for (int i = 0; i < 4; ++i) proc.processBlock(buf, midi);  // paramètres pris en compte
        proc.setPlaying(true);
        std::vector<float> out;
        const int blocks = (int)(48000 * 12.0 / 512);
        for (int b = 0; b < blocks; ++b) {
            proc.processBlock(buf, midi);
            for (int i = 0; i < 512; ++i) out.push_back(0.5f * (buf.getSample(0, i) + buf.getSample(1, i)));
        }
        const double bpm = proc.displayedBPM();
        // coups : montée d'énergie (fenêtres de 2 ms), au-dessus de 20 % du plus fort
        float peak = 0;
        for (float v : out) peak = std::max(peak, std::abs(v));
        std::vector<double> hits;
        int last = -100000;
        for (int i = 0; i < (int)out.size(); ++i)
            if (std::abs(out[(size_t)i]) > 0.2f * peak) {
                if (i - last > 48000 / 20) hits.push_back(i / 48000.0);
                last = i;
            }
        // la loop d'origine à la même vitesse : ses coups, décalés du rapport de tempo, sont la vérité
        const double ratio = own / bpm;
        Audio src;
        juce::String err;
        AfricanLoopsProcessor::loadAudio(file, src, err);
        std::vector<double> want;
        {
            float pk = 0;
            for (float v : src.L) pk = std::max(pk, std::abs(v));
            int lastS = -100000;
            const double len = src.seconds() * ratio;
            for (int i = 0; i < src.frames(); ++i)
                if (std::abs(src.L[(size_t)i]) > 0.2f * pk) {
                    if (i - lastS > src.rate / 20)
                        for (double t = (double)i / src.rate * ratio; t < 12; t += len) want.push_back(t);
                    lastS = i;
                }
            std::sort(want.begin(), want.end());
        }
        // chaque coup attendu : le coup entendu le plus proche
        double worst = 0, sum = 0;
        int found = 0, missing = 0;
        for (double w : want) {
            if (w > 11.5) continue;
            double best = 1e9;
            for (double h : hits) best = std::min(best, std::abs(h - w));
            if (best < 0.06) { ++found; sum += best; worst = std::max(worst, best); }
            else ++missing;
        }
        line(fmt("  tempo de lecture %6.2f BPM (loop : %.2f) : %d coups attendus retrouvés, %d manquants, écart moyen %.1f ms, pire %.1f ms %s",
                 bpm, own, found, missing, found ? sum / found * 1000 : 0, worst * 1000, worst < 0.015 && missing == 0 ? "OK" : "<< DÉCALÉ"));
        // et le premier temps de chaque mesure : un coup dessus ?
        const double barSec = 4 * 60.0 / bpm;
        juce::String bars = "     temps 1 des mesures (écart au coup le plus proche, ms) :";
        for (int b = 0; b * barSec < 11.5; ++b) {
            double best = 1e9;
            for (double h : hits) best = std::min(best, std::abs(h - b * barSec));
            bars << " " << juce::String(best * 1000, 1);
        }
        line(bars);
    }
    outDir.getChildFile("lecture.txt").replaceWithText(report);
    return 0;
}

// --video : film d'une minute de tous les écrans (en anglais), images + son réel + légendes
// carte son simulée (captures du guide : la page SORTIE AUDIO telle qu'on la voit sur un PC)
struct FakeDevice : juce::AudioIODevice {
    FakeDevice(const juce::String& n) : juce::AudioIODevice(n, "Windows Audio") {}
    juce::StringArray getOutputChannelNames() override { return {"Speaker 1", "Speaker 2", "Out 3", "Out 4"}; }
    juce::StringArray getInputChannelNames() override { return {}; }
    juce::Array<double> getAvailableSampleRates() override { return {44100.0, 48000.0}; }
    juce::Array<int> getAvailableBufferSizes() override { return {128, 256, 512}; }
    int getDefaultBufferSize() override { return 256; }
    juce::String open(const juce::BigInteger&, const juce::BigInteger& out, double sr, int bs) override {
        rate = sr > 0 ? sr : 48000; buf = bs > 0 ? bs : 256; outs = out; opened = true; return {};
    }
    void close() override { opened = false; }
    bool isOpen() override { return opened; }
    void start(juce::AudioIODeviceCallback*) override { playing = true; }
    void stop() override { playing = false; }
    bool isPlaying() override { return playing; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return buf; }
    double getCurrentSampleRate() override { return rate; }
    int getCurrentBitDepth() override { return 24; }
    juce::BigInteger getActiveOutputChannels() const override { return outs; }
    juce::BigInteger getActiveInputChannels() const override { return {}; }
    int getOutputLatencyInSamples() override { return 0; }
    int getInputLatencyInSamples() override { return 0; }
    bool hasControlPanel() const override { return false; }
    double rate = 48000; int buf = 256; juce::BigInteger outs; bool opened = false, playing = false;
};
struct FakeType : juce::AudioIODeviceType {
    FakeType() : juce::AudioIODeviceType("Windows Audio") {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames(bool input) const override { return input ? juce::StringArray() : juce::StringArray{"Speakers (Realtek Audio)", "Focusrite USB"}; }
    int getDefaultDeviceIndex(bool) const override { return 0; }
    int getIndexOfDevice(juce::AudioIODevice* d, bool) const override { return d ? getDeviceNames(false).indexOf(d->getName()) : -1; }
    bool hasSeparateInputsAndOutputs() const override { return true; }
    juce::AudioIODevice* createDevice(const juce::String& out, const juce::String&) override {
        return new FakeDevice(out.isEmpty() ? juce::String("Speakers (Realtek Audio)") : out);
    }
};

// --ecrans : chaque écran, en français et en anglais, dans les trois tailles d'écriture (recherche des textes qui se chevauchent)
int ecrans(const juce::File& outDir, bool guide) {
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("Loops Ecrans");
    dir.deleteRecursively();
    struct L { const char* path; double bpm; int bars; };
    const L loops[] = {
        {"Highlife/Ghana Highlife Classic 118bpm.wav", 118, 4}, {"I Love/I Love Ghana Praise 120bpm.wav", 120, 4},
        {"Afrobeat/Afrobeat Lagos 104bpm.wav", 104, 4},         {"Worship/Worship Praise Night 72bpm.wav", 72, 4},
        {"Gospel / Eglise/Un nom de loop vraiment tres long pour voir si le texte deborde 100bpm.wav", 100, 4},
        {"Zben/Zben Kinshasa 140bpm.wav", 140, 4},              {"Coupe-Decale/Coupe-Decale Abidjan 128bpm.wav", 128, 4},
    };
    unsigned seed = 7;
    for (auto& l : loops) writeLoop(dir.getChildFile(juce::String::fromUTF8(l.path)), l.bpm, l.bars, seed++);
    auto f = [&](const char* p) { return dir.getChildFile(juce::String::fromUTF8(p)); };
    if (guide)  // pour le guide : des noms de loops ordinaires
        f("Gospel / Eglise/Un nom de loop vraiment tres long pour voir si le texte deborde 100bpm.wav")
            .moveFileTo(f("Gospel / Eglise/Gospel Sunday Service 100bpm.wav"));
    outDir.createDirectory();
    AfricanLoopsProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000, 512);
    proc.prepareToPlay(48000, 512);
    setParam(proc, ids::syncHost, 0);
    std::atomic<bool> run{true};
    std::thread audio([&] {
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        while (run) {
            proc.processBlock(buf, midi);
            std::this_thread::sleep_for(std::chrono::microseconds(10667));
        }
    });
    juce::AudioDeviceManager dm;  // page SORTIE AUDIO comme dans le logiciel autonome
    if (guide) {
        dm.addAudioDeviceType(std::make_unique<FakeType>());
        dm.setCurrentAudioDeviceType("Windows Audio", true);
        dm.initialiseWithDefaultDevices(0, 2);
        audioout::setProvider([&dm] { return &dm; });
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(AfricanLoopsEditor::kW, AfricanLoopsEditor::kH);
    proc.scanFolderAsync(dir);
    waitFor([&] { return !proc.isScanning(); }, 60000);
    if (auto* styles = findChild<juce::ListBox>(*ed, "styles")) styles->selectRow(1);
    proc.loadLoopAsync(guide ? f("Highlife/Ghana Highlife Classic 118bpm.wav")
                             : f("Gospel / Eglise/Un nom de loop vraiment tres long pour voir si le texte deborde 100bpm.wav"));
    waitFor([&] { return !proc.isLoading(); }, 20000);
    proc.setPlaying(true);
    if (guide) setParam(proc, ids::sendFx, 1);
    pause(800);
    auto* sp = findChild<SettingsPage>(*ed);
    auto* fx = findChild<FxPage>(*ed);
    auto* le = findChild<LoopEditorPage>(*ed);
    auto* live = findChild<SetLivePage>(*ed);
    auto* lic = findChild<LicencePanel>(*ed);
    auto shot = [&](const juce::String& name) {
        pause(250);
        snapshot(*ed, outDir.getChildFile(name + ".png"), guide ? 2.0f : 1.0f);
    };
    auto only = [&](juce::Component* c) {
        for (juce::Component* x : std::initializer_list<juce::Component*>{sp, fx, le, live, lic})
            if (x) x->setVisible(x == c);
        if (c) c->toFront(false);
    };
    for (int size = 0; size < (guide ? 1 : 3); ++size)
        for (auto id : {lang::Fr, lang::En}) {
            ui::setTextSize(size);
            lang::set(id);
            if (sp && sp->onLanguage) sp->onLanguage();
            const juce::String tag = juce::String(size) + (id == lang::Fr ? "_FR_" : "_EN_");
            only(nullptr);
            shot(tag + "01_interface");
            if (live) {
                LiveSet set = LiveSet::starter("Culte du dimanche");
                set.rows[0].pads = {f("Highlife/Ghana Highlife Classic 118bpm.wav").getFullPathName(),
                                    f("Gospel / Eglise/Un nom de loop vraiment tres long pour voir si le texte deborde 100bpm.wav").getFullPathName(),
                                    f("Zben/Zben Kinshasa 140bpm.wav").getFullPathName()};
                if (guide) {
                    set.rows[0].pads[1] = f("I Love/I Love Ghana Praise 120bpm.wav").getFullPathName();
                    set.rows[1].pads = {f("Worship/Worship Praise Night 72bpm.wav").getFullPathName(), f("Afrobeat/Afrobeat Lagos 104bpm.wav").getFullPathName()};
                    set.rows[2].pads = {f("Coupe-Decale/Coupe-Decale Abidjan 128bpm.wav").getFullPathName()};
                }
                live->set() = set;
                only(live);
                shot(tag + "02_set_live");
            }
            if (fx) {
                only(fx);
                for (auto t : {FxPage::Master, FxPage::Send, FxPage::Mod, FxPage::TrackEq, FxPage::Fade}) {
                    fx->show(t);
                    shot(tag + "03_fx_" + juce::String((int)t));
                }
            }
            if (sp) {
                only(sp);
                for (int sct : {0, 7, 1, 2, 3, 4, 6}) {
                    sp->showSection(sct);
                    shot(tag + "04_parametres_" + juce::String(sct));
                }
            }
            if (le) {
                only(le);
                if (le->current() == juce::File()) {
                    le->open(f("Afrobeat/Afrobeat Lagos 104bpm.wav"));
                    waitFor([&] { return !le->busy(); }, 15000);
                }
                le->resized();
                shot(tag + "05_modifier_loop");
            }
            if (lic) {
                only(lic);
                lic->refresh(Licence::get().status());
                lic->resized();
                shot(tag + "06_licence");
            }
            only(nullptr);
        }
    ui::setTextSize(0);
    lang::set(lang::Fr);
    run = false;
    audio.join();
    ed.reset();
    audioout::setProvider(nullptr);
    dir.deleteRecursively();
    return 0;
}

int video(const juce::File& outDir) {
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("Loops JB Praise");
    dir.deleteRecursively();
    struct L { const char* path; double bpm; int bars; };
    const L loops[] = {
        {"Highlife/Ghana Highlife Classic 118bpm.wav", 118, 4}, {"Highlife/Palm Wine Highlife.wav", 112, 4},
        {"I Love/I Love Ghana Praise 120bpm.wav", 120, 4},      {"I Love/I Love Adoration 90bpm.wav", 90, 4},
        {"Afrobeat/Afrobeat Lagos 104bpm.wav", 104, 4},         {"Afrobeat/Afrobeat Praise Party.wav", 102, 4},
        {"Jazz/Jazz Swing Gospel.wav", 132, 4},                 {"Worship/Worship Slow 68bpm.wav", 68, 4},
        {"Worship/Worship Praise Night 72bpm.wav", 72, 4},      {"Zben/Zben Kinshasa 140bpm.wav", 140, 4},
        {"Zben/Zben Seben Fire.wav", 136, 4},                   {"Rumba/Rumba Congolaise Douce 90bpm.wav", 90, 4},
        {"Gospel/Gospel Sunday Service 100bpm.wav", 100, 4},    {"Coupe-Decale/Coupe-Decale Abidjan 128bpm.wav", 128, 4},
        {"Makossa/Makossa Douala Groove 118bpm.wav", 118, 4},   {"Amapiano/Amapiano Log Drum 112bpm.wav", 112, 4},
    };
    unsigned seed = 7;
    for (auto& l : loops) writeLoop(dir.getChildFile(juce::String::fromUTF8(l.path)), l.bpm, l.bars, seed++);
    auto f = [&](const char* p) { return dir.getChildFile(juce::String::fromUTF8(p)); };
    auto frames = outDir.getChildFile("frames");
    frames.deleteRecursively();
    frames.createDirectory();

    lang::set(lang::En);
    AfricanLoopsProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000, 512);
    proc.prepareToPlay(48000, 512);
    setParam(proc, ids::syncHost, 0);
    std::atomic<bool> run{true}, recording{false};
    std::mutex mu;
    std::vector<float> sound;
    std::thread audio([&] {
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        auto next = std::chrono::steady_clock::now();
        while (run) {
            proc.processBlock(buf, midi);
            if (recording) {
                std::lock_guard<std::mutex> lk(mu);
                for (int i = 0; i < 512; ++i) { sound.push_back(buf.getSample(0, i)); sound.push_back(buf.getSample(1, i)); }
            }
            next += std::chrono::microseconds(10667);
            std::this_thread::sleep_until(next);
        }
    });
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(AfricanLoopsEditor::kW, AfricanLoopsEditor::kH);
    pause(300);
    proc.scanFolderAsync(dir);
    waitFor([&] { return !proc.isScanning(); }, 60000);
    pause(300);
    auto* styles = findChild<juce::ListBox>(*ed, "styles");
    auto* list = findChild<juce::ListBox>(*ed, "loops");
    if (styles) styles->selectRow(1);
    proc.loadLoopAsync(f("Highlife/Ghana Highlife Classic 118bpm.wav"));
    waitFor([&] { return !proc.isLoading(); }, 20000);
    pause(500);

    // film : une image toutes les 100 ms (horloge réelle), légendes horodatées
    juce::String concat, captions;
    int n = 0;
    double t0 = 0, lastT = 0;
    juce::File lastFrame;
    auto film = [&](int ms) {
        const double end = juce::Time::getMillisecondCounterHiRes() + ms;
        while (juce::Time::getMillisecondCounterHiRes() < end) {
            const double now = juce::Time::getMillisecondCounterHiRes();
            auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.6f);
            auto out = frames.getChildFile(juce::String::formatted("f%05d.png", n++));
            {
                juce::FileOutputStream os(out);
                juce::PNGImageFormat png;
                png.writeImageToStream(img, os);
            }
            if (lastFrame.exists()) concat << "file '" << lastFrame.getFullPathName() << "'\nduration " << juce::String((now - lastT) / 1000.0, 3) << "\n";
            lastFrame = out;
            lastT = now;
            const double wait = 100 - (juce::Time::getMillisecondCounterHiRes() - now);
            if (wait > 0) pause((int)wait);
        }
    };
    auto caption = [&](const char* text) {
        captions << juce::String((juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0, 2) << "\t" << juce::String::fromUTF8(text) << "\n";
    };
    auto choose = [&](const char* p) {
        proc.chooseLoop(f(p));
    };

    t0 = juce::Time::getMillisecondCounterHiRes();
    lastT = t0;
    recording = true;
    proc.setPlaying(true);
    caption("African Loops Pro - the loop player for church musicians and producers");
    film(4500);
    caption("All kinds of beats from the continent, sorted by style");
    if (styles) styles->scrollToEnsureRowIsOnscreen(styles->getModel()->getNumRows() - 1);
    film(1500);
    choose("Afrobeat/Afrobeat Lagos 104bpm.wav");
    film(2500);
    caption("Switch loops live: no gap, no click, always on the beat");
    choose("Zben/Zben Kinshasa 140bpm.wav");
    film(2500);
    choose("I Love/I Love Ghana Praise 120bpm.wav");
    film(2500);
    caption("Separate drums: kick, snare, hi-hat, djembe, talking drum. Volume, pan, mute, solo");
    if (list) list->scrollToEnsureRowIsOnscreen(0);
    film(4000);

    caption("SET LIVE: prepare your whole service, one click per song");
    if (auto* live = findChild<SetLivePage>(*ed)) {
        LiveSet set = LiveSet::starter("Sunday Service");
        const char* rows[] = {"OPENING", "PRAISE", "WORSHIP", "CLOSING"};
        for (int r = 0; r < 4; ++r) set.rows[(size_t)r].name = rows[r];
        auto fp = [&](const char* p) { return f(p).getFullPathName(); };
        set.rows[0].pads = {fp("Gospel/Gospel Sunday Service 100bpm.wav"), fp("Highlife/Ghana Highlife Classic 118bpm.wav"), fp("Afrobeat/Afrobeat Praise Party.wav")};
        set.rows[1].pads = {fp("I Love/I Love Ghana Praise 120bpm.wav"), fp("Zben/Zben Kinshasa 140bpm.wav"), fp("Zben/Zben Seben Fire.wav"),
                            fp("Coupe-Decale/Coupe-Decale Abidjan 128bpm.wav"), fp("Makossa/Makossa Douala Groove 118bpm.wav")};
        set.rows[2].pads = {fp("Worship/Worship Praise Night 72bpm.wav"), fp("Worship/Worship Slow 68bpm.wav"), fp("I Love/I Love Adoration 90bpm.wav")};
        set.rows[3].pads = {fp("Highlife/Palm Wine Highlife.wav"), fp("Amapiano/Amapiano Log Drum 112bpm.wav"), fp("Rumba/Rumba Congolaise Douce 90bpm.wav")};
        live->set() = set;
        live->setVisible(true);
        live->toFront(false);
        film(1500);
        live->launch(0, 0);
        film(2500);
        live->launch(1, 1);
        film(2500);
        live->launch(2, 0);
        film(3000);
        live->setVisible(false);
    }
    caption("Effects: master, reverb and delay, modulation, EQ per drum, fades");
    if (auto* fx = findChild<FxPage>(*ed)) {
        fx->setVisible(true);
        fx->toFront(false);
        for (auto t : {FxPage::Master, FxPage::Send, FxPage::Mod, FxPage::TrackEq, FxPage::Fade}) {
            fx->show(t);
            film(1300);
        }
        fx->setVisible(false);
    }
    caption("Settings: playback, tempo, library, DAW sync, recording");
    if (auto* sp = findChild<SettingsPage>(*ed)) {
        sp->setVisible(true);
        sp->toFront(false);
        for (int sct : {1, 0, 2, 3, 4}) {
            sp->showSection(sct);
            film(1400);
        }
        sp->setVisible(false);
    }
    caption("Loop editor: your loop is put on the beat automatically");
    if (auto* le = findChild<LoopEditorPage>(*ed)) {
        le->setVisible(true);
        le->toFront(false);
        le->open(f("Afrobeat/Afrobeat Lagos 104bpm.wav"));
        const double o0 = juce::Time::getMillisecondCounterHiRes();
        waitFor([&] { return !le->busy(); }, 15000);
        std::printf("éditeur prêt en %.0f ms (début %.3f s, %.2f BPM)\n", juce::Time::getMillisecondCounterHiRes() - o0, le->startSeconds(), le->tempo());
        film(4500);
        le->setVisible(false);
    }
    caption("Import your own MP3 and WAV loops - Windows, Mac, VST3 and AU");
    choose("Highlife/Ghana Highlife Classic 118bpm.wav");
    film(4000);
    recording = false;
    concat << "file '" << lastFrame.getFullPathName() << "'\nduration 0.1\nfile '" << lastFrame.getFullPathName() << "'\n";
    outDir.getChildFile("frames.txt").replaceWithText(concat);
    outDir.getChildFile("captions.txt").replaceWithText(captions);
    {
        std::lock_guard<std::mutex> lk(mu);
        outDir.getChildFile("sound.f32").replaceWithData(sound.data(), sound.size() * sizeof(float));
    }
    std::printf("%d images, %.1f s\n", n, (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0);
    run = false;
    audio.join();
    ed.reset();
    lang::set(lang::Fr);
    dir.deleteRecursively();
    return 0;
}


// --perf : coût du dessin de l'interface pendant la lecture (écran Retina, ×2). Compare ce que redessine un Mac
// quand il fusionne les zones (un seul grand rectangle) et quand il redessine chaque zone à part.

// --film fr|en : vidéo de présentation avec la vraie bibliothèque (AL_PACK), le vrai son et des légendes
int filmPack(const juce::File& outDir, bool fr) {
    auto* packPath = std::getenv("AL_PACK");
    if (!packPath) { std::printf("AL_PACK manquant\n"); return 1; }
    BuiltInPack::get().useFileForTests(juce::File(juce::String::fromUTF8(packPath)));
    Licence::get().forceForTests(true);
    const auto root = BuiltInPack::get().root();
    auto f = [&](const char* p) { return root.getChildFile(juce::String::fromUTF8(p)); };
    auto frames = outDir.getChildFile("frames");
    frames.deleteRecursively();
    frames.createDirectory();

    lang::set(fr ? lang::Fr : lang::En);
    AfricanLoopsProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000, 512);
    proc.prepareToPlay(48000, 512);
    setParam(proc, ids::syncHost, 0);
    waitFor([&] { return proc.builtInLibrary() != nullptr; }, 20000);
    std::atomic<bool> run{true}, recording{false};
    std::mutex mu;
    std::vector<float> sound;
    std::thread audio([&] {
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        auto next = std::chrono::steady_clock::now();
        while (run) {
            proc.processBlock(buf, midi);
            if (recording) {
                std::lock_guard<std::mutex> lk(mu);
                for (int i = 0; i < 512; ++i) { sound.push_back(buf.getSample(0, i)); sound.push_back(buf.getSample(1, i)); }
            }
            next += std::chrono::microseconds(10667);
            std::this_thread::sleep_until(next);
        }
    });
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(AfricanLoopsEditor::kW, AfricanLoopsEditor::kH);
    pause(800);
    auto* browser = findChild<BrowserPanel>(*ed);

    juce::String concat, captions;
    int n = 0;
    double paintMs = 0;
    // les images sont écrites par d'autres fils pour garder un film fluide
    std::mutex qmu;
    std::deque<std::pair<juce::Image, juce::File>> queue;
    std::atomic<bool> writing{true};
    std::vector<std::thread> writers;
    for (int w = 0; w < 6; ++w)
        writers.emplace_back([&] {
            for (;;) {
                std::pair<juce::Image, juce::File> job;
                {
                    std::lock_guard<std::mutex> lk(qmu);
                    if (queue.empty()) {
                        if (!writing) return;
                    } else {
                        job = queue.front();
                        queue.pop_front();
                    }
                }
                if (job.first.isNull()) { std::this_thread::sleep_for(std::chrono::milliseconds(5)); continue; }
                juce::FileOutputStream os(job.second);
                juce::PNGImageFormat png;
                png.writeImageToStream(job.first, os);
            }
        });
    double t0 = 0, lastT = 0;
    juce::File lastFrame;
    auto film = [&](int ms) {
        const double end = juce::Time::getMillisecondCounterHiRes() + ms;
        while (juce::Time::getMillisecondCounterHiRes() < end) {
            const double now = juce::Time::getMillisecondCounterHiRes();
            const double p0 = juce::Time::getMillisecondCounterHiRes();
            auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.6f);
            paintMs += juce::Time::getMillisecondCounterHiRes() - p0;
            auto out = frames.getChildFile(juce::String::formatted("f%05d.png", n++));
            {
                std::lock_guard<std::mutex> lk(qmu);
                queue.push_back({img, out});
            }
            if (lastFrame != juce::File()) concat << "file '" << lastFrame.getFullPathName() << "'\nduration " << juce::String((now - lastT) / 1000.0, 3) << "\n";
            lastFrame = out;
            lastT = now;
            const double wait = 100 - (juce::Time::getMillisecondCounterHiRes() - now);
            if (wait > 0) pause((int)wait);
        }
    };
    auto caption = [&](const char* en, const char* frText) {
        captions << juce::String((juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0, 2) << "\t" << juce::String::fromUTF8(fr ? frText : en) << "\n";
    };
    auto play = [&](const char* style, const char* p, double bpm, int track = -1) {
        setParam(proc, ids::bpm, (float)bpm);
        if (browser && style) browser->showPackStyle(juce::String::fromUTF8(style));
        if (track < 0) proc.chooseLoop(f(p));
        else proc.loadLoopAsync(f(p), track);
        waitFor([&] { return !proc.isLoading(); }, 10000);
    };

    play("Afro", "Afro/AFRO 105.ogg", 105);
    pause(400);
    t0 = juce::Time::getMillisecondCounterHiRes();
    lastT = t0;
    recording = true;
    proc.setPlaying(true);
    caption("360 African drum loops, ready to play", "360 loops de batterie africaines, prêtes à jouer");
    film(5000);
    caption("Sorted by style: High Life, Coupé-Décalé, Ndombolo, Ghana Praise, Worship…",
            "Rangées par style : High Life, Coupé-Décalé, Ndombolo, Ghana Praise, Worship…");
    play("High Life", "Highlife/Gome Praise 108BPM.ogg", 108);
    film(3800);
    play("Coupé-Décalé", "Coupé-Décalé/Couper decaler drumloop.ogg", 132);
    film(3800);
    caption("Always on the beat: switch loops live, with no gap", "Toujours sur le temps : changez de loop en direct, sans coupure");
    play("Ndombolo & Seben", "Ndombolo & Seben/NDOMBOLO DRUM LOOP 120BPM.ogg", 120);
    film(3800);
    play("Ghana Praise", "Ghana Praise/GHANAIAN PRAISE GROOVE 134 BPM.ogg", 134);
    film(3800);
    play("Agbadja", "Agbadja/AGBADJA LOOPS 133.ogg", 133);
    film(3800);
    caption("Set the tempo you want, without changing the sound", "Réglez le tempo que vous voulez, sans changer le son");
    play("Worship", "Worship/Ballad worship 80 BPM.ogg", 80);
    film(2500);
    setParam(proc, ids::bpm, 72.0f);
    film(2500);
    caption("8-track mixer: play several loops together", "Mixer 8 pistes : jouez plusieurs loops ensemble");
    play("High Life", "Highlife/Gome Tempo 110.ogg", 110);
    film(1800);
    play("Perc", "Percussions/Congas Tempo 110.ogg", 110, 1);
    film(1800);
    play(nullptr, "Percussions/Maracas Tempo 110.ogg", 110, 2);
    film(3000);
    caption("Pro effects: EQ, compressor, reverb, echo, fades", "Effets pro : égaliseur, compresseur, réverbération, écho, fades");
    if (auto* fx = findChild<FxPage>(*ed)) {
        fx->setVisible(true);
        fx->toFront(false);
        for (auto t : {FxPage::Master, FxPage::Send, FxPage::Mod, FxPage::Fade}) {
            fx->show(t);
            film(1400);
        }
        fx->setVisible(false);
    }
    for (int t = 1; t < 8; ++t) proc.clearTrack(t);
    caption("SET LIVE: prepare your whole service, one click per song", "SET LIVE : préparez tout votre culte, un clic par chant");
    if (auto* live = findChild<SetLivePage>(*ed)) {
        LiveSet set = LiveSet::starter(fr ? "Culte du dimanche" : "Sunday Service");
        while (set.rows.size() < 4) set.rows.push_back({});
        const char* rows[] = {"INTRO", "PRAISE", "WORSHIP", "OUT"};
        for (int r = 0; r < 4; ++r) set.rows[(size_t)r].name = rows[r];
        auto fp = [&](const char* p) { return f(p).getFullPathName(); };
        set.rows[0].pads = {fp("Afro/AFRO 105.ogg"), fp("Highlife/Gome Praise 108BPM.ogg"), fp("Ndombolo & Seben/Seben Drum Loop 104bpm.ogg")};
        set.rows[1].pads = {fp("Ghana Praise/GHANAIAN PRAISE GROOVE 134 BPM.ogg"), fp("Coupé-Décalé/Couper decaler drumloop.ogg"),
                            fp("Afro Praise/Beat ivoirien louange.ogg"), fp("Agbadja/AGBADJA LOOPS 133.ogg"), fp("Afro Praise/African Praise 127BPM.ogg")};
        set.rows[2].pads = {fp("Worship/Ballad worship 80 BPM.ogg"), fp("Agbadja/Agbara Olorun po 109BPM.ogg")};
        set.rows[3].pads = {fp("Highlife/Gome Tempo 110.ogg"), fp("Ndombolo & Seben/NDOMBOLO DRUM LOOP 120BPM.ogg")};
        live->set() = set;
        live->setVisible(true);
        live->toFront(false);
        setParam(proc, ids::bpm, 128.0f);
        film(1200);
        live->launch(1, 0);
        film(3000);
        live->launch(1, 2);
        film(3000);
        live->setVisible(false);
    }
    caption("Add your own loops • Windows, Mac, VST3 and AU", "Ajoutez vos propres loops • Windows, Mac, VST3 et AU");
    play("Afro", "Afro/AFRO 105.ogg", 105);
    film(4500);
    recording = false;
    writing = false;
    for (auto& w : writers) w.join();
    std::printf("dessin moyen : %.0f ms\n", paintMs / juce::jmax(1, n));
    concat << "file '" << lastFrame.getFullPathName() << "'\nduration 0.1\nfile '" << lastFrame.getFullPathName() << "'\n";
    outDir.getChildFile("frames.txt").replaceWithText(concat);
    outDir.getChildFile("captions.txt").replaceWithText(captions);
    {
        std::lock_guard<std::mutex> lk(mu);
        outDir.getChildFile("sound.f32").replaceWithData(sound.data(), sound.size() * sizeof(float));
    }
    std::printf("%d images, %.1f s\n", n, (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0);
    run = false;
    audio.join();
    ed.reset();
    lang::set(lang::Fr);
    return 0;
}

int perf() {
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("Loops Perf");
    dir.deleteRecursively();
    writeLoop(dir.getChildFile("Afrobeat/Afrobeat Lagos 104bpm.wav"), 104, 4, 7);
    AfricanLoopsProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000, 512);
    proc.prepareToPlay(48000, 512);
    setParam(proc, ids::syncHost, 0);
    std::atomic<bool> run{true};
    std::thread audio([&] {
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        auto next = std::chrono::steady_clock::now();
        while (run) {
            proc.processBlock(buf, midi);
            next += std::chrono::microseconds(10667);
            std::this_thread::sleep_until(next);
        }
    });
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(AfricanLoopsEditor::kW, AfricanLoopsEditor::kH);
    proc.scanFolderAsync(dir);
    waitFor([&] { return !proc.isScanning(); }, 60000);
    proc.loadLoopAsync(dir.getChildFile("Afrobeat/Afrobeat Lagos 104bpm.wav"));
    waitFor([&] { return !proc.isLoading(); }, 20000);
    proc.setPlaying(true);
    pause(800);
    auto* wave = findChild<WaveformView>(*ed);
    std::vector<juce::Rectangle<int>> zones;
    if (wave) zones.push_back(ed->getLocalArea(wave, wave->getLocalBounds()));
    zones.push_back(juce::Rectangle<int>(34 + 830, 92, 300, 280));  // vumètres
    std::function<void(juce::Component&)> strips = [&](juce::Component& c) {
        for (auto* ch : c.getChildren()) {
            if (auto* s = dynamic_cast<ChannelStrip*>(ch)) zones.push_back(ed->getLocalArea(s, juce::Rectangle<int>(52, 126, 14, 162)));
            strips(*ch);
        }
    };
    strips(*ed);
    juce::Rectangle<int> uni;
    for (auto& z : zones) uni = uni.isEmpty() ? z : uni.getUnion(z);
    juce::Image img(juce::Image::ARGB, ed->getWidth() * 2, ed->getHeight() * 2, true);
    auto paintRect = [&](juce::Rectangle<int> r) {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::scale(2));
        g.reduceClipRegion(r);
        ed->paintEntireComponent(g, true);
    };
    auto timeIt = [&](auto fn) {
        for (int i = 0; i < 3; ++i) fn();
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 30; ++i) fn();
        return (juce::Time::getMillisecondCounterHiRes() - t0) / 30;
    };
    const double full = timeIt([&] { paintRect(ed->getLocalBounds()); });
    const double merged = timeIt([&] { paintRect(uni); });
    const double sep = timeIt([&] { for (auto& z : zones) paintRect(z); });
    std::printf("zones redessinées pendant la lecture : %d\n", (int)zones.size());
    std::printf("fenêtre entière      : %.2f ms\n", full);
    std::printf("zones fusionnées (Mac par défaut) : %.2f ms  (%d x %d)\n", merged, uni.getWidth(), uni.getHeight());
    std::printf("zones séparées       : %.2f ms\n", sep);
    for (auto& z : zones) std::printf("   zone %d,%d %dx%d : %.2f ms\n", z.getX(), z.getY(), z.getWidth(), z.getHeight(), timeIt([&] { paintRect(z); }));
    run = false;
    audio.join();
    proc.setPlaying(false);
    ed.reset();
    return 0;
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    Licence::get().forceForTests(true);
    const juce::File shots = argc > 1 ? juce::File(argv[1]) : juce::File::getCurrentWorkingDirectory();
    shots.createDirectory();
    if (argc > 2 && juce::String(argv[2]) == "--presentation") return presentation(shots);
    if (argc > 2 && juce::String(argv[2]) == "--audit") return audit(shots);
    if (argc > 2 && juce::String(argv[2]) == "--video") return video(shots);
    if (argc > 3 && juce::String(argv[2]) == "--film") return filmPack(shots, juce::String(argv[3]) == "fr");
    if (argc > 2 && juce::String(argv[2]) == "--perf") return perf();
    if (argc > 2 && juce::String(argv[2]) == "--ecrans") return ecrans(shots, argc > 3 && juce::String(argv[3]) == "guide");
    if (argc > 3 && juce::String(argv[2]) == "--lecture") return lecture(shots, juce::File(juce::String::fromUTF8(argv[3])));

    // un dossier de loops comme celui d'un musicien
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("Mes Loops");
    dir.deleteRecursively();
    struct L { const char* path; double bpm; int bars; };
    const L loops[] = {
        {"Worship/Praise Night 72bpm.wav", 72, 4},       {"Worship/Adoration Groove.wav", 68, 4},
        {"Worship/Louange Live Drums.wav", 76, 4},       {"Worship/Holy Spirit Shaker.wav", 70, 2},
        {"Worship/Worship Slow 64bpm.wav", 64, 4},       {"Rumba/Kinshasa Soft 90bpm.wav", 90, 4},
        {"Rumba/Sebene Groove.wav", 84, 4},          {"Rumba/Rumba Kongo.wav", 88, 2},
        {"Afrobeats/Lagos Street 104bpm.wav", 104, 4},   {"Afrobeats/Naija Bounce.wav", 108, 4},
        {"Afrobeats/Accra Highlife Mix.wav", 112, 4},    {"Gospel/Gospel Choir Drums.wav", 96, 4},
        {"Gospel/Sunday Service 100bpm.wav", 100, 4},    {"Coupe-Decale/Abidjan Night.wav", 124, 4},
        {"Coupe-Decale/Decale Chic 128bpm.wav", 128, 4}, {"Amapiano/Log Drum Soweto 112bpm.wav", 112, 4},
        {"amapiano_private_school.wav", 113, 4},         {"makossa_douala_groove.wav", 118, 4},
        {"Ndombolo Fire 95bpm.wav", 95, 2},              {"Church Shout 80bpm.wav", 80, 2},
        // packs téléchargés, rangés n'importe comment : chaque loop va à sa place
        {"Packs/Neo Soul Keys Vol 2/Drums/Neo Groove 01.wav", 84, 2}, {"Packs/Jazz Brushes/WAV/Brush Swing.wav", 110, 2},
        {"Packs/RnB Grooves 2024/90 bpm/Slow Jam.wav", 90, 2},        {"Packs/6-8 Worship/Kit 1/Ternaire Louange.wav", 66, 2},
        {"Packs/iLive/Loops/Live Groove.wav", 100, 2},                {"Packs/Afrobeat Pack/Loops/Lagos Perc.wav", 106, 2},
    };
    unsigned seed = 1;
    for (auto& l : loops) writeLoop(dir.getChildFile(juce::String::fromUTF8(l.path)), l.bpm, l.bars, seed++);
    // quelques copies pour que l'analyse se voie à l'écran
    for (int i = 1; i <= 16; ++i)
        writeLoop(dir.getChildFile("Worship/Archives/Praise " + juce::String(i).paddedLeft('0', 2) + ".wav"), 70 + i, 4, seed++);

    AfricanLoopsProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000, 512);
    proc.prepareToPlay(48000, 512);
    setParam(proc, ids::syncHost, 0);
    std::atomic<bool> run{true};
    std::thread audio([&] {  // fil audio comme dans un logiciel de musique
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        while (run) {
            proc.processBlock(buf, midi);
            std::this_thread::sleep_for(std::chrono::microseconds(10667));
        }
    });

    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(AfricanLoopsEditor::kW, AfricanLoopsEditor::kH);
    pause(300);

    // 1. l'interface au démarrage
    snapshot(*ed, shots.getChildFile("01_interface_au_demarrage.png"));

    // 2. on choisit le dossier « Mes Loops » : l'analyse commence
    proc.scanFolderAsync(dir);
    waitFor([&] { int d, n; proc.scanProgress(d, n); return n > 0 && d >= n / 3; }, 30000);
    pause(60);
    snapshot(*ed, shots.getChildFile("02_analyse_du_dossier.png"));

    // 3. analyse terminée : les loops sont rangées par style
    waitFor([&] { return !proc.isScanning(); }, 60000);
    pause(300);
    snapshot(*ed, shots.getChildFile("03_loops_rangees_par_style.png"));

    auto* styles = findChild<juce::ListBox>(*ed, "styles");
    auto* list = findChild<juce::ListBox>(*ed, "loops");
    // la suite de la liste des styles (packs rangés à leur place)
    if (styles) {
        styles->scrollToEnsureRowIsOnscreen(styles->getModel()->getNumRows() - 1);
        pause(200);
        snapshot(*ed, shots.getChildFile("03b_suite_des_styles.png"));
        styles->scrollToEnsureRowIsOnscreen(0);
    }
    auto selectStyle = [&](const juce::String& name) {
        auto lib = proc.library();
        auto cats = lib->categories();
        for (size_t i = 0; i < cats.size(); ++i)
            if (juce::String::fromUTF8(cats[i].name.c_str()) == name) styles->selectRow((int)i + 1);
        pause(200);
    };

    // 4. on clique sur le style « Worship »
    selectStyle("Worship");
    snapshot(*ed, shots.getChildFile("04_style_worship.png"));

    // 5. on clique sur une loop : analyse, séparation, lecture
    proc.loadLoopAsync(dir.getChildFile("Worship/Praise Night 72bpm.wav"));
    waitFor([&] { return !proc.isLoading(); }, 20000);
    setParam(proc, ids::bpm, 72);
    proc.setPlaying(true);
    pause(200);
    list->repaint();
    pause(2600);
    snapshot(*ed, shots.getChildFile("05_loop_en_lecture.png"));

    // 6. on coupe une percussion (M) et on écoute une piste seule (S)
    setParam(proc, ids::mute(2), 1);
    setParam(proc, ids::gain(3), 0.6f);
    setParam(proc, ids::pan(3), -0.4f);
    pause(1500);
    snapshot(*ed, shots.getChildFile("06_mixer_mute_volume_pan.png"));

    // 7. style « Rumba », une autre loop, tempo changé et effets
    setParam(proc, ids::mute(2), 0);
    setParam(proc, ids::gain(3), 1);
    setParam(proc, ids::pan(3), 0);
    selectStyle("Rumba");
    proc.loadLoopAsync(dir.getChildFile("Rumba/Kinshasa Soft 90bpm.wav"));
    waitFor([&] { return !proc.isLoading(); }, 20000);
    setParam(proc, ids::bpm, 96);
    setParam(proc, ids::sendFx, 1);
    setParam(proc, ids::warmth, 0.5f);
    setParam(proc, ids::metronome, 1);
    pause(2200);
    snapshot(*ed, shots.getChildFile("07_style_rumba_tempo_96.png"));

    // 8. recherche dans toute la bibliothèque
    selectStyle(juce::String::fromUTF8("Toutes les loops"));
    styles->selectRow(0);
    if (auto* search = findChild<juce::TextEditor>(*ed)) search->setText("groove", true);
    pause(400);
    snapshot(*ed, shots.getChildFile("08_recherche_groove.png"));

    // 9. SET LIVE : un culte préparé, rangée par rangée ; un clic, la loop part sur le temps
    if (auto* search = findChild<juce::TextEditor>(*ed)) search->setText({}, true);
    setParam(proc, ids::metronome, 0);
    setParam(proc, ids::sendFx, 0);
    if (auto* live = findChild<SetLivePage>(*ed)) {
        auto f = [&](const char* p) { return dir.getChildFile(juce::String::fromUTF8(p)).getFullPathName(); };
        LiveSet set = LiveSet::starter(juce::String::fromUTF8("Culte du dimanche"));
        set.rows[0].name = juce::String::fromUTF8("ENTRÉE");
        set.rows[0].pads = {f("Gospel/Sunday Service 100bpm.wav"), f("Afrobeats/Accra Highlife Mix.wav"), f("Packs/iLive/Loops/Live Groove.wav")};
        set.rows[1].name = "LOUANGE";
        set.rows[1].pads = {f("Rumba/Sebene Groove.wav"), f("Rumba/Kinshasa Soft 90bpm.wav"), f("Coupe-Decale/Decale Chic 128bpm.wav"),
                            f("Afrobeats/Lagos Street 104bpm.wav"), f("makossa_douala_groove.wav")};
        set.rows[2].name = "ADORATION";
        set.rows[2].pads = {f("Worship/Praise Night 72bpm.wav"), f("Worship/Adoration Groove.wav"), f("Packs/6-8 Worship/Kit 1/Ternaire Louange.wav"),
                            f("Worship/Worship Slow 64bpm.wav")};
        set.rows[3].name = "SORTIE";
        set.rows[3].pads = {f("Gospel/Gospel Choir Drums.wav"), f("Afrobeats/Naija Bounce.wav")};
        live->set() = set;
        live->setVisible(true);
        live->toFront(false);
        live->launch(1, 0);
        waitFor([&] { return proc.current() && proc.current()->file.getFileName() == "Sebene Groove.wav" && !proc.switchPending(); }, 15000);
        pause(1800);
        snapshot(*ed, shots.getChildFile("09_set_live.png"));
        snapshot(*ed, shots.getChildFile("pub_set_live_HD.png"), 2.0f);
        live->setVisible(false);
    }

    // 10. l'interface complète pour la présentation : toute la bibliothèque, une loop en lecture, effets
    styles->selectRow(1);  // « Toutes les loops »
    pause(200);
    setParam(proc, ids::sendFx, 1);
    setParam(proc, ids::warmth, 0.35f);
    list->repaint();
    pause(1800);
    snapshot(*ed, shots.getChildFile("10_interface_complete.png"));
    snapshot(*ed, shots.getChildFile("pub_interface_HD.png"), 2.0f);

    // mesure : coût d'un rafraîchissement complet de l'interface (100 fois)
    {
        juce::Image img(juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true);
        auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 100; ++i) {
            juce::Graphics g(img);
            ed->paintEntireComponent(g, true);
        }
        std::printf("interface complète : %.1f ms par image\n", (juce::Time::getMillisecondCounterHiRes() - t0) / 100);
        auto* wave = findChild<WaveformView>(*ed);
        t0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 300; ++i) {
            juce::Graphics g(img);
            g.reduceClipRegion(wave->getScreenBounds() - ed->getScreenPosition());
            ed->paintEntireComponent(g, true);
        }
        std::printf("forme d'onde (rafraîchie pendant la lecture) : %.2f ms\n", (juce::Time::getMillisecondCounterHiRes() - t0) / 300);
    }
    run = false;
    audio.join();
    ed.reset();
    dir.deleteRecursively();
    return 0;
}
