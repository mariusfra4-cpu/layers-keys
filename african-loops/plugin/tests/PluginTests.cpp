// Tests du plugin complet, comme dans un vrai logiciel de musique : un fil
// audio qui tourne sans arrêt, l'interface ouverte, des loops chargées
// pendant la lecture, la sauvegarde du projet, le glisser-déposer…
#include "TestLoops.h"
#include "../Lang.h"
#include "../Licence.h"
#include "../BuiltIn.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <cstdlib>
#include <cstdio>
#include <random>
#include <thread>


static int failures = 0;
#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            ++failures;                                           \
            std::printf("ÉCHEC ligne %d : ", __LINE__);           \
            std::printf(__VA_ARGS__);                             \
            std::printf("\n");                                    \
        }                                                         \
    } while (0)

// Fil audio qui tourne comme celui d'un logiciel de musique.
struct AudioThread {
    AfricanLoopsProcessor& p;
    int block;
    std::atomic<bool> run{true};
    std::atomic<double> energy{0};
    std::atomic<int> bad{0}, blocks{0};
    std::atomic<float> maxAbs{0};
    std::thread th;
    AudioThread(AfricanLoopsProcessor& proc, int b) : p(proc), block(b) {
        th = std::thread([this] {
            juce::AudioBuffer<float> buf(2, block);
            juce::MidiBuffer midi;
            while (run) {
                p.processBlock(buf, midi);
                double e = 0;
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < block; ++i) {
                        float v = buf.getSample(c, i);
                        if (!std::isfinite(v) || std::abs(v) > 4) ++bad;
                        if (std::abs(v) > maxAbs) maxAbs = std::abs(v);
                        e += v * v;
                    }
                energy = energy + e;
                ++blocks;
                std::this_thread::sleep_for(std::chrono::microseconds(300));
            }
        });
    }
    ~AudioThread() { run = false; th.join(); }
    double take() { double e = energy; energy = 0; return e; }
};

static void setParam(AfricanLoopsProcessor& p, const juce::String& id, float plain) {
    auto* prm = p.params.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(plain));
}

static void snapshot(juce::Component& c, const juce::File& out) {
    auto img = c.createComponentSnapshot(c.getLocalBounds(), true, 1.0f);
    juce::PNGImageFormat png;
    out.deleteFile();
    juce::FileOutputStream os(out);
    if (os.openedOk()) png.writeImageToStream(img, os);
}

