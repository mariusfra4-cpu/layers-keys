// Visite guidée : pilote la vraie application étape par étape et photographie
// chaque écran (interface vide, analyse d'un dossier, loops rangées, lecture…).
#include "TestLoops.h"
#include "../Licence.h"
#include "../SetLive.h"
#include "../Lang.h"

#include <atomic>
#include <cstdio>
#include <thread>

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

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    Licence::get().forceForTests(true);
    const juce::File shots = argc > 1 ? juce::File(argv[1]) : juce::File::getCurrentWorkingDirectory();
    shots.createDirectory();
    if (argc > 2 && juce::String(argv[2]) == "--presentation") return presentation(shots);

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