struct BrowserProbe {
    static BrowserPanel& browser(AfricanLoopsEditor& e) { return e.browser; }
    static juce::ListBox& loops(BrowserPanel& b) { return b.loopList; }
    static juce::ListBox& cats(BrowserPanel& b) { return b.catList; }
};

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    Licence::get().forceForTests(true);  // les tests du son tournent comme avec une licence
    // AL_LANGUE=en : toute la série de captures dans une autre langue (vérification des traductions)
    const lang::Id langBefore = lang::current();
    if (auto* l = std::getenv("AL_LANGUE")) {
        const juce::String s(l);
        lang::set(s == "en" ? lang::En : s == "es" ? lang::Es : s == "pt" ? lang::Pt : lang::Fr);
    }
    const juce::File shots = argc > 1 ? juce::File(argv[1]) : juce::File::getCurrentWorkingDirectory();
    {  // on part d'une machine neuve : pas de dernière session (un nouveau projet la reprendrait)
        const auto app = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("African Loops");
        app.getChildFile("derniere_session.xml").deleteFile();
        app.getChildFile("dernier_dossier.txt").deleteFile();
    }
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("al-plugin-test-" + juce::String(juce::Random::getSystemRandom().nextInt(1 << 30)));
    writeLoop(dir.getChildFile("Worship/Praise Drums.wav"), 72, 4, 1);
    writeLoop(dir.getChildFile("Worship/Adoration Groove.wav"), 88, 2, 2);
    writeLoop(dir.getChildFile("I Love/Soft Groove 96bpm.wav"), 96, 4, 3);
    writeLoop(dir.getChildFile("Afrobeats/Lagos Street.wav"), 104, 4, 4);
    writeLoop(dir.getChildFile("coupe-decale groove.wav"), 128, 4, 5);
    dir.getChildFile("I Love/abime.wav").replaceWithText("pas un vrai fichier audio");
    // petits fichiers cachés créés par les Mac : ignorés, jamais « illisibles »
    dir.getChildFile("Worship/._Praise Drums.wav").replaceWithText("Mac OS X        ATTR");
    dir.getChildFile("__MACOSX/Worship/._Praise Drums.wav").create();

    {
        auto proc = std::make_unique<AfricanLoopsProcessor>();
        proc->setPlayConfigDetails(0, 2, 48000, 512);
        proc->prepareToPlay(48000, 512);
        auto audio = std::make_unique<AudioThread>(*proc, 512);

        std::unique_ptr<juce::AudioProcessorEditor> ed(proc->createEditor());
        ed->setSize(AfricanLoopsEditor::kW, AfricanLoopsEditor::kH);
        snapshot(*ed, shots.getChildFile("01_accueil.png"));
        // la case de recherche ne prend pas le clavier toute seule : la barre d'espace reste Play / Stop
        {
            SearchBox* sb = nullptr;
            std::function<void(juce::Component&)> find = [&](juce::Component& c) {
                for (auto* ch : c.getChildren()) {
                    if (auto* x = dynamic_cast<SearchBox*>(ch)) sb = x;
                    find(*ch);
                }
            };
            find(*ed);
            CHECK(sb && !sb->getWantsKeyboardFocus(), "la recherche prend le clavier toute seule");
            if (sb) {
                CHECK(!sb->keyPressed(juce::KeyPress(juce::KeyPress::spaceKey)), "espace dans la recherche vide : pas de Play / Stop");
                CHECK(sb->getText().isEmpty(), "espace tapé dans la recherche");
            }
        }

        // 1. bibliothèque : analyse du dossier pendant que le son tourne
        proc->scanFolderAsync(dir);
        CHECK(waitFor([&] { return !proc->isScanning() && proc->library(); }, 60000), "analyse du dossier trop longue");
        auto lib = proc->library();
        CHECK(lib && lib->entries.size() == 6, "%d loops dans la bibliothèque", lib ? (int)lib->entries.size() : -1);
        int broken = 0;
        if (lib)
            for (auto& e : lib->entries) {
                if (!e.error.empty()) ++broken;
                if (e.path == "I Love/Soft Groove 96bpm.wav") CHECK(e.category == "I Love" && e.info.tempo.bpm == 96, "I Love : %s %.2f", e.category.c_str(), e.info.tempo.bpm);
                if (e.path == "Worship/Praise Drums.wav") CHECK(std::abs(e.info.tempo.bpm - 72) < 0.01, "Praise : %.2f BPM", e.info.tempo.bpm);
            }
        CHECK(broken == 1, "le fichier abîmé n'est pas signalé (%d)", broken);

        // 1 bis. supprimer un style : ses loops vont dans « Non classés », rien n'est effacé
        proc->removeCategory("I Love");
        lib = proc->library();
        int nonClasses = 0;
        for (auto& e : lib->entries) {
            CHECK(e.category != "I Love", "style supprimé encore présent");
            if (e.category == kUncategorized) ++nonClasses;
        }
        CHECK(nonClasses >= 2, "les loops du style supprimé ne sont pas dans Non classés");
        CHECK(dir.getChildFile("I Love/Soft Groove 96bpm.wav").existsAsFile(), "un fichier a été effacé !");

        // 2. charger une loop et la jouer
        proc->loadLoopAsync(dir.getChildFile("Worship/Praise Drums.wav"));
        CHECK(waitFor([&] { return !proc->isLoading() && proc->current(); }, 20000), "chargement trop long");
        // la loop entière, telle quelle, sur la tranche choisie (pas de découpage en percussions)
        auto cur = proc->current();
        CHECK(cur && cur->stems.size() == 1 && proc->currentOf(0) == cur, "%d pistes", cur ? (int)cur->stems.size() : -1);
        CHECK(proc->params.getRawParameterValue(ids::presetBpm)->load() < 0.5f, "ORIGINAL doit être éteint par défaut (le tempo ne change pas avec la loop)");
        {  // charger une autre loop ne change pas le tempo choisi
            const float before = proc->params.getRawParameterValue(ids::bpm)->load();
            const double shown = proc->displayedBPM();
            CHECK(std::abs(shown - before) < 0.5, "tempo affiché %.2f au lieu du tempo choisi %.2f", shown, before);
        }
        setParam(*proc, ids::presetBpm, 1);  // suite du test : ORIGINAL allumé à la main

        // 2 bis. signature automatique : une loop en 6/8 met la signature en 6/8, une loop en 4/4 la remet en 4/4
        {
            const auto f68 = dir.getParentDirectory().getChildFile("mesures").getChildFile("Gospel Shout.wav");
            f68.getParentDirectory().createDirectory();
            auto b = encodeWAV(drums68(64, 4), 0, 0);
            f68.replaceWithData(b.data(), b.size());
            auto sig = [&] { return (int)proc->params.getRawParameterValue(ids::signature)->load(); };
            CHECK(sig() == 0, "signature de départ : %d", sig());
            proc->loadLoopAsync(f68);
            CHECK(waitFor([&] { return !proc->isLoading() && proc->current() && proc->current()->file == f68 && sig() == 2; }, 20000),
                  "loop en 6/8 : la signature reste sur %d (mesure reconnue : %d)", sig(), proc->current() ? proc->current()->info.meter : -1);
            proc->loadLoopAsync(dir.getChildFile("Worship/Praise Drums.wav"));
            CHECK(waitFor([&] { return !proc->isLoading() && proc->current() && proc->current()->file != f68 && sig() == 0; }, 20000),
                  "retour à une loop en 4/4 : la signature reste sur %d", sig());
            waitFor([&] { return proc->current() && proc->current()->stems.size() >= 3; }, 10000);
            std::printf("signature automatique : 6/8 puis 4/4, OK\n");
        }
        setParam(*proc, ids::syncHost, 0);
        waitFor([] { return false; }, 100);
        CHECK(std::abs(proc->displayedBPM() - 72) < 0.01, "la loop ne joue pas à son tempo : %.2f", proc->displayedBPM());
        setParam(*proc, ids::presetBpm, 0);
        setParam(*proc, ids::bpm, 72);
        proc->setPlaying(true);
        waitFor([] { return false; }, 400);
        audio->take();
        waitFor([] { return false; }, 400);
        CHECK(audio->take() > 1, "pas de son à la lecture");
        snapshot(*ed, shots.getChildFile("02_lecture.png"));

        // 3. tout couper → silence ; solo d'une piste → seulement elle
        for (int i = 0; i < kNumTracks; ++i) setParam(*proc, ids::mute(i), 1);
        waitFor([] { return false; }, 300);
        audio->take();
        waitFor([] { return false; }, 300);
        CHECK(audio->take() < 1e-9, "son entendu alors que tout est coupé");
        for (int i = 0; i < kNumTracks; ++i) setParam(*proc, ids::mute(i), 0);
        setParam(*proc, ids::mute(4), 1);
        setParam(*proc, ids::solo(1), 1);
        waitFor([] { return false; }, 200);
        snapshot(*ed, shots.getChildFile("03_mute_solo.png"));
        setParam(*proc, ids::solo(1), 0);
        setParam(*proc, ids::mute(4), 0);

        // 4. tous les effets, filtres, Double/Half, métronome : jamais de son invalide
        for (auto id : {ids::masterFx, ids::sendFx, ids::modFx, ids::metronome, ids::mono}) setParam(*proc, id, 1);
        setParam(*proc, ids::lp, 0.4f);
        setParam(*proc, ids::hp, 0.3f);
        setParam(*proc, ids::warmth, 0.8f);
        for (float feel : {1.f, 2.f, 0.f}) {
            setParam(*proc, ids::feel, feel);
            waitFor([] { return false; }, 250);
        }
        for (float bpm : {60.f, 140.f, 200.f, 90.f}) {
            setParam(*proc, ids::bpm, bpm);
            waitFor([] { return false; }, 150);
        }
        CHECK(audio->bad == 0, "%d échantillons invalides", audio->bad.load());
        // tout à fond : volume master 100 % (le maximum), pistes à +3 dB, effets, chaleur → jamais au-dessus de 0 dB
        setParam(*proc, ids::master, 1.0f);
        for (int i = 0; i < kNumTracks; ++i) setParam(*proc, ids::gain(i), 1.5f);
        setParam(*proc, ids::lp, 1);
        setParam(*proc, ids::hp, 0);
        waitFor([] { return false; }, 300);
        audio->maxAbs = 0;
        waitFor([] { return false; }, 800);
        CHECK(audio->maxAbs.load() <= 0.9661f, "le son dépasse le maximum : crête %.3f", audio->maxAbs.load());
        setParam(*proc, ids::master, 1);
        for (int i = 0; i < kNumTracks; ++i) setParam(*proc, ids::gain(i), 1);
        for (auto id : {ids::masterFx, ids::sendFx, ids::modFx, ids::metronome, ids::mono}) setParam(*proc, id, 0);
        setParam(*proc, ids::lp, 1);
        setParam(*proc, ids::hp, 0);
        setParam(*proc, ids::warmth, 0);

        // 4 bis. clic sur une loop déjà analysée avec le dossier : elle doit jouer tout de suite
        {
            auto t0 = juce::Time::getMillisecondCounterHiRes();
            proc->loadLoopAsync(dir.getChildFile("Afrobeats/Lagos Street.wav"));
            waitForFast([&] { return !proc->isLoading(); }, 5000);
            const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
            std::printf("chargement d'une loop analysée : %.0f ms\n", ms);
#ifdef NDEBUG
            CHECK(ms < 250, "trop lent : %.0f ms", ms);
#else
            CHECK(ms < 8000, "trop lent : %.0f ms (version de mise au point, plus lente)", ms);
#endif
            CHECK(proc->current() && proc->current()->file.getFileName() == "Lagos Street.wav", "mauvaise loop");
        }

        // 5. changer de loop pendant la lecture, très vite (comme avec les flèches)
        for (auto name : {"Worship/Adoration Groove.wav", "Afrobeats/Lagos Street.wav", "coupe-decale groove.wav", "I Love/Soft Groove 96bpm.wav"})
            proc->loadLoopAsync(dir.getChildFile(name));
        CHECK(waitFor([&] { return !proc->isLoading(); }, 20000), "chargements en rafale bloqués");
        cur = proc->current();
        CHECK(cur && cur->file.getFileName() == "Soft Groove 96bpm.wav", "la dernière loop choisie n'est pas celle jouée : %s",
              cur ? cur->file.getFileName().toRawUTF8() : "-");
        proc->loadLoopAsync(dir.getChildFile("I Love/abime.wav"));
        waitFor([&] { return !proc->isLoading(); }, 5000);
        CHECK(proc->loadError().isNotEmpty() && proc->current() == cur, "fichier abîmé mal géré");

        // 5 bis. favoris, nouveaux styles, import
        proc->setFavorite("Afrobeats/Lagos Street.wav", true);
        CHECK(proc->library()->favoriteCount() == 1, "favori non enregistré");
        CHECK(proc->addStyle("Makossa") && proc->styleFolder("Makossa").isDirectory(), "nouveau style non créé");
        CHECK(!proc->addStyle("Makossa"), "style en double accepté");
        {
            auto lib2 = proc->library();
            bool seen = false;
            for (auto& c : lib2->categories()) seen |= c.name == "Makossa";
            CHECK(seen, "le style vide n'apparaît pas");
        }
        {
            auto ext = dir.getSiblingFile(dir.getFileName() + "-import");
            writeLoop(ext.getChildFile("Douala Night.wav"), 118, 4, 9);
            CHECK(proc->importLoops({ext.getChildFile("Douala Night.wav")}, "Makossa") == 1, "import refusé");
            CHECK(waitFor([&] {
                      auto l = proc->library();
                      if (proc->isScanning() || !l) return false;
                      for (auto& e : l->entries)
                          if (e.category == "Makossa" && e.error.empty()) return true;
                      return false;
                  }, 20000),
                  "la loop importée n'est pas rangée dans son style");
            CHECK(ext.getChildFile("Douala Night.wav").existsAsFile(), "l'original importé a été déplacé");
            ext.deleteRecursively();
        }
        CHECK(proc->library()->favoriteCount() == 1, "favori perdu après l'analyse");
        for (auto& c : proc->library()->categories()) CHECK(c.name != "I Love", "le style supprimé est revenu après l'analyse");

        // 5 ter. toute la page des effets à fond : jamais de son invalide ni trop fort
        proc->loadLoopAsync(dir.getChildFile("Afrobeats/Lagos Street.wav"));
        waitFor([&] { return !proc->isLoading(); }, 10000);
        for (auto id : {ids::masterFx, ids::sendFx, ids::modFx, ids::echo, ids::fade, ids::xfade}) setParam(*proc, id, 1);
        for (auto id : {ids::eqLow, ids::eqLowMid, ids::eqHighMid, ids::eqHigh}) setParam(*proc, id, 12);
        setParam(*proc, ids::revLevel, 1);
        setParam(*proc, ids::echoFb, 0.9f);
        setParam(*proc, ids::modFb, 0.9f);
        for (int i = 0; i < kNumTracks; ++i) {
            setParam(*proc, ids::send(i), 1);
            setParam(*proc, ids::tLow(i), 12);
            setParam(*proc, ids::tHigh(i), 12);
        }
        audio->maxAbs = 0;
        for (float mt : {0.f, 1.f, 2.f, 3.f})
            for (float rt : {0.f, 1.f, 2.f, 3.f}) {
                setParam(*proc, ids::modType, mt);
                setParam(*proc, ids::revType, rt);
                waitFor([] { return false; }, 60);
            }
        audio->take();
        waitFor([] { return false; }, 300);
        CHECK(audio->take() > 1, "pas de son avec les effets");
        CHECK(audio->bad == 0 && audio->maxAbs.load() <= 0.9661f, "effets : %d invalides, crête %.3f", audio->bad.load(), audio->maxAbs.load());
        // crossfade pendant le changement de loop
        proc->loadLoopAsync(dir.getChildFile("Worship/Adoration Groove.wav"));
        waitFor([&] { return !proc->isLoading(); }, 10000);
        waitFor([] { return false; }, 600);
        CHECK(audio->bad == 0, "fondu enchaîné : son invalide");
        // la page des effets s'ouvre depuis le rack
        {
            juce::Component* page = nullptr;
            std::function<void(juce::Component&)> find = [&](juce::Component& c) {
                for (auto* ch : c.getChildren()) {
                    if (dynamic_cast<FxPage*>(ch)) page = ch;
                    find(*ch);
                }
            };
            find(*ed);
            CHECK(page != nullptr, "page des effets absente");
            if (auto* fx = dynamic_cast<FxPage*>(page)) {
                const char* names[] = {"06_fx_master.png", "07_fx_send.png", "08_fx_mod.png", "09_fx_eq_piste.png", "10_fx_fade.png"};
                for (int t = 0; t < 5; ++t) {
                    fx->show((FxPage::Tab)t);
                    fx->setVisible(true);
                    waitFor([] { return false; }, 120);
                    snapshot(*ed, shots.getChildFile(names[t]));
                }
                fx->setVisible(false);
            }
        }

        // 5 ter bis. langues : l'interface change tout de suite, rien ne reste en français
        {
            const auto before = lang::current();
            CHECK(lang::missing().isEmpty(), "traductions manquantes : %s", lang::missing().joinIntoString(", ").toRawUTF8());
            lang::set(lang::En);
            CHECK(TR("Annuler") == "Cancel" && TR("BIBLIOTHÈQUE DE LOOPS") == "LOOP LIBRARY", "anglais : %s", TR("Annuler").toRawUTF8());
            CHECK(TR("Texte inconnu") == "Texte inconnu", "un texte inconnu doit rester tel quel");
            lang::set(lang::Es);
            CHECK(TR("Annuler") == "Cancelar", "espagnol");
            lang::set(lang::Pt);
            CHECK(TR("Toutes les loops") == juce::String::fromUTF8("Todos os loops"), "portugais");
            const char* shotsL[] = {"11_langue_en.png", "12_langue_es.png", "13_langue_pt.png"};
            const lang::Id ls[] = {lang::En, lang::Es, lang::Pt};
            for (int k = 0; k < 3; ++k) {
                lang::set(ls[k]);
                waitFor([] { return false; }, 250);  // la minuterie de l'interface voit le changement
                snapshot(*ed, shots.getChildFile(shotsL[k]));
            }
            lang::set(lang::Fr);
            CHECK(TR("Annuler") == "Annuler", "retour au français");
            waitFor([] { return false; }, 250);
            lang::set(before);
            CHECK(audio->bad == 0, "langues : son invalide");
        }

        // 5 ter ter. SET LIVE : rangées de loops, un clic = la loop part à la mesure suivante, set enregistré tout seul
        {
            SetLivePage* live = nullptr;
            std::function<void(juce::Component&)> find = [&](juce::Component& c) {
                for (auto* ch : c.getChildren()) {
                    if (auto* sl = dynamic_cast<SetLivePage*>(ch)) live = sl;
                    find(*ch);
                }
            };
            find(*ed);
            CHECK(live != nullptr, "page SET LIVE absente");
            if (live) {
                const juce::String nm = "Test live " + juce::String(juce::Random::getSystemRandom().nextInt(1 << 20));
                live->set() = LiveSet::starter(nm);
                live->set().rows[0].pads[0] = dir.getChildFile("Worship/Praise Drums.wav").getFullPathName();
                live->set().rows[0].pads[1] = dir.getChildFile("Afrobeats/Lagos Street.wav").getFullPathName();
                live->set().rows[1].pads[0] = dir.getChildFile("coupe-decale groove.wav").getFullPathName();
                CHECK(live->set().save(), "set live non enregistré");
                live->setVisible(true);
                live->toFront(false);
                live->launch(0, 1);
                CHECK(waitFor([&] { return proc->current() && proc->current()->file.getFileName() == "Lagos Street.wav" && !proc->switchPending(); }, 10000),
                      "SET LIVE : la loop cliquée ne part pas");
                CHECK(proc->isPlaying(), "SET LIVE : la lecture ne démarre pas");
                live->launch(1, 0);
                waitFor([] { return false; }, 150);
                snapshot(*ed, shots.getChildFile("16_set_live.png"));
                live->setFillMode(true);  // REMPLIR : la bibliothèque reste visible
                waitFor([] { return false; }, 100);
                snapshot(*ed, shots.getChildFile("17_set_live_remplir.png"));
                CHECK(live->getY() > 300, "REMPLIR : la page ne descend pas");
                live->setFillMode(false);
                CHECK(waitFor([&] { return proc->current() && proc->current()->file.getFileName() == "coupe-decale groove.wav" && !proc->switchPending(); }, 10000),
                      "SET LIVE : la deuxième loop ne part pas à la mesure suivante");
                auto back = LiveSet::load(nm);
                CHECK(back.rows.size() == 4 && back.rows[0].pads[1].endsWith("Lagos Street.wav"), "set live relu faux");
                CHECK(LiveSet::list().contains(nm) && LiveSet::lastUsed() == nm, "set live absent de la liste");
                live->setVisible(false);
                live->set().file().deleteFile();
                CHECK(audio->bad == 0, "SET LIVE : son invalide");
            }
            proc->loadLoopAsync(dir.getChildFile("Worship/Adoration Groove.wav"));  // la suite des tests part de cette loop
            waitFor([&] { return proc->current() && proc->current()->file.getFileName() == "Adoration Groove.wav" && !proc->switchPending(); }, 10000);
        }

        // REC : ce que joue le plugin, dans un WAV, puis prêt à glisser
        {
            proc->startRecording();
            CHECK(proc->isRecording(), "REC ne démarre pas");
            waitFor([] { return false; }, 1200);
            proc->stopRecording();
            const auto f = proc->lastRecording();
            Audio back;
            std::string err;
            CHECK(f.existsAsFile() && loadWAV(f.getFullPathName().toStdString(), back, err) && back.seconds() > 0.5,
                  "REC : fichier absent ou vide (%s)", f.getFullPathName().toRawUTF8());
            double e = 0;
            for (float v : back.L) e += v * v;
            CHECK(e > 1, "REC : l'enregistrement est silencieux");
            f.deleteFile();
        }

        // PARAMÈTRES et MODIFIER UNE LOOP
        {
            SettingsPage* sp = nullptr;
            LoopEditorPage* le = nullptr;
            std::function<void(juce::Component&)> find = [&](juce::Component& c) {
                for (auto* ch : c.getChildren()) {
                    if (auto* x = dynamic_cast<SettingsPage*>(ch)) sp = x;
                    if (auto* x = dynamic_cast<LoopEditorPage*>(ch)) le = x;
                    find(*ch);
                }
            };
            find(*ed);
            CHECK(sp && le, "pages PARAMÈTRES / MODIFIER UNE LOOP absentes");
            if (sp && le) {
                sp->setVisible(true);
                sp->toFront(false);
                sp->showSection(1);
                waitFor([] { return false; }, 150);
                snapshot(*ed, shots.getChildFile("18_parametres.png"));
                sp->setVisible(false);
                // la loop qui joue est ouverte d'office dans MODIFIER UNE LOOP, et l'éditeur la suit quand elle change
                {
                    const auto a1 = dir.getChildFile("Worship/Praise Drums.wav"), a2 = dir.getChildFile("Afrobeats/Lagos Street.wav");
                    proc->loadLoopAsync(a1);
                    waitFor([&] { auto c = proc->current(); return c && c->file == a1; }, 10000);
                    le->setVisible(true);
                    le->toFront(false);
                    CHECK(waitFor([&] { return !le->busy() && le->current() == a1; }, 15000), "éditeur : la loop qui joue n'est pas ouverte");
                    proc->loadLoopAsync(a2);
                    CHECK(waitFor([&] { return !le->busy() && le->current() == a2; }, 15000), "éditeur : il ne suit pas la loop qui joue");
                    snapshot(*ed, shots.getChildFile("19_modifier_loop_qui_joue.png"));
                    le->setVisible(false);
                }
                // une loop avec un décompte aux baguettes (4 coups), puis le beat à 96 BPM
                Audio g;
                std::string err;
                const auto src = dir.getChildFile("Worship/Praise Drums.wav");  // 72 BPM, 4 mesures
                CHECK(loadWAV(src.getFullPathName().toStdString(), g, err), "lecture : %s", err.c_str());
                const double beat = 60.0 / 72;
                const int lead = (int)std::lround(4 * beat * g.rate);
                Audio a;
                a.rate = g.rate;
                a.L.assign((size_t)lead, 0.f);
                for (int k = 0; k < 4; ++k)
                    for (int i = 0; i < 1500; ++i)
                        a.L[(size_t)((int)std::lround(k * beat * g.rate) + i)] =
                            0.6f * (float)std::sin(2 * 3.14159265 * 3200.0 * i / g.rate) * (float)std::exp(-i / 180.0);
                a.L.insert(a.L.end(), g.L.begin(), g.L.end());
                a.R = a.L;
                auto f = dir.getChildFile("Worship/Avec Decompte.wav");
                auto bytes = encodeWAV(a, 0, 0);
                f.replaceWithData(bytes.data(), bytes.size());
                le->setVisible(true);
                le->toFront(false);
                // l'ouverture ne fige jamais la fenêtre : l'analyse se fait à côté
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                CHECK(le->open(f), "éditeur : la loop ne s'ouvre pas");
                const double openMs = juce::Time::getMillisecondCounterHiRes() - t0;
                CHECK(openMs < 60, "éditeur : l'ouverture bloque la fenêtre %.0f ms", openMs);
                CHECK(waitFor([&] { return !le->busy(); }, 15000) && le->current() == f, "éditeur : la loop n'est pas chargée");
                CHECK(std::abs(le->startSeconds() - 4 * beat) < 0.005, "éditeur : début proposé à %.4f s au lieu de %.4f", le->startSeconds(), 4 * beat);
                CHECK(std::abs(le->tempo() - 72) < 0.01, "éditeur : tempo proposé %.2f", le->tempo());
                CHECK(le->lengthBars() == 4, "éditeur : %d mesures", le->lengthBars());
                CHECK(le->gridScore() > 0.7, "éditeur : coups sur la grille %.0f %%", le->gridScore() * 100);
                // clics rapides d'une loop à l'autre : la dernière demandée gagne
                le->open(dir.getChildFile("Afrobeats/Lagos Street.wav"));
                le->open(f);
                CHECK(waitFor([&] { return !le->busy(); }, 15000) && le->current() == f, "éditeur : clics rapides, mauvaise loop");
                waitFor([] { return false; }, 150);
                snapshot(*ed, shots.getChildFile("19_modifier_loop.png"));
                juce::File copy;
                CHECK(le->save(true, &copy) && copy.existsAsFile(), "éditeur : copie non enregistrée");
                Audio back;
                CHECK(loadWAV(copy.getFullPathName().toStdString(), back, err), "copie illisible");
                CHECK(back.metaBPM == 72 && std::abs(back.seconds() - 16 * beat) < 0.01, "copie : %.2f BPM, %.3f s", back.metaBPM, back.seconds());
                // enregistrer dans la loop, puis en modifier une autre : tout doit continuer à marcher
                auto f2 = dir.getChildFile("Worship/Avec Decompte 2.wav");
                f.copyFileTo(f2);
                CHECK(le->open(f2) && waitFor([&] { return !le->busy(); }, 15000), "éditeur : deuxième loop");
                juce::File saved;
                CHECK(le->save(false, &saved) && saved == f2, "éditeur : enregistrement dans la loop (%s, éditeur : %s, occupé %d)", le->statusText().toRawUTF8(), le->current().getFileName().toRawUTF8(), (int)le->busy());
                CHECK(le->startSeconds() == 0 && std::abs(le->tempo() - 72) < 0.01, "éditeur : après enregistrement, début %.3f", le->startSeconds());
                Audio cut;
                CHECK(loadWAV(f2.getFullPathName().toStdString(), cut, err) && std::abs(cut.seconds() - 16 * beat) < 0.01 && cut.metaBPM == 72,
                      "loop enregistrée : %.3f s, %.2f BPM", cut.seconds(), cut.metaBPM);
                CHECK(cut.handCut, "loop enregistrée sans la marque « coupée à la main »");
                // relue par le lecteur : jouée exactement comme coupée (même longueur, même tempo, pas de recalage)
                proc->loadLoopAsync(f2);
                CHECK(waitFor([&] { return !proc->isLoading() && proc->current() && proc->current()->file == f2; }, 15000), "loop coupée : non chargée");
                if (auto c = proc->current(); c && c->file == f2)
                    CHECK(std::abs(c->info.seconds - 16 * beat) < 0.002 && c->info.tempo.beats == 16 && std::abs(c->info.tempo.bpm - 72) < 0.01,
                          "loop coupée rejouée autrement : %.4f s (attendu %.4f), %d temps, %.2f BPM", c->info.seconds, 16 * beat, c->info.tempo.beats, c->info.tempo.bpm);
                const auto other = dir.getChildFile("Afrobeats/Lagos Street.wav");
                CHECK(le->open(other) && waitFor([&] { return !le->busy(); }, 15000) && le->current() == other,
                      "éditeur : impossible de modifier une autre loop après un enregistrement (éditeur : %s, joue : %s)",
                      le->current().getFileName().toRawUTF8(), proc->current() ? proc->current()->file.getFileName().toRawUTF8() : "-");
                CHECK(std::abs(le->tempo() - 104) < 0.01 && le->startSeconds() < 0.002 && le->lengthBars() == 4,
                      "éditeur : Lagos Street calée à %.2f BPM, début %.3f, %d mesures", le->tempo(), le->startSeconds(), le->lengthBars());
                waitFor([&] { return !proc->isScanning(); }, 20000);
                le->setVisible(false);
                copy.deleteFile();
                f.deleteFile();
                f2.deleteFile();
                juce::File(LoopEditorPage::originalsFolder().getChildFile("Avec Decompte 2.wav")).deleteFile();
            }
            proc->loadLoopAsync(dir.getChildFile("Worship/Adoration Groove.wav"));  // la suite des tests part de cette loop
            waitFor([&] { return proc->current() && proc->current()->file.getFileName() == "Adoration Groove.wav" && !proc->switchPending(); }, 10000);
            waitFor([&] { return !proc->isScanning(); }, 20000);
        }

        // 5 quater. setups : enregistrer, changer tout, rappeler, renommer, supprimer
        {
            const juce::String nm = "Test setup " + juce::String(juce::Random::getSystemRandom().nextInt(1 << 20));
            setParam(*proc, ids::gain(3), 0.25f);
            setParam(*proc, ids::revSize, 0.8f);
            CHECK(proc->saveSetup(nm), "setup non enregistré");
            bool listed = false;
            for (auto& si : proc->setups()) listed |= si.name == nm && si.loop.contains("Adoration");
            CHECK(listed, "setup absent de la liste");
            setParam(*proc, ids::gain(3), 1);
            setParam(*proc, ids::revSize, 0.2f);
            proc->loadLoopAsync(dir.getChildFile("coupe-decale groove.wav"));
            waitFor([&] { return !proc->isLoading(); }, 10000);
            CHECK(proc->loadSetup(nm), "setup non rappelé");
            CHECK(waitFor([&] { return !proc->isLoading() && proc->current() && proc->current()->file.getFileName() == "Adoration Groove.wav"; }, 10000),
                  "le setup n'a pas rappelé sa loop");
            CHECK(std::abs(proc->params.getRawParameterValue(ids::gain(3))->load() - 0.25f) < 1e-3, "volume du setup non rappelé");
            CHECK(std::abs(proc->params.getRawParameterValue(ids::revSize)->load() - 0.8f) < 1e-3, "réverbération du setup non rappelée");
            CHECK(proc->renameSetup(nm, nm + " bis"), "renommage refusé");
            CHECK(!proc->loadSetup(nm) && proc->loadSetup(nm + " bis"), "renommage raté");
            CHECK(proc->deleteSetup(nm + " bis"), "suppression refusée");
            for (auto& si : proc->setups()) CHECK(!si.name.startsWith(nm), "setup supprimé encore listé");
            CHECK(audio->bad == 0, "setups : son invalide");
        }
        for (auto id : {ids::masterFx, ids::sendFx, ids::modFx, ids::echo, ids::fade, ids::xfade}) setParam(*proc, id, 0);
        for (auto id : {ids::eqLow, ids::eqLowMid, ids::eqHighMid, ids::eqHigh}) setParam(*proc, id, 0);
        for (int i = 0; i < kNumTracks; ++i) {
            setParam(*proc, ids::send(i), 0);
            setParam(*proc, ids::tLow(i), 0);
            setParam(*proc, ids::tHigh(i), 0);
            setParam(*proc, ids::gain(i), 1);
        }

        // à l'arrêt, la nouvelle loop remplace l'ancienne tout de suite (en lecture : à la mesure suivante)
        proc->setPlaying(false);
        waitFor([&] { return !proc->isPlaying(); }, 3000);
        waitFor([] { return false; }, 300);
        proc->loadLoopAsync(dir.getChildFile("I Love/Soft Groove 96bpm.wav"));
        CHECK(waitFor([&] { return !proc->isLoading() && proc->current() && proc->current()->file.getFileName() == "Soft Groove 96bpm.wav"; }, 10000),
              "la loop Soft Groove ne se charge pas");

        // 6. glisser vers le logiciel de musique
        setParam(*proc, ids::bpm, 120);
        waitFor([] { return false; }, 100);
        auto f = proc->bounceToFile(-1);
        Audio back;
        std::string err;
        CHECK(f.existsAsFile() && loadWAV(f.getFullPathName().toStdString(), back, err), "fichier glissé absent : %s", err.c_str());
        CHECK(back.metaBPM == 120 && std::abs(back.seconds() - 16 * 0.5) < 0.01, "fichier glissé : %.2f BPM, %.3f s", back.metaBPM, back.seconds());
        CHECK(f.getFileName().contains("120 BPM"), "nom : %s", f.getFileName().toRawUTF8());
        auto one = proc->bounceToFile(proc->targetTrack());
        CHECK(one.existsAsFile() && one.getFileName().contains("LOOP"), "tranche seule : %s", one.getFileName().toRawUTF8());

        // 6 bis. une loop par tranche : deux loops jouent ensemble, sur le temps ; re-clic dans SET LIVE : elle s'arrête
        {
            const auto fa = dir.getChildFile("Worship/Praise Drums.wav"), fb = dir.getChildFile("Afrobeats/Lagos Street.wav");
            proc->setTargetTrack(0);
            proc->loadLoopAsync(fa, 0);
            proc->loadLoopAsync(fb, 1);
            CHECK(waitFor([&] { return !proc->isLoading() && proc->trackOf(fa) == 0 && proc->trackOf(fb) == 1; }, 20000),
                  "deux loops sur deux tranches : %d %d", proc->trackOf(fa), proc->trackOf(fb));
            proc->setPlaying(true);
            waitFor([] { return false; }, 1500);
            CHECK(proc->trackPeak(0) > 0.005f && proc->trackPeak(1) > 0.005f, "les deux tranches doivent sonner : %.4f %.4f",
                  proc->trackPeak(0), proc->trackPeak(1));
            snapshot(*ed, shots.getChildFile("20_deux_loops_ensemble.png"));
            auto mixed = proc->bounceToFile(-1);
            CHECK(mixed.existsAsFile(), "mélange des tranches non exporté");
            proc->launchLoopOnTrack(fb, false);  // re-clic sur la case qui joue : elle s'arrête
            CHECK(waitFor([&] { return proc->trackOf(fb) < 0; }, 3000), "la loop ne s'arrête pas au re-clic");
            waitFor([] { return false; }, 600);
            CHECK(proc->trackPeak(1) < 0.005f, "tranche vidée mais encore du son : %.4f", proc->trackPeak(1));
            CHECK(proc->trackPeak(0) > 0.005f, "l'autre tranche doit continuer");
            proc->launchLoopOnTrack(fb, false);  // re-clic : elle repart, sur une tranche libre
            CHECK(waitFor([&] { return !proc->isLoading() && proc->trackOf(fb) >= 0; }, 10000), "la loop ne repart pas");
            proc->clearTrack(proc->trackOf(fb));
            proc->setTargetTrack(0);
            CHECK(audio->bad == 0, "%d échantillons invalides", audio->bad.load());
            // un hôte (ou un vieux projet) qui ne change que « loop » dans l'état : c'est elle qui joue sur la tranche choisie
            juce::MemoryBlock mb;
            proc->getStateInformation(mb);
            auto xml = juce::AudioProcessor::getXmlFromBinary(mb.getData(), (int)mb.getSize());
            CHECK(xml != nullptr, "état illisible");
            if (xml) {
                xml->setAttribute("loop", fb.getFullPathName());
                juce::MemoryBlock nb;
                juce::AudioProcessor::copyXmlToBinary(*xml, nb);
                proc->setStateInformation(nb.getData(), (int)nb.getSize());
                CHECK(waitFor([&] { return !proc->isLoading() && proc->trackOf(fb) == 0; }, 10000),
                      "état avec seulement « loop » changé : la loop n'est pas chargée (%d)", proc->trackOf(fb));
            }
        }
        proc->setPlaying(true);

        // 7. son très court : rejoué en boucle sur la grille
        {
            Audio shot;
            shot.L.assign(8820, 0.f);
            for (size_t i = 0; i < shot.L.size(); ++i) shot.L[i] = 0.6f * std::sin((float)i * 0.03f) * std::exp(-(float)i / 2500.f);
            shot.R = shot.L;
            auto sf = dir.getChildFile("coup.wav");
            auto bytes = encodeWAV(shot, 0, 0);
            sf.replaceWithData(bytes.data(), bytes.size());
            proc->loadLoopAsync(sf);
            waitFor([&] { return !proc->isLoading(); }, 5000);
            audio->take();
            waitFor([] { return false; }, 600);
            CHECK(audio->take() > 0.01, "le son court ne se répète pas");
        }

        // 8. sauvegarde du projet puis réouverture
        proc->loadLoopAsync(dir.getChildFile("Afrobeats/Lagos Street.wav"));
        waitFor([&] { return !proc->isLoading(); }, 10000);
        setParam(*proc, ids::gain(2), 0.5f);
        juce::MemoryBlock state;
        proc->getStateInformation(state);
        audio.reset();
        ed.reset();

        auto proc2 = std::make_unique<AfricanLoopsProcessor>();
        proc2->setPlayConfigDetails(0, 2, 44100, 256);
        proc2->setStateInformation(state.getData(), (int)state.getSize());
        proc2->prepareToPlay(44100, 256);  // autre fréquence d'échantillonnage
        CHECK(waitFor([&] { return !proc2->isLoading() && proc2->current(); }, 10000), "projet rouvert sans sa loop");
        CHECK(proc2->current() && proc2->current()->file.getFileName() == "Lagos Street.wav", "mauvaise loop rouverte");
        CHECK(waitFor([&] { return proc2->library() != nullptr; }, 3000), "bibliothèque non rouverte tout de suite");
        CHECK(waitFor([&] { return !proc2->isScanning(); }, 10000) && proc2->library() && proc2->library()->entries.size() == 8,
              "la loop ajoutée depuis n'est pas trouvée");
        CHECK(std::abs(proc2->params.getRawParameterValue(ids::gain(2))->load() - 0.5f) < 1e-4, "réglage perdu");
        auto audio2 = std::make_unique<AudioThread>(*proc2, 256);
        proc2->setPlaying(true);
        waitFor([] { return false; }, 300);
        audio2->take();
        waitFor([] { return false; }, 300);
        CHECK(audio2->take() > 1 && audio2->bad == 0, "pas de son après réouverture à 44,1 kHz");

        // 9. interface rouverte : capture d'écran avec une loop en lecture
        std::unique_ptr<juce::AudioProcessorEditor> ed2(proc2->createEditor());
        ed2->setSize(AfricanLoopsEditor::kW, AfricanLoopsEditor::kH);
        waitFor([] { return false; }, 500);
        snapshot(*ed2, shots.getChildFile("04_projet_rouvert.png"));
        ed2->setSize(AfricanLoopsEditor::kW * 3 / 4, AfricanLoopsEditor::kH * 3 / 4);  // fenêtre plus petite
        waitFor([] { return false; }, 100);
        snapshot(*ed2, shots.getChildFile("05_petite_fenetre.png"));
        audio2.reset();
        ed2.reset();
    }
    // logiciel seul : pas de Link (même si un vieux réglage l'avait allumé)
    {
        auto proc3 = std::make_unique<AfricanLoopsProcessor>();
        proc3->setPlayConfigDetails(0, 2, 48000, 512);
        proc3->prepareToPlay(48000, 512);
        setParam(*proc3, ids::link, 1);
        waitFor([] { return false; }, 500);
        CHECK(!proc3->isLinkActive() && !proc3->isTempoPushActive() && !proc3->isFollowingDaw(), "logiciel seul : Link ne doit pas s'activer");
    }

    // dans Ableton : Play / Stop d'Ableton suivis même fenêtre fermée, lecture calée sur ses mesures,
    // le DAW reste maître : jamais de tempo imposé au DAW ; LINK = les loops prennent le tempo du DAW
    {
        struct FakeHost : juce::AudioPlayHead {
            std::atomic<double> bpm{120}, ppq{0};
            std::atomic<bool> playing{false};
            juce::Optional<PositionInfo> getPosition() const override {
                PositionInfo p;
                p.setBpm(bpm.load());
                p.setIsPlaying(playing.load());
                p.setPpqPosition(ppq.load());
                return p;
            }
        } host;
        LinkSync ableton;  // Ableton avec Link activé
        ableton.setEnabled(true);
        auto p = std::make_unique<AfricanLoopsProcessor>();
        p->setPlayHead(&host);
        p->setPlayConfigDetails(0, 2, 48000, 512);
        p->prepareToPlay(48000, 512);
        CHECK(p->isInHost(), "le plugin ne se voit pas dans un logiciel hôte");
        p->loadLoopAsync(dir.getChildFile("Afrobeats/Lagos Street.wav"));
        CHECK(waitFor([&] { return !p->isLoading() && p->current(); }, 10000), "loop non chargée");
        // pas de fenêtre ouverte : seul le Play d'Ableton lance la lecture
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        auto run = [&](int blocks) {
            float mx = 0;
            for (int b = 0; b < blocks; ++b) {
                p->processBlock(buf, midi);
                if (host.playing) host.ppq = host.ppq + 512.0 / 48000 * host.bpm / 60;
                mx = std::max(mx, buf.getMagnitude(0, 512));
            }
            return mx;
        };
        CHECK(run(50) == 0, "le plugin joue alors qu'Ableton est arrêté");
        host.playing = true;
        CHECK(run(100) > 0.01f, "Play d'Ableton : le plugin (fenêtre fermée) ne joue pas");
        // nouveau plugin dans un DAW : LINK déjà allumé, la loop suit le tempo du DAW sans rien toucher
        CHECK(p->isFollowingDaw() && std::abs(p->displayedBPM() - 120) < 0.01, "plugin neuf : ne suit pas le tempo du DAW (%.2f)", p->displayedBPM());
        setParam(*p, ids::link, 0);
        setParam(*p, ids::presetBpm, 1);  // ORIGINAL allumé à la main
        run(20);
        // LINK éteint, ORIGINAL allumé : la loop joue à SON tempo (104), même si Ableton est à 120
        CHECK(std::abs(p->displayedBPM() - 104) < 0.01, "PRESET : la loop ne joue pas à son tempo : %.2f", p->displayedBPM());
        waitFor([] { return false; }, 1500);
        CHECK(!p->isTempoPushActive() && !p->isLinkActive() && ableton.peers() == 0, "le plugin ne doit jamais imposer son tempo au DAW");
        // LINK : la loop prend le tempo d'Ableton (120), même avec PRESET, calée sur ses mesures
        setParam(*p, ids::link, 1);
        run(20);
        CHECK(p->isFollowingDaw() && std::abs(p->displayedBPM() - 120) < 0.01, "LINK : la loop ne prend pas le tempo du DAW (%.2f)", p->displayedBPM());
        host.bpm = 95;
        run(20);
        CHECK(std::abs(p->displayedBPM() - 95) < 0.01, "LINK : changement de tempo du DAW non suivi (%.2f)", p->displayedBPM());
        CHECK(run(50) > 0.01f, "LINK : pas de son");
        host.bpm = 120;
        setParam(*p, ids::link, 0);
        run(20);
        CHECK(!p->isFollowingDaw() && std::abs(p->displayedBPM() - 104) < 0.01, "LINK éteint : PRESET doit revenir au tempo de la loop (%.2f)", p->displayedBPM());
        p->loadLoopAsync(dir.getChildFile("Worship/Praise Drums.wav"));
        waitFor([&] { return !p->isLoading() && p->current() && p->current()->file.getFileName() == "Praise Drums.wav"; }, 10000);
        // HOST éteint (vieux projet) : le Play d'Ableton reste suivi
        setParam(*p, ids::syncHost, 0);
        host.playing = false;
        run(30);
        host.playing = true;
        CHECK(run(100) > 0.01f, "HOST éteint : le Play d'Ableton n'est pas suivi");
        // SET LIVE dans Ableton : automation enregistrée et notes MIDI lancent les cases, fenêtre fermée
        {
            auto& ls = p->liveSet();
            ls = LiveSet::starter("Test Ableton");
            ls.rows[0].pads[0] = dir.getChildFile("Afrobeats/Lagos Street.wav").getFullPathName();
            ls.rows[0].pads[1] = dir.getChildFile("coupe-decale groove.wav").getFullPathName();
            ls.rows[1].pads[0] = dir.getChildFile("Worship/Adoration Groove.wav").getFullPathName();
            // relecture de l'automation par Ableton : le réglage « Set Live » passe à la case 2
            auto* prm = p->params.getParameter(ids::liveSlot);
            prm->setValueNotifyingHost(prm->convertTo0to1(2.f));
            CHECK(waitFor([&] { run(4); return p->current() && p->current()->file.getFileName() == "coupe-decale groove.wav" && !p->switchPending(); }, 10000),
                  "automation Set Live : la loop de la case 2 ne part pas");
            // note MIDI : do 1 + 8 = rangée 2, case 1
            juce::MidiBuffer notes;
            notes.addEvent(juce::MidiMessage::noteOn(1, AfricanLoopsProcessor::kFirstNote + LiveSet::kPads, (juce::uint8)100), 0);
            p->processBlock(buf, notes);
            CHECK(waitFor([&] { run(4); return p->current() && p->current()->file.getFileName() == "Adoration Groove.wav" && !p->switchPending(); }, 10000),
                  "note MIDI : la case de la rangée 2 ne part pas");
            // clic dans le SET LIVE : enregistré par Ableton (automation « Loop », avec un geste)
            p->requestLiveSlot(0, 0);
            auto* lc = p->params.getParameter(ids::loopChoice);
            const int n = juce::roundToInt(lc->convertFrom0to1(lc->getValue()));
            CHECK(n > 0 && p->projectLoops()[n - 1].endsWith("Lagos Street.wav"), "clic Set Live : Ableton ne peut pas l'enregistrer");
            CHECK(waitFor([&] { run(4); return p->current() && p->current()->file.getFileName() == "Lagos Street.wav" && !p->switchPending(); }, 10000),
                  "clic Set Live : la loop ne part pas");
        }
        // ENREGISTREMENT : chaque loop choisie (bibliothèque) devient une valeur d'automation « Loop » ;
        // à la relecture, Ableton renvoie ces valeurs et le plugin rejoue chaque loop, même projet rouvert
        {
            auto* lc = p->params.getParameter(ids::loopChoice);
            std::vector<int> recorded;  // ce qu'Ableton a enregistré
            for (auto name : {"Worship/Praise Drums.wav", "coupe-decale groove.wav", "Afrobeats/Lagos Street.wav"}) {
                p->chooseLoop(dir.getChildFile(name));
                recorded.push_back(juce::roundToInt(lc->convertFrom0to1(lc->getValue())));
                waitFor([&] { run(4); return p->current() && p->current()->file.getFileName() == juce::File(name).getFileName() && !p->switchPending(); }, 10000);
            }
            CHECK(recorded[0] != recorded[1] && recorded[1] != recorded[2] && recorded[0] > 0, "les changements de loop ne donnent pas des valeurs différentes");
            // projet enregistré puis rouvert : la liste des loops revient avec lui
            juce::MemoryBlock st;
            p->getStateInformation(st);
            auto p2 = std::make_unique<AfricanLoopsProcessor>();
            p2->setPlayHead(&host);
            p2->setPlayConfigDetails(0, 2, 48000, 512);
            p2->prepareToPlay(48000, 512);
            p2->setStateInformation(st.getData(), (int)st.getSize());
            CHECK(p2->projectLoops().size() >= 3, "liste des loops du projet perdue");
            auto* lc2 = p2->params.getParameter(ids::loopChoice);
            const char* want[] = {"Praise Drums.wav", "coupe-decale groove.wav", "Lagos Street.wav"};
            for (int k = 0; k < 3; ++k) {
                lc2->setValueNotifyingHost(lc2->convertTo0to1((float)recorded[(size_t)k]));  // relecture de l'automation
                CHECK(waitFor([&] { p2->processBlock(buf, midi); host.ppq = host.ppq + 512.0 / 48000 * host.bpm / 60; return p2->current() && p2->current()->file.getFileName() == want[k] && !p2->switchPending(); }, 10000),
                      "relecture : la loop %d (%s) ne revient pas", k + 1, want[k]);
            }
            p2->setPlayHead(nullptr);
        }
        // EXPORT (hors temps réel) : l'automation « Loop » change la loop tout de suite, sans attendre l'interface
        {
            auto* lc = p->params.getParameter(ids::loopChoice);
            const int nPraise = p->projectLoops().indexOf(dir.getChildFile("Worship/Praise Drums.wav").getFullPathName()) + 1;
            CHECK(nPraise > 0, "loop absente de la liste du projet");
            p->setNonRealtime(true);
            lc->setValueNotifyingHost(lc->convertTo0to1((float)nPraise));  // pas de boucle de messages : tout doit être fait ici
            CHECK(p->current() && p->current()->file.getFileName() == "Praise Drums.wav", "export : la loop n'est pas prête tout de suite");
            int blocks = 0;
            while (p->switchPending() && blocks < 400) { run(1); ++blocks; }
            CHECK(!p->switchPending() && blocks <= 100, "export : la loop n'entre pas au temps suivant (%d blocs)", blocks);
            CHECK(std::abs(p->displayedBPM() - 72) < 0.01, "export : la loop ne joue pas à son tempo (%.2f)", p->displayedBPM());
            p->setNonRealtime(false);
        }
        // PRESET éteint : la loop suit le tempo d'Ableton
        setParam(*p, ids::presetBpm, 0);
        host.bpm = 72;
        run(20);
        CHECK(std::abs(p->displayedBPM() - 72) < 0.01, "tempo d'Ableton non suivi : %.2f", p->displayedBPM());
        host.bpm = 90;
        run(20);
        CHECK(std::abs(p->displayedBPM() - 90) < 0.01, "tempo d'Ableton non suivi : %.2f", p->displayedBPM());
        setParam(*p, ids::presetBpm, 1);
        host.playing = false;
        run(40);
        CHECK(run(20) < 1e-6f, "Stop d'Ableton : le plugin continue");
        p->setPlayHead(nullptr);
    }

    // licence : pas de démo ; sans licence, rien ne joue ; mauvaise clé refusée ; licence d'un autre PC refusée
    {
        auto ld = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("al-licence-" + juce::String(juce::Random::getSystemRandom().nextInt(1 << 30)));
        auto& L = Licence::get();
        L.useFolderForTests(ld, "windows|0000-test");
        CHECK(L.code().startsWith("JBA-") && L.code().length() == 23, "code : %s", L.code().toRawUTF8());
        auto st = L.status();
        CHECK(st.state == Licence::State::Locked && !L.canPlay(), "au départ : verrouillé");
        {
            auto p = std::make_unique<AfricanLoopsProcessor>();
            p->setPlayConfigDetails(0, 2, 44100, 512);
            p->prepareToPlay(44100, 512);
            p->loadLoopAsync(dir.getChildFile("Afrobeats/Lagos Street.wav"));
            waitFor([&] { return !p->isLoading() && p->current(); }, 10000);
            p->setPlaying(true);
            juce::AudioBuffer<float> buf(2, 512);
            juce::MidiBuffer midi;
            float mx = 0;
            for (int b = 0; b < 100; ++b) {
                p->processBlock(buf, midi);
                mx = std::max(mx, buf.getMagnitude(0, 512));
            }
            CHECK(mx == 0, "sans licence : du son sort (%.3f)", mx);
        }
        CHECK(L.activate("").isNotEmpty(), "clé vide acceptée");
        CHECK(L.activate("AAAAAAAA-BBBBBBBB-CCCCCCCC").isNotEmpty(), "fausse clé acceptée");
        CHECK(L.activate("2PVJM63G-KRRHQHXJ-34HS3UFF-YI4CXY7G-N5YXNCWH-CJBRLSRV-QUL4RNX6-V77XRIAN-5RHL435L-NPMVW7WT-SPNXRRYP-LXPQYXP5-CH4TICY").isNotEmpty(),
              "clé signée avec une autre clé secrète acceptée");
        // fichier de licence copié d'un autre ordinateur : refusé (la clé est liée au code de la machine)
        ld.getChildFile("commun").createDirectory();
        ld.getChildFile("commun/licence.dat").replaceWithText("AL1\nJBA-AAAA-BBBB-CCCC-DDDD\nXXXXXXXX-XXXXXXXX\n");
        L.useFolderForTests(ld, "windows|0000-test");
        CHECK(L.status().state == Licence::State::Locked && !L.canPlay(), "licence d'un autre ordinateur acceptée");
        // l'écran d'activation s'affiche quand c'est verrouillé
        {
            auto p = std::make_unique<AfricanLoopsProcessor>();
            std::unique_ptr<juce::AudioProcessorEditor> e(p->createEditor());
            e->setSize(AfricanLoopsEditor::kW, AfricanLoopsEditor::kH);
            waitFor([] { return false; }, 300);
            LicencePanel* panel = nullptr;
            std::function<void(juce::Component&)> find = [&](juce::Component& c) {
                for (auto* ch : c.getChildren()) {
                    if (auto* lp = dynamic_cast<LicencePanel*>(ch)) panel = lp;
                    find(*ch);
                }
            };
            find(*e);
            CHECK(panel && panel->isVisible(), "écran d'activation absent alors que c'est verrouillé");
            snapshot(*e, shots.getChildFile("14_licence.png"));
        }
        ld.deleteRecursively();
        Licence::get().forceForTests(true);
    }

    // bibliothèque intégrée (AL_PACK = le fichier chiffré) : ouverte avec la licence, fermée sans,
    // toutes les loops se décodent, une loop incluse joue, captures de la bibliothèque
    if (auto* packPath = std::getenv("AL_PACK")) {
        BuiltInPack::get().useFileForTests(juce::File(juce::String::fromUTF8(packPath)));
        Licence::get().forceForTests(false);
        CHECK(BuiltInPack::get().library() == nullptr, "bibliothèque intégrée ouverte sans licence");
        Audio none;
        juce::String noErr;
        CHECK(!BuiltInPack::get().decode(BuiltInPack::get().root().getChildFile("Afro/x.ogg"), none, noErr), "loop incluse lue sans licence");
        Licence::get().forceForTests(true);
        auto lib = BuiltInPack::get().library();
        CHECK(lib && lib->entries.size() > 300, "bibliothèque intégrée : %d loops", lib ? (int)lib->entries.size() : -1);
        if (lib) {
            const auto root = BuiltInPack::get().root();
            double t0 = juce::Time::getMillisecondCounterHiRes(), worst = 0;
            int bad = 0;
            for (const auto& e : lib->entries) {
                Audio a;
                juce::String err;
                const double s = juce::Time::getMillisecondCounterHiRes();
                const auto f = root.getChildFile(juce::String::fromUTF8(e.path.c_str()));
                if (!AfricanLoopsProcessor::loadAudio(f, a, err) || std::abs(a.seconds() - e.info.seconds) > 0.01) {
                    ++bad;
                    std::printf("  illisible : %s (%s, %.3f s / %.3f s)\n", e.path.c_str(), err.toRawUTF8(), a.seconds(), e.info.seconds);
                }
                worst = std::max(worst, juce::Time::getMillisecondCounterHiRes() - s);
            }
            CHECK(bad == 0, "%d loops incluses illisibles", bad);
            std::printf("bibliothèque intégrée : %d loops décodées en %.1f s (la plus lente : %.0f ms)\n", (int)lib->entries.size(),
                        (juce::Time::getMillisecondCounterHiRes() - t0) / 1000, worst);
            auto p = std::make_unique<AfricanLoopsProcessor>();
            p->setPlayConfigDetails(0, 2, 44100, 512);
            p->prepareToPlay(44100, 512);
            CHECK(waitFor([&] { return p->builtInLibrary() != nullptr; }, 10000), "bibliothèque intégrée absente du logiciel");
            std::unique_ptr<juce::AudioProcessorEditor> e(p->createEditor());
            e->setSize(AfricanLoopsEditor::kW, AfricanLoopsEditor::kH);
            waitFor([] { return false; }, 500);
            snapshot(*e, shots.getChildFile("21_bibliotheque_incluse.png"));
            const Entry* afro = nullptr;
            for (const auto& en : lib->entries)
                if (en.category == "Afro" && !afro) afro = &en;
            if (afro) {
                const auto f = root.getChildFile(juce::String::fromUTF8(afro->path.c_str()));
                const float tempo = p->params.getRawParameterValue(ids::bpm)->load();
                p->chooseLoop(f);
                CHECK(waitFor([&] { return !p->isLoading() && p->current() && p->current()->file == f; }, 10000), "loop incluse non chargée");
                p->setPlaying(true);
                juce::AudioBuffer<float> buf(2, 512);
                juce::MidiBuffer midi;
                float mx = 0;
                for (int b = 0; b < 200; ++b) {
                    p->processBlock(buf, midi);
                    mx = std::max(mx, buf.getMagnitude(0, 512));
                }
                CHECK(mx > 0.01f, "loop incluse : pas de son");
                CHECK(std::abs(p->displayedBPM() - tempo) < 0.5, "le tempo a changé en chargeant une loop : %.2f au lieu de %.2f", p->displayedBPM(), tempo);
                waitFor([] { return false; }, 600);
                snapshot(*e, shots.getChildFile("22_loop_incluse.png"));
                // défilement de toute la liste (« Toutes les loops ») pendant la lecture : temps de dessin
                if (auto* ed = dynamic_cast<AfricanLoopsEditor*>(e.get())) {
                    auto& br = BrowserProbe::browser(*ed);
                    BrowserProbe::cats(br).selectRow(1);
                    waitFor([] { return false; }, 200);
                    auto& sb = BrowserProbe::loops(br).getVerticalScrollBar();
                    double worstMs = 0, total = 0;
                    const int steps = 120;
                    for (int s = 0; s < steps; ++s) {
                        sb.setCurrentRangeStart(sb.getMaximumRangeLimit() * s / steps);
                        const double a = juce::Time::getMillisecondCounterHiRes();
                        juce::Image img(juce::Image::RGB, br.getWidth(), br.getHeight(), true);
                        juce::Graphics g(img);
                        br.paintEntireComponent(g, true);
                        const double ms = juce::Time::getMillisecondCounterHiRes() - a;
                        worstMs = std::max(worstMs, ms);
                        total += ms;
                    }
                    std::printf("défilement de %d loops : %.1f ms par image en moyenne, %.1f ms au pire\n", BrowserProbe::loops(br).getModel()->getNumRows(),
                                total / steps, worstMs);
                    CHECK(total / steps < 12, "défilement trop lent : %.1f ms par image", total / steps);
                }
                p->setPlaying(false);
            }
        }
    }

    // tempo lent : 70, 60, 45 BPM doivent être possibles (le bouton de tempo et le son)
    {
        auto p = std::make_unique<AfricanLoopsProcessor>();
        p->setPlayConfigDetails(0, 2, 48000, 512);
        p->prepareToPlay(48000, 512);
        std::unique_ptr<juce::AudioProcessorEditor> e(p->createEditor());
        e->setSize(AfricanLoopsEditor::kW, AfricanLoopsEditor::kH);
        BpmDisplay* bd = nullptr;
        std::function<void(juce::Component&)> find = [&](juce::Component& c) {
            for (auto* ch : c.getChildren()) {
                if (auto* x = dynamic_cast<BpmDisplay*>(ch)) bd = x;
                find(*ch);
            }
        };
        find(*e);
        CHECK(bd != nullptr, "bouton de tempo introuvable");
        if (bd) {
            CHECK(bd->getMinimum() <= 40.0, "tempo minimum du bouton : %.0f", bd->getMinimum());
            for (double v : {70.0, 60.0, 45.0}) {
                bd->setValue(v, juce::sendNotificationSync);
                juce::AudioBuffer<float> buf(2, 512);
                juce::MidiBuffer midi;
                for (int i = 0; i < 4; ++i) p->processBlock(buf, midi);
                std::printf("tempo réglé à %.0f : affiché %.1f\n", v, p->displayedBPM());
                CHECK(std::abs(p->displayedBPM() - v) < 0.5, "tempo %.0f refusé (affiché %.1f)", v, p->displayedBPM());
            }
        }
    }

    // gros dossier (AL_GROS=1) : 650 loops, affichage au fur et à mesure, interface fluide pendant et après
    if (std::getenv("AL_GROS")) {
        auto big = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("al-gros-" + juce::String(juce::Random::getSystemRandom().nextInt(1 << 30)));
        const char* styles[] = {"Afro", "Worship", "Highlife", "Amapiano", "Gospel", "Ndombolo", "Zouk", "Jazz"};
        for (int i = 0; i < 650; ++i)
            writeLoop(big.getChildFile(juce::String(styles[i % 8]) + "/Groove " + juce::String(i) + ".wav"), 80 + i % 60, 2, (unsigned)(100 + i));
        auto p = std::make_unique<AfricanLoopsProcessor>();
        p->setPlayConfigDetails(0, 2, 48000, 512);
        p->prepareToPlay(48000, 512);
        auto audio = std::make_unique<AudioThread>(*p, 512);
        std::unique_ptr<juce::AudioProcessorEditor> e(p->createEditor());
        e->setSize(AfricanLoopsEditor::kW, AfricanLoopsEditor::kH);
        auto* ed = dynamic_cast<AfricanLoopsEditor*>(e.get());
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        p->scanFolderAsync(big, true);
        double firstShown = -1, worstPaint = 0;
        int shownDuringScan = 0;
        while (waitFor([] { return false; }, 100), p->isScanning()) {
            if (auto l = p->library(); l && firstShown < 0) firstShown = juce::Time::getMillisecondCounterHiRes() - t0;
            if (auto l = p->library()) shownDuringScan = (int)l->entries.size();
            const double a = juce::Time::getMillisecondCounterHiRes();
            juce::Image img(juce::Image::RGB, e->getWidth(), e->getHeight(), true);
            juce::Graphics g(img);
            e->paintEntireComponent(g, true);
            worstPaint = std::max(worstPaint, juce::Time::getMillisecondCounterHiRes() - a);
            if (juce::Time::getMillisecondCounterHiRes() - t0 > 300000) break;
        }
        const double total = juce::Time::getMillisecondCounterHiRes() - t0;
        waitFor([] { return false; }, 300);
        auto l = p->library();
        std::printf("gros dossier : %d loops analysées en %.1f s, premières loops visibles après %.1f s (%d visibles pendant l'analyse), image la plus lente %.0f ms\n",
                    l ? (int)l->entries.size() : 0, total / 1000, firstShown / 1000, shownDuringScan, worstPaint);
        CHECK(l && l->entries.size() == 650, "gros dossier : %d loops au lieu de 650", l ? (int)l->entries.size() : 0);
        CHECK(firstShown > 0 && firstShown < 5000, "gros dossier : rien d'affiché pendant l'analyse");
        CHECK(worstPaint < 100, "gros dossier : l'interface rame pendant l'analyse (%.0f ms)", worstPaint);
        if (ed) {
            auto& br = BrowserProbe::browser(*ed);
            BrowserProbe::cats(br).selectRow(1);
            waitFor([] { return false; }, 200);
            // charger une loop tout en bas de la liste : pas d'attente
            const int n = BrowserProbe::loops(br).getModel()->getNumRows();
            BrowserProbe::loops(br).scrollToEnsureRowIsOnscreen(n - 1);
            auto& sb = BrowserProbe::loops(br).getVerticalScrollBar();
            double worstMs = 0, sum = 0;
            const int steps = 120;
            for (int s = 0; s < steps; ++s) {
                sb.setCurrentRangeStart(sb.getMaximumRangeLimit() * s / steps);
                const double a = juce::Time::getMillisecondCounterHiRes();
                juce::Image img(juce::Image::RGB, br.getWidth(), br.getHeight(), true);
                juce::Graphics g(img);
                br.paintEntireComponent(g, true);
                const double ms = juce::Time::getMillisecondCounterHiRes() - a;
                worstMs = std::max(worstMs, ms);
                sum += ms;
            }
            std::printf("gros dossier : défilement de %d loops, %.1f ms par image en moyenne, %.1f ms au pire\n", n, sum / steps, worstMs);
            CHECK(sum / steps < 12, "gros dossier : défilement trop lent");
            snapshot(*e, shots.getChildFile("23_gros_dossier.png"));
        }
        e.reset();
        audio.reset();
        p.reset();
        big.deleteRecursively();
    }

    // temps de chargement d'une loop, étape par étape (si demandé)
    if (auto* d = std::getenv("AL_TIMING")) {
        for (const auto& f : juce::File(d).findChildFiles(juce::File::findFiles, false, "*.mp3;*.wav")) {
            auto t = [] { return juce::Time::getMillisecondCounterHiRes(); };
            double t0 = t();
            Audio a;
            juce::String err;
            AfricanLoopsProcessor::loadAudio(f, a, err);
            double t1 = t();
            auto info = analyse(a, "x.wav");
            double t2 = t();
            auto st = separateWith(a, info);
            double t3 = t();
            Looper l(48000);
            l.load(info, st);
            double t4 = t();
            std::printf("%s (%.0f s) : lecture %.0f ms, analyse %.0f ms, séparation %.0f ms, préparation %.0f ms\n", f.getFileName().toRawUTF8(),
                        a.seconds(), t1 - t0, t2 - t1, t3 - t2, t4 - t3);
        }
    }

    // fichiers abîmés (si fournis) : jamais de plantage, juste « illisible » ou un son partiel
    if (auto* d = std::getenv("AL_TEST_BROKEN")) {
        int ok = 0, refused = 0;
        for (const auto& f : juce::File(d).findChildFiles(juce::File::findFiles, false, "*")) {
            Audio a;
            juce::String err;
            if (AfricanLoopsProcessor::loadAudio(f, a, err)) {
                auto info = analyse(a, f.getFileName().toStdString());
                auto stems = separateWith(a, info);
                Looper l(44100);
                l.load(info, stems);
                l.play();
                std::vector<float> L(8192), R(8192);
                l.render(L.data(), R.data(), 8192);
                for (float v : L) CHECK(std::isfinite(v), "%s : son invalide", f.getFileName().toRawUTF8());
                ++ok;
            } else {
                CHECK(err.isNotEmpty(), "%s : refusé sans raison", f.getFileName().toRawUTF8());
                ++refused;
            }
        }
        std::printf("fichiers abîmés : %d lus en partie, %d refusés proprement, aucun plantage\n", ok, refused);
    }

    // MP3 réels (si fournis) : nom « nom_BPM_TEMPS[_tag].mp3 » → tempo et longueur attendus
    if (auto* d = std::getenv("AL_TEST_MP3")) {
        for (const auto& f : juce::File(d).findChildFiles(juce::File::findFiles, false, "*.mp3;*.wav")) {
            auto parts = juce::StringArray::fromTokens(f.getFileNameWithoutExtension(), "_", "");
            const double bpm = parts[1].getDoubleValue();
            const int beats = parts[2].getIntValue();
            Audio a;
            juce::String err;
            CHECK(AfricanLoopsProcessor::loadAudio(f, a, err), "%s : %s", f.getFileName().toRawUTF8(), err.toRawUTF8());
            auto info = analyse(a, "loop.wav");  // nom neutre : le tempo doit venir du son ou de l'étiquette
            juce::String kinds;
            for (auto& p : info.percussions) kinds << juce::String(p.kind) << " ";
            std::printf("%s : %.2f BPM (%s), %d temps, %.3f s, %s\n", f.getFileName().toRawUTF8(), info.tempo.bpm,
                        info.tempo.source.c_str(), info.tempo.beats, a.seconds(), kinds.toRawUTF8());
            CHECK(std::abs(info.tempo.bpm - bpm) < 0.05, "%s : tempo %.2f au lieu de %.2f", f.getFileName().toRawUTF8(), info.tempo.bpm, bpm);
            CHECK(info.tempo.beats == beats, "%s : %d temps au lieu de %d", f.getFileName().toRawUTF8(), info.tempo.beats, beats);
            CHECK(info.percussions.size() >= 3, "%s : percussions non reconnues", f.getFileName().toRawUTF8());
            if (parts.contains("tag")) CHECK(info.tempo.source == tempo_source::File, "%s : étiquette BPM ignorée", f.getFileName().toRawUTF8());
            // boucle : longueur exacte au tempo, pas de trou à la jonction
            std::vector<Stem> st = separateWith(a, info);
            Looper l(44100);
            l.load(info, st);
            l.setPresetBPM(true);
            const double want = beats * 60.0 / bpm * 44100;
            CHECK(std::abs(l.loopLength() - want) < 3, "%s : boucle %.0f au lieu de %.0f", f.getFileName().toRawUTF8(), l.loopLength(), want);
            // énergie juste avant et juste après la jonction : pas de silence (trou)
            l.play();
            std::vector<float> L((size_t)want + 4410), R(L.size());
            l.render(L.data(), R.data(), (int)L.size());
            double endE = 0, startE = 0;
            for (int i = (int)want - 2205; i < (int)want; ++i) endE += L[(size_t)i] * L[(size_t)i];
            for (int i = (int)want; i < (int)want + 2205; ++i) startE += L[(size_t)i] * L[(size_t)i];
            CHECK(startE > 1e-3, "%s : trou au début du 2e tour", f.getFileName().toRawUTF8());
        }
    }

    {  // on ferme (logiciel seul ou plugin) : un nouveau projet s'ouvre avec toute la session
        const auto f1 = dir.getChildFile("Worship/Praise Drums.wav"), f3 = dir.getChildFile("Afrobeats/Lagos Street.wav");
        {
            auto a = std::make_unique<AfricanLoopsProcessor>();
            a->prepareToPlay(44100, 512);
            a->scanFolderAsync(dir);
            a->loadLoopAsync(f1, 0);
            CHECK(waitFor([&] { return !a->isLoading() && a->currentOf(0); }, 20000), "session : chargement trop long");
            a->loadLoopAsync(f3, 2);
            CHECK(waitFor([&] { return !a->isLoading() && a->currentOf(2); }, 20000), "session : chargement trop long");
            a->setTargetTrack(2);
            waitFor([&] { return !a->isScanning(); }, 20000);
            a->releaseResources();
        }  // fermeture
        auto fresh = std::make_unique<AfricanLoopsProcessor>();
        CHECK(fresh->libraryFolder() == juce::File() && !fresh->currentOf(0), "un nouveau plugin ne doit rien faire avant de s'ouvrir");
        fresh->prepareToPlay(44100, 512);
        std::unique_ptr<juce::AudioProcessorEditor> ed(fresh->createEditor());
        CHECK(fresh->libraryFolder() == dir, "nouveau projet : dossier %s au lieu du dernier", fresh->libraryFolder().getFullPathName().toRawUTF8());
        CHECK(waitFor([&] { return fresh->currentOf(0) && fresh->currentOf(2) && !fresh->isLoading(); }, 20000), "nouveau projet : les loops des tranches ne reviennent pas");
        CHECK(fresh->currentOf(0) && fresh->currentOf(0)->file == f1 && fresh->currentOf(2) && fresh->currentOf(2)->file == f3 && fresh->trackOf(f3) == 2,
              "nouveau projet : mauvaises loops sur les tranches");
        CHECK(waitFor([&] { return fresh->library() && !fresh->library()->entries.empty(); }, 6000), "nouveau projet : les loops du dossier n'apparaissent pas");
        ed.reset();
        std::printf("fermeture puis nouveau projet : dossier, loops des tranches et réglages repris\n");
    }

    dir.deleteRecursively();
    lang::set(langBefore);
    if (failures) {
        std::printf("%d test(s) du plugin en échec\n", failures);
        return 1;
    }
    std::printf("Tous les tests du plugin passent.\n");
    return 0;
}
