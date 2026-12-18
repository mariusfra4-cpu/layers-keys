#include "Settings.h"

#include "AudioOut.h"
#include "Lang.h"
#include "Licence.h"

using namespace ui;
using africanloops::Audio;

namespace {
void pagePanel(juce::Graphics& g, juce::Rectangle<float> b) {
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff26241f), 0, 0, juce::Colour(0xff141311), 0, b.getHeight(), false));
    g.fillRect(b);
    g.setColour(juce::Colours::black);
    g.drawRoundedRectangle(b.reduced(0.5f), 8, 1);
}

void pageTitle(juce::Graphics& g, const juce::String& tag, const juce::String& sub) {
    g.setColour(juce::Colour(0xffff9f1c));
    const float w = ui::font(12.f, true).withExtraKerningFactor(0.14f).getStringWidthFloat(tag) + 26;
    g.fillRoundedRectangle(14, 14, w, 26, 5);
    g.setColour(juce::Colour(0xff2a1600));
    g.setFont(ui::font(12.f, true).withExtraKerningFactor(0.14f));
    ui::fitText(g, tag, juce::Rectangle<float>(14, 14, w, 26), juce::Justification::centred);
    g.setColour(col::lcdDim);
    g.setFont(ui::font(12.5f));
    ui::fitText(g, sub, juce::Rectangle<float>(w + 26, 14, 500, 26), juce::Justification::centredLeft);
}
}  // namespace

// ====================================================================== Seg

void Seg::paint(juce::Graphics& g) {
    const int n = labels.size();
    if (n == 0) return;
    auto b = getLocalBounds().toFloat();
    g.setColour(juce::Colours::black.withAlpha(0.8f));
    g.fillRoundedRectangle(b.translated(0, 1.5f), 5);
    g.setColour(juce::Colour(0xff1b1916));
    g.fillRoundedRectangle(b, 5);
    const float w = b.getWidth() / n;
    for (int i = 0; i < n; ++i) {
        auto r = juce::Rectangle<float>(i * w, 0, w, b.getHeight()).reduced(2);
        if (i == sel) {
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xffffcd7a), 0, r.getY(), juce::Colour(0xffff9f1c), 0, r.getBottom(), false));
            g.fillRoundedRectangle(r, 4);
        }
        g.setColour(i == sel ? juce::Colour(0xff2a1600) : juce::Colour(0xffaaa294));
        g.setFont(ui::font(11.5f, true).withExtraKerningFactor(0.06f));
        ui::fitText(g, lang::tr(labels[i]), r, juce::Justification::centred, true);
    }
}

void Seg::mouseDown(const juce::MouseEvent& e) {
    const int n = labels.size();
    if (n == 0) return;
    const int i = juce::jlimit(0, n - 1, (int)(e.position.x / getWidth() * n));
    sel = i;
    repaint();
    if (onChange) onChange(i);
}

// ====================================================================== éditeur de loop

juce::File LoopEditorPage::originalsFolder() {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("African Loops").getChildFile("Originaux");
}

LoopEditorPage::LoopEditorPage(AfricanLoopsProcessor& p) : proc(p) {
    setOpaque(true);
    list.setRowHeight(26);
    list.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    addAndMakeVisible(list);
    search.setTextToShowWhenEmpty(TR("Rechercher une loop…"), col::lcdDim.withAlpha(0.7f));
    search.setFont(ui::font(12.f));
    search.setIndents(8, 6);
    search.onTextChange = [this] { rebuildList(); };
    addAndMakeVisible(search);
    for (auto* b : {&close, &undo, &half, &dbl, &tap, &bpmDown, &bpmUp, &autoBtn, &n10b, &n1b, &n1f, &n10f, &listen, &before, &metro,
                    &trimCount, &antiClick, &saveCopy, &saveBtn, &zoomIn, &zoomOut, &zoomAll})
        addAndMakeVisible(b);
    addAndMakeVisible(sigSeg);
    addAndMakeVisible(lenSeg);
    for (auto* b : {&autoBtn, &listen, &saveBtn}) b->setToggleState(true, juce::dontSendNotification);
    for (auto* b : {&metro, &trimCount, &antiClick}) b->setClickingTogglesState(true);
    trimCount.setToggleState(true, juce::dontSendNotification);
    antiClick.setToggleState(true, juce::dontSendNotification);
    close.onClick = [this] {
        if (onClose) onClose();
    };
    undo.onClick = [this] {
        bpm = origBpm;
        startSec = origStart;
        bars = origBars;
        changed();
    };
    half.onClick = [this] { bpm = std::max(30.0, bpm / 2); changed(); };
    dbl.onClick = [this] { bpm = std::min(300.0, bpm * 2); changed(); };
    bpmDown.onClick = [this] { bpm = std::max(30.0, std::round(bpm * 100 - 10) / 100); changed(); };
    bpmUp.onClick = [this] { bpm = std::min(300.0, std::round(bpm * 100 + 10) / 100); changed(); };
    tap.onClick = [this] {
        const double t = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        if (t - tapLast > 2.0) taps.clear();
        tapLast = t;
        taps.push_back(t);
        if (taps.size() >= 3) {
            const double per = (taps.back() - taps.front()) / (double)(taps.size() - 1);
            if (per > 0.15) {
                bpm = std::round(60.0 / per * 100) / 100;
                changed();
            }
        }
    };
    sigSeg.onChange = [this](int i) { sig = i; changed(); };
    lenSeg.onChange = [this](int i) { bars = i == 0 ? 1 : i == 1 ? 2 : i == 2 ? 4 : 8; changed(); };
    autoBtn.onClick = [this] { autoAlign(); };
    trimCount.onClick = [this] { autoAlign(); };
    n10b.onClick = [this] { nudge(-10); };
    n1b.onClick = [this] { nudge(-1); };
    n1f.onClick = [this] { nudge(1); };
    n10f.onClick = [this] { nudge(10); };
    listen.onClick = [this] { preview(true); };
    before.onClick = [this] { preview(false); };
    metro.onClick = [this] {
        if (auto* prm = proc.params.getParameter(ids::metronome)) prm->setValueNotifyingHost(metro.getToggleState() ? 1.f : 0.f);
    };
    saveBtn.onClick = [this] { save(false); };
    saveCopy.onClick = [this] { save(true); };
    zoomIn.onClick = [this] {
        const double c = (viewFrom + viewTo) / 2, half = (viewTo - viewFrom) / 4;
        viewFrom = std::max(0.0, c - half);
        viewTo = std::min(raw.seconds(), c + half);
        refreshPeaks();
    };
    zoomOut.onClick = [this] {
        const double c = (viewFrom + viewTo) / 2, half = (viewTo - viewFrom);
        viewFrom = std::max(0.0, c - half);
        viewTo = std::min(raw.seconds(), c + half);
        refreshPeaks();
    };
    zoomAll.onClick = [this] {
        viewFrom = 0;
        viewTo = std::max(0.1, raw.seconds());
        refreshPeaks();
    };
}

LoopEditorPage::~LoopEditorPage() {
    stopTimer();
    pool.removeAllJobs(true, 10000);
    list.setModel(nullptr);
}

void LoopEditorPage::visibilityChanged() {
    if (isVisible()) {
        rebuildList();
        followPlaying(true);  // la loop qui joue, tout de suite
        startTimerHz(20);
    } else {
        stopTimer();
    }
}

// La loop qui joue est ouverte dans l'éditeur et montrée dans la liste (à l'ouverture de la page, et quand on en
// change pendant que la page est ouverte). Une loop choisie à la main dans la liste reste tant que la lecture ne change pas.
void LoopEditorPage::followPlaying(bool force) {
    auto c = proc.current();
    if (!c || !c->file.existsAsFile() || c->file.getFileName().startsWith("apercu")) return;
    if (!force && c->file == followed) return;
    followed = c->file;
    // loop mise en lecture par l'éditeur lui-même (enregistrement, écoute) : rien à suivre
    if (selfPlayed.contains(c->file)) {
        selfPlayed.removeFirstMatchingValue(c->file);
        if (!force) return;
    }
    if (c->file != file && c->file != pending) open(c->file);
    showRow(c->file);
}

void LoopEditorPage::showRow(const juce::File& f) {
    for (int i = 0; i < rows.size(); ++i)
        if (rows.getReference(i).file == f) {
            list.selectRow(i, true, true);
            list.scrollToEnsureRowIsOnscreen(i);
            list.repaint();
            return;
        }
    // cachée par la recherche : on la vide pour que la loop soit visible
    if (search.getText().isNotEmpty()) {
        search.clear();
        rebuildList();
        for (int i = 0; i < rows.size(); ++i)
            if (rows.getReference(i).file == f) {
                list.selectRow(i, true, true);
                list.scrollToEnsureRowIsOnscreen(i);
                break;
            }
        list.repaint();
    }
}

void LoopEditorPage::timerCallback() {
    // la loop qui joue a changé : l'éditeur la suit
    followPlaying(false);
    // la bibliothèque a été relue (après un enregistrement) : la liste suit, sans perdre sa place
    if (auto lib = proc.library(); lib.get() != shownLib) rebuildList();
    repaint(waveArea());
    if (busy()) repaint();
}

void LoopEditorPage::rebuildList() {
    rows.clear();
    auto lib = proc.library();
    shownLib = lib.get();
    if (!lib) return list.updateContent();
    const auto q = search.getText().trim().toLowerCase();
    const juce::File root(juce::String::fromUTF8(lib->root.c_str()));
    for (const auto& e : lib->entries) {
        if (!e.error.empty()) continue;
        Row r;
        r.file = root.getChildFile(juce::String::fromUTF8(e.path.c_str()));
        r.name = r.file.getFileNameWithoutExtension();
        if (q.isNotEmpty() && !r.name.toLowerCase().contains(q)) continue;
        r.style = lang::tr(juce::String::fromUTF8(e.category.c_str()));
        r.bpm = e.info.tempo.bpm;
        // longueur qui ne tombe pas sur un nombre entier de temps : loop à vérifier
        if (e.info.tempo.bpm > 0 && e.info.seconds > 0) {
            const double beats = e.info.seconds * e.info.tempo.bpm / 60.0;
            r.check = std::abs(beats - std::round(beats)) > 0.12 || e.info.tempo.beats % 2 == 1;
        }
        rows.add(r);
    }
    // les loops à caler d'abord, puis par ordre alphabétique (toujours le même ordre)
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        if (a.check != b.check) return a.check;
        return a.name.compareNatural(b.name) < 0;
    });
    const int top = list.getVerticalPosition() > 0 ? list.getRowContainingPosition(4, 4) : 0;
    list.updateContent();
    if (top > 0) list.scrollToEnsureRowIsOnscreen(top);
    list.repaint();
}

void LoopEditorPage::paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) {
    if (row < 0 || row >= rows.size()) return;
    const auto& r = rows.getReference(row);
    const bool cur = r.file == file || r.file == pending;
    if (cur || selected) {
        g.setColour(col::amber.withAlpha(0.16f));
        g.fillRect(0, 0, w, h);
        g.setColour(col::amber);
        g.fillRect(0, 0, 3, h);
    }
    g.setColour(juce::Colour(0xff1f1810));
    g.fillRect(0, h - 1, w, 1);
    g.setFont(ui::font(12.f));
    g.setColour(cur ? juce::Colours::white : col::lcdText);
    ui::fitText(g, r.name, 10, 0, w - 70, h, juce::Justification::centredLeft, true);
    if (r.check) {
        g.setColour(col::red.withAlpha(0.9f));
        g.fillEllipse((float)w - 62, h / 2.f - 3, 6, 6);
        g.setFont(ui::font(9.5f));
        ui::fitText(g, TR("à caler"), w - 54, 0, 50, h, juce::Justification::centredLeft);
    } else {
        g.setColour(col::amber);
        g.setFont(ui::font(11.f, true));
        ui::fitText(g, r.bpm > 0 ? juce::String((int)std::lround(r.bpm)) : juce::String("--"), w - 46, 0, 38, h, juce::Justification::centredRight);
    }
}

void LoopEditorPage::listBoxItemClicked(int row, const juce::MouseEvent&) {
    if (row >= 0 && row < rows.size()) open(rows.getReference(row).file);
}

bool LoopEditorPage::open(const juce::File& f) {
    if (!f.existsAsFile()) {
        status = TR("Fichier introuvable : la bibliothèque va être relue.");
        statusOk = false;
        if (proc.libraryFolder().isDirectory()) proc.scanFolderAsync(proc.libraryFolder(), true);
        repaint();
        return false;
    }
    const int g = ++gen;
    pending = f;
    status = TR("Analyse de la loop…");
    statusOk = true;
    list.repaint();
    repaint();
    const bool trim = trimCount.getToggleState();
    ++working;
    juce::Component::SafePointer<LoopEditorPage> safe(this);
    pool.addJob([safe, g, f, trim] {
        struct Result {
            Audio a;
            africanloops::GridFit fit;
            juce::String err;
            bool ok = false;
        };
        auto r = std::make_shared<Result>();
        {
            africanloops::KeepCountIn keep;  // on montre le fichier tel qu'il est, décompte compris
            r->ok = AfricanLoopsProcessor::loadAudio(f, r->a, r->err);
        }
        if (r->ok) r->fit = africanloops::fitGrid(r->a, f.getFileName().toStdString(), trim);
        juce::MessageManager::callAsync([safe, g, f, r] {
            if (!safe) return;
            auto& p = *safe;
            --p.working;
            if (g != p.gen) return;  // une autre loop a été demandée entre-temps
            p.pending = juce::File();
            if (!r->ok) {
                p.status = r->err;
                p.statusOk = false;
                p.list.repaint();
                p.repaint();
                return;
            }
            p.file = f;
            p.raw = std::move(r->a);
            p.viewFrom = 0;
            p.viewTo = std::max(0.1, p.raw.seconds());
            p.applyFit(r->fit, true);
            p.list.repaint();
            p.refreshPeaks();
        });
    });
    return true;
}

void LoopEditorPage::applyFit(const africanloops::GridFit& g, bool remember) {
    if (g.bpm > 0) bpm = g.bpm;
    startSec = g.start;
    bars = std::max(1, g.bars);
    // mesure reconnue au calage (3/4, 6/8) : tempo et mesures sont déjà comptés en noires, 3 par mesure
    sig = g.meter;
    // sinon, celle de la bibliothèque (analyse de la loop entière)
    if (auto lib = g.meter == 0 ? proc.library() : nullptr)
        if (const auto* e = lib->find(file.getFullPathName().toStdString()); e && e->info.meter != 0 && e->info.tempo.bpm > 0) {
            const int nb = std::max(1, e->info.beatsPerBar);
            const double toQuarter = nb == 2 ? 1.5 : nb == 6 ? 0.5 : 1.0;  // pulsation pointée / croche → noire
            const double q = e->info.tempo.bpm * toQuarter;
            if (g.bpm <= 0 || std::abs(g.bpm - q) / q > 0.02) bpm = q;
            sig = e->info.meter;
            const double n = e->info.tempo.beats > 0 ? (double)e->info.tempo.beats / nb : bars;
            bars = n < 1.5 ? 1 : n < 3 ? 2 : n < 6 ? 4 : 8;
        }
    onGrid = g.onGrid;
    countInSec = g.countIn;
    hits = g.hits;
    if (remember) {
        origBpm = bpm;
        origStart = startSec;
        origBars = bars;
    }
    status = TR("Calée : premier temps trouvé, tempo et longueur mesurés.") + " " +
             (onGrid >= 0.7 ? TR("Écoutez, puis enregistrez.") : TR("Loop libre ou irrégulière : vérifiez à l'écoute."));
    if (countInSec > 0) status = TR("Décompte aux baguettes retiré.") + " " + status;
    statusOk = onGrid >= 0.5;
    changed();
}

void LoopEditorPage::autoAlign() {
    if (raw.frames() == 0 || busy()) return;
    const int g = ++gen;
    const bool trim = trimCount.getToggleState();
    auto copy = std::make_shared<Audio>(raw);
    const auto name = file.getFileName().toStdString();
    status = TR("Calage en cours…");
    statusOk = true;
    repaint();
    ++working;
    juce::Component::SafePointer<LoopEditorPage> safe(this);
    pool.addJob([safe, g, copy, name, trim] {
        auto fit = std::make_shared<africanloops::GridFit>(africanloops::fitGrid(*copy, name, trim));
        juce::MessageManager::callAsync([safe, g, fit] {
            if (!safe) return;
            --safe->working;
            if (g == safe->gen) safe->applyFit(*fit, false);
        });
    });
}

void LoopEditorPage::nudge(double ms) {
    startSec = juce::jlimit(0.0, std::max(0.0, raw.seconds() - 0.1), startSec + ms / 1000.0);
    changed();
}

double LoopEditorPage::snapToHit(double s) const {
    double best = s, d = 0.015;  // aimant : 15 ms
    for (double h : hits)
        if (std::abs(h - s) < d) { d = std::abs(h - s); best = h; }
    return best;
}

void LoopEditorPage::changed() {
    bpm = juce::jlimit(30.0, 300.0, bpm);
    lenSeg.setSelected(bars == 1 ? 0 : bars == 2 ? 1 : bars == 4 ? 2 : 3);
    sigSeg.setSelected(sig);
    repaint();
}

juce::Rectangle<int> LoopEditorPage::waveArea() const { return {300, 146, getWidth() - 314, getHeight() - 146 - 196}; }

double LoopEditorPage::xToSec(float x) const {
    auto a = waveArea().toFloat();
    return viewFrom + (x - a.getX()) / a.getWidth() * (viewTo - viewFrom);
}

float LoopEditorPage::secToX(double s) const {
    auto a = waveArea().toFloat();
    return a.getX() + (float)((s - viewFrom) / std::max(1e-6, viewTo - viewFrom)) * a.getWidth();
}

void LoopEditorPage::refreshPeaks() {
    const int w = std::max(1, waveArea().getWidth());
    peaks.assign((size_t)w, 0.f);
    if (raw.frames() == 0) return repaint();
    for (int x = 0; x < w; ++x) {
        const auto a = (size_t)juce::jlimit(0, raw.frames(), (int)((viewFrom + (viewTo - viewFrom) * x / w) * raw.rate));
        const auto b = (size_t)juce::jlimit(0, raw.frames(), (int)((viewFrom + (viewTo - viewFrom) * (x + 1) / w) * raw.rate));
        float m = 0;
        for (size_t i = a; i < std::max(a + 1, b) && i < raw.L.size(); ++i) m = std::max(m, 0.5f * std::abs(raw.L[i] + raw.R[i]));
        peaks[(size_t)x] = m;
    }
    repaint();
}

void LoopEditorPage::resized() {
    auto b = getLocalBounds();
    close.setBounds(b.getRight() - 14 - 110, 12, 110, 30);
    undo.setBounds(b.getRight() - 14 - 230, 12, 112, 30);
    search.setBounds(14, 56, 272, 30);
    list.setBounds(14, 92, 272, getHeight() - 92 - 14);
    // ligne des réglages
    int x = 300;
    const int y = 58, h = 32;
    bpmDown.setBounds(x + 86, y, 28, h);
    bpmUp.setBounds(x + 196, y, 28, h);
    half.setBounds(x + 230, y, 40, h);
    dbl.setBounds(x + 274, y, 40, h);
    tap.setBounds(x + 318, y, 50, h);
    sigSeg.setBounds(x + 452, y, 150, h);
    lenSeg.setBounds(x + 706, y, 150, h);
    // zoom
    auto wa = waveArea();
    zoomIn.setBounds(wa.getRight() - 128, wa.getBottom() - 34, 30, 26);
    zoomOut.setBounds(wa.getRight() - 94, wa.getBottom() - 34, 30, 26);
    zoomAll.setBounds(wa.getRight() - 60, wa.getBottom() - 34, 52, 26);
    // outils
    const int ty = wa.getBottom() + 30;
    autoBtn.setBounds(300, ty, 190, 36);
    n10b.setBounds(506, ty, 58, 36);
    n1b.setBounds(568, ty, 48, 36);
    n1f.setBounds(620, ty, 48, 36);
    n10f.setBounds(672, ty, 58, 36);
    listen.setBounds(750, ty, 116, 36);
    before.setBounds(870, ty, 66, 36);
    metro.setBounds(940, ty, 66, 36);
    const int ty2 = ty + 66;
    trimCount.setBounds(300, ty2, 180, 36);
    antiClick.setBounds(486, ty2, 104, 36);
    saveCopy.setBounds(b.getRight() - 14 - 470, getHeight() - 48, 200, 36);
    saveBtn.setBounds(b.getRight() - 14 - 262, getHeight() - 48, 262, 36);
    refreshPeaks();
}

void LoopEditorPage::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    pagePanel(g, b);
    pageTitle(g, TR("MODIFIER UNE LOOP"), TR("Caler une loop sur le temps : début, tempo, longueur."));
    // liste à gauche
    ui::drawLcd(g, juce::Rectangle<float>(14, 92, 272, (float)getHeight() - 106), 6);
    g.setColour(col::line);
    g.drawLine(293, 50, 293, b.getHeight() - 10);
    // réglages en haut
    auto engr = [&](const juce::String& t, int x, int w) {
        ui::drawEngraved(g, t, {x, 64, w, 20}, 9.f, juce::Justification::centredLeft);
    };
    engr("TEMPO", 300, 80);
    auto lcd = juce::Rectangle<float>(300 + 118, 58, 74, 32);
    ui::drawLcd(g, lcd, 4);
    ui::drawGlowText(g, juce::String(bpm, 2), lcd, ui::font(15.f, true), col::amber);
    engr("MESURE", 300 + 390, 60);
    engr("LONGUEUR", 300 + 618, 86);
    ui::drawEngraved(g, TR("mesures"), {300 + 862, 64, 70, 20}, 9.f, juce::Justification::centredLeft);
    // nom de la loop : sa propre ligne (les noms longs ne passent plus sous les boutons)
    {
        auto nb = juce::Rectangle<float>(300, 102, (float)getWidth() - 314, 32);
        ui::drawLcd(g, nb, 4);
        auto in = nb.reduced(12, 0);
        juce::String right;
        if (busy()) right = TR("Analyse…");
        else if (raw.frames() > 0) right = juce::String(bpm, 2) + " BPM  ·  " + juce::String(bars) + " " + TR("mesures") + "  ·  " +
                                           TR("grille") + " " + juce::String(juce::roundToInt(onGrid * 100)) + " %";
        g.setFont(ui::font(11.5f, true));
        const float rw = g.getCurrentFont().getStringWidthFloat(right) + 8;
        g.setColour(onGrid >= 0.7 || busy() ? col::amber : col::red.brighter(0.3f));
        ui::fitText(g, right, in.removeFromRight(rw), juce::Justification::centredRight);
        const auto shown = pending != juce::File() ? pending : file;
        g.setColour(juce::Colours::white);
        g.setFont(ui::font(14.f, true));
        g.drawFittedText(shown == juce::File() ? TR("Choisissez une loop dans la liste") : shown.getFileNameWithoutExtension(),
                         in.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }

    // forme d'onde
    auto wa = waveArea().toFloat();
    ui::drawRecess(g, wa.expanded(4), 6);
    ui::drawLcd(g, wa, 4);
    if (raw.frames() > 0) {
        const float s0 = secToX(startSec), s1 = secToX(endSec());
        // grille : temps et mesures
        const double beat = 60.0 / bpm;
        const int nBeats = (int)std::ceil((viewTo - startSec) / beat) + 1;
        for (int i = -((int)std::ceil((startSec - viewFrom) / beat)); i <= nBeats; ++i) {
            const double t = startSec + i * beat;
            if (t < viewFrom || t > viewTo) continue;
            const float x = secToX(t);
            const bool bar = (i % (int)beatsPerBar() + (int)beatsPerBar()) % (int)beatsPerBar() == 0;
            g.setColour(bar ? juce::Colour(0xff6b5a44) : juce::Colour(0xff2c251c));
            g.drawLine(x, wa.getY() + (bar ? 0.f : 14.f), x, wa.getBottom(), bar ? 1.4f : 1.f);
            if (bar && i >= 0) {
                g.setColour(col::lcdDim);
                g.setFont(ui::font(10.f, true));
                ui::fitText(g, juce::String(i / (int)beatsPerBar() + 1), juce::Rectangle<float>(x + 4, wa.getY() + 2, 30, 12), juce::Justification::left);
            }
        }
        // son
        const float mid = wa.getCentreY(), half = wa.getHeight() * 0.44f;
        float mx = 1e-6f;
        for (float v : peaks) mx = std::max(mx, v);
        for (size_t x = 0; x < peaks.size(); ++x) {
            const float px = wa.getX() + (float)x;
            const bool in = px >= s0 && px <= s1;
            const float a = std::max(0.6f, peaks[x] / mx * half);
            g.setColour(in ? col::amber : juce::Colour(0xff6b5030));
            g.fillRect(px, mid - a, 1.f, a * 2);
        }
        // grille par-dessus le son : chaque temps, et les mesures plus marquées
        for (int i = -((int)std::ceil((startSec - viewFrom) / beat)); i <= nBeats; ++i) {
            const double t = startSec + i * beat;
            if (t < viewFrom || t > viewTo) continue;
            const bool barLine = (i % (int)beatsPerBar() + (int)beatsPerBar()) % (int)beatsPerBar() == 0;
            g.setColour(barLine ? juce::Colours::white.withAlpha(0.55f) : juce::Colours::black.withAlpha(0.45f));
            g.drawLine(secToX(t), wa.getY() + 16, secToX(t), wa.getBottom(), 1.f);
        }
        // hors de la boucle : assombri
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        if (s0 > wa.getX()) g.fillRect(wa.getX(), wa.getY(), s0 - wa.getX(), wa.getHeight());
        if (s1 < wa.getRight()) g.fillRect(s1, wa.getY(), wa.getRight() - s1, wa.getHeight());
        // repères
        auto marker = [&](float x, juce::Colour c, const juce::String& t, bool left) {
            if (x < wa.getX() - 1 || x > wa.getRight() + 1) return;
            g.setColour(c);
            g.drawLine(x, wa.getY(), x, wa.getBottom(), 2.f);
            g.setFont(ui::font(10.5f, true));
            const float tw = g.getCurrentFont().getStringWidthFloat(t) + 12;
            auto r = juce::Rectangle<float>(left ? x : x - tw, wa.getY(), tw, 17);
            g.fillRoundedRectangle(r, 3);
            g.setColour(juce::Colours::black);
            ui::fitText(g, t, r, juce::Justification::centred);
        };
        marker(s0, col::green, TR("DÉBUT"), true);
        marker(s1, col::red, TR("FIN") + " " + juce::String(bars + 1) + ".1", false);
        // tête de lecture (aperçu)
        if (proc.isPlaying())
            if (auto c = proc.current(); c && c->file.getFileName().startsWith("apercu")) {
                const float px = s0 + (s1 - s0) * (float)proc.playheadPosition();
                g.setColour(juce::Colours::white);
                g.drawLine(px, wa.getY(), px, wa.getBottom(), 1.5f);
            }
    } else if (!busy()) {
        ui::drawGlowText(g, TR("Choisissez une loop dans la liste"), wa, ui::font(14.f, true), col::lcdDim);
    }
    if (busy()) {
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillRect(wa);
        ui::drawGlowText(g, TR("Analyse de la loop…"), wa, ui::font(15.f, true), col::amber);
    }
    // outils
    const int ty = waveArea().getBottom() + 12;
    auto tlab = [&](const juce::String& t, int x, int y) { ui::drawEngraved(g, t, {x, y, 240, 16}, 8.5f, juce::Justification::centredLeft); };
    tlab(TR("CALAGE AUTOMATIQUE"), 300, ty);
    tlab(TR("DÉBUT (MS)"), 506, ty);
    tlab(TR("ÉCOUTE"), 750, ty);
    tlab(TR("NETTOYAGE"), 300, ty + 66);
    // état et conseil
    g.setColour(statusOk ? col::lcdText : col::red);
    g.setFont(ui::font(12.f));
    g.drawFittedText(status, juce::Rectangle<int>(604, ty + 84, getWidth() - 604 - 14, 40), juce::Justification::centredLeft, 2, 0.95f);
}

void LoopEditorPage::mouseMove(const juce::MouseEvent& e) {
    const auto p = e.position;
    const bool nearMarker = waveArea().toFloat().contains(p) && (std::abs(p.x - secToX(startSec)) < 8 || std::abs(p.x - secToX(endSec())) < 8);
    setMouseCursor(nearMarker ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void LoopEditorPage::mouseDown(const juce::MouseEvent& e) {
    drag = Drag::None;
    if (!waveArea().toFloat().contains(e.position) || raw.frames() == 0) return;
    if (std::abs(e.position.x - secToX(startSec)) < 8) drag = Drag::Start;
    else if (std::abs(e.position.x - secToX(endSec())) < 8) drag = Drag::End;
    else {
        drag = Drag::View;
        dragFrom = viewFrom;
    }
}

void LoopEditorPage::mouseDrag(const juce::MouseEvent& e) {
    if (drag == Drag::Start) {
        double s = juce::jlimit(0.0, raw.seconds() - 0.1, xToSec(e.position.x));
        if (!e.mods.isAltDown()) s = snapToHit(s);  // aimant sur les coups (Alt : libre)
        startSec = s;
        changed();
    } else if (drag == Drag::End) {
        // la fin règle le tempo : les mesures choisies tiennent pile entre DÉBUT et FIN
        const double end = juce::jlimit(startSec + 0.2, raw.seconds(), xToSec(e.position.x));
        bpm = bars * beatsPerBar() * 60.0 / (end - startSec);
        changed();
    } else if (drag == Drag::View) {
        const double span = viewTo - viewFrom;
        const double dx = (double)e.getDistanceFromDragStartX() / waveArea().getWidth() * span;
        viewFrom = juce::jlimit(0.0, std::max(0.0, raw.seconds() - span), dragFrom - dx);
        viewTo = viewFrom + span;
        refreshPeaks();
    }
}

void LoopEditorPage::mouseUp(const juce::MouseEvent&) { drag = Drag::None; }

void LoopEditorPage::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    if (!waveArea().toFloat().contains(e.position) || raw.frames() == 0) return;
    const double at = xToSec(e.position.x), f = w.deltaY > 0 ? 0.8 : 1.25;
    viewFrom = std::max(0.0, at - (at - viewFrom) * f);
    viewTo = std::min(raw.seconds(), at + (viewTo - at) * f);
    if (viewTo - viewFrom < 0.05) viewTo = viewFrom + 0.05;
    refreshPeaks();
}

Audio LoopEditorPage::selection() const {
    Audio a;
    a.rate = raw.rate;
    const auto from = (size_t)std::lround(startSec * raw.rate);
    const auto len = (size_t)std::lround(bars * barSeconds() * raw.rate);
    a.L.assign(len, 0.f);
    a.R.assign(len, 0.f);
    for (size_t i = 0; i < len && from + i < raw.L.size(); ++i) {
        a.L[i] = raw.L[from + i];
        a.R[i] = raw.R[from + i];
    }
    if (antiClick.getToggleState()) {  // 5 ms de fondu à chaque bout : jamais de clic à la boucle
        const size_t f = std::min(len / 4, (size_t)(raw.rate / 200));
        for (size_t i = 0; i < f; ++i) {
            const float k = (float)i / (float)f;
            a.L[i] *= k;
            a.R[i] *= k;
            a.L[len - 1 - i] *= k;
            a.R[len - 1 - i] *= k;
        }
    }
    return a;
}

void LoopEditorPage::preview(bool after) {
    if (raw.frames() == 0) return;
    if (!after) {
        selfPlayed.addIfNotAlreadyThere(file);
        proc.loadLoopAsync(file);
        if (!proc.isPlaying()) proc.setPlaying(true);
        return;
    }
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("African Loops apercu");
    dir.createDirectory();
    for (auto& old : dir.findChildFiles(juce::File::findFiles, false, "apercu*.wav")) old.deleteFile();
    auto f = dir.getChildFile("apercu " + juce::String(juce::Time::getMillisecondCounter()) + ".wav");
    const auto bytes = africanloops::encodeWAV(selection(), bpm, (int)std::lround(bars * beatsPerBar()));
    f.replaceWithData(bytes.data(), bytes.size());
    proc.loadLoopAsync(f);
    if (!proc.isPlaying()) proc.setPlaying(true);
}

bool LoopEditorPage::save(bool asCopy, juce::File* written) {
    if (raw.frames() == 0 || file == juce::File() || busy()) return false;
    const auto bytes = africanloops::encodeWAV(selection(), bpm, (int)std::lround(bars * beatsPerBar()));
    juce::File dest;
    if (asCopy) {
        dest = file.getParentDirectory().getNonexistentChildFile(file.getFileNameWithoutExtension() + juce::String::fromUTF8(" (calée)"), ".wav", false);
    } else {
        // l'original est gardé (retour en arrière possible), puis la loop est remplacée par la version calée
        auto backup = originalsFolder();
        backup.createDirectory();
        auto keep = backup.getNonexistentChildFile(file.getFileNameWithoutExtension(), file.getFileExtension(), false);
        if (!file.copyFileTo(keep)) {
            status = TR("Impossible de garder une copie de l'original : rien n'a été modifié.");
            statusOk = false;
            repaint();
            return false;
        }
        dest = file.hasFileExtension("wav;wave") ? file : file.withFileExtension("wav");
        if (dest != file) file.deleteFile();  // un MP3 devient un WAV calé (l'original MP3 est dans « Originaux »)
    }
    if (!dest.replaceWithData(bytes.data(), bytes.size())) {
        status = TR("Impossible d'écrire la loop (droits refusés).");
        statusOk = false;
        repaint();
        return false;
    }
    if (written) *written = dest;
    status = asCopy ? TR("Copie calée enregistrée à côté de la loop.") : TR("Loop calée et enregistrée. L'original est dans Documents / African Loops / Originaux.");
    statusOk = true;
    // la liste suit tout de suite (un MP3 devient un WAV calé), puis la bibliothèque relit la loop
    for (auto& r : rows)
        if (r.file == file || r.file == dest) {
            if (!asCopy) r.file = dest;
            r.bpm = bpm;
            r.check = false;
        }
    list.repaint();
    const auto folder = proc.libraryFolder();
    if (folder.isDirectory()) proc.scanFolderAsync(folder, true);
    if (!asCopy) {
        // la loop calée commence maintenant pile sur le premier temps : elle est rouverte telle qu'enregistrée
        const double shift = startSec, len = bars * barSeconds();
        file = dest;
        {
            africanloops::KeepCountIn keep;
            juce::String e;
            Audio back;
            if (AfricanLoopsProcessor::loadAudio(dest, back, e)) raw = std::move(back);
        }
        std::vector<double> moved;
        for (double h : hits)
            if (h >= shift - 0.001 && h < shift + len) moved.push_back(std::max(0.0, h - shift));
        hits = std::move(moved);
        startSec = origStart = 0;
        origBpm = bpm;
        origBars = bars;
        viewFrom = 0;
        viewTo = std::max(0.1, raw.seconds());
        refreshPeaks();
        changed();
    }
    selfPlayed.addIfNotAlreadyThere(dest);  // c'est l'éditeur qui la fait jouer : il ne doit pas « suivre » ce changement
    proc.chooseLoop(dest);
    return true;
}

// ====================================================================== paramètres

SettingsPage::SettingsPage(AfricanLoopsProcessor& p) : proc(p) {
    setOpaque(true);
    addAndMakeVisible(close);
    close.onClick = [this] {
        if (onClose) onClose();
    };
    const char* names[] = {"GÉNÉRAL", "LECTURE & TEMPO", "BIBLIOTHÈQUE", "ABLETON / DAW", "ENREGISTREMENT", "MODIFIER UNE LOOP", "LICENCE", "SORTIE AUDIO"};
    for (int i = 0; i < 8; ++i) {
        auto* b = tabs.add(new ui::HwButton(juce::String::fromUTF8(names[i]), ui::HwButton::Style::Amber));
        b->onClick = [this, i] {
            if (i == 5 && onEditLoops) {
                onEditLoops();
                return;
            }
            showSection(i);
        };
        addAndMakeVisible(b);
    }
    auto toggle = [&](const juce::String& paramId) {
        auto* b = new ui::HwButton(juce::String::fromUTF8("ACTIF"), ui::HwButton::Style::Amber);
        b->setClickingTogglesState(true);
        owned.add(b);
        atts.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc.params, paramId, *b));
        return b;
    };
    auto button = [&](const juce::String& text, std::function<void()> f) {
        auto* b = new ui::HwButton(text, ui::HwButton::Style::Plain);
        b->onClick = std::move(f);
        owned.add(b);
        return b;
    };
    // 0. général
    langSeg = new Seg({juce::String::fromUTF8("Français"), "English", juce::String::fromUTF8("Español"), juce::String::fromUTF8("Português")});
    owned.add(langSeg);
    langSeg->onChange = [this](int i) {
        lang::set((lang::Id)i);
        if (onLanguage) onLanguage();
        repaint();
    };
    add(0, TR("Langue"), TR("Langue de tout le logiciel (aussi dans le plugin)."), langSeg);
    sizeSeg = new Seg({"Normale", "Grande", juce::String::fromUTF8("Très grande")});
    owned.add(sizeSeg);
    sizeSeg->onChange = [this](int i) {
        ui::setTextSize(i);
        if (onLanguage) onLanguage();  // tout est redessiné, comme pour la langue
        repaint();
    };
    add(0, TR("Taille des écritures"), TR("Agrandit les écritures de tout le logiciel. S'il manque de place, le texte rapetisse un peu."), sizeSeg);
    // 1. lecture & tempo
    add(1, TR("Tempo de chaque loop (ORIGINAL)"),
        TR("Chaque loop joue à son propre BPM, aussi à l'enregistrement et à l'export. Éteint : le tempo du projet."), toggle(ids::presetBpm));
    auto* passage = new ChoiceRow(proc, ids::switchQ, {"MESURE", "TEMPS", "DIRECT"});
    owned.add(passage);
    add(1, TR("Passage d'une loop à l'autre"), TR("Moment où la nouvelle loop entre pendant la lecture."), passage);
    add(1, TR("Fondu enchaîné"), TR("L'ancienne loop s'efface pendant que la nouvelle monte."), toggle(ids::xfade));
    countIn = new ui::HwButton(juce::String::fromUTF8("ACTIF"), ui::HwButton::Style::Amber);
    owned.add(countIn);
    countIn->onClick = [this] {
        proc.setCountInTrim(!africanloops::trimCountIn());
        refresh();
    };
    add(1, TR("Couper le décompte aux baguettes"),
        TR("« Tac, tac, tac, tac » au début des beats : la loop commence sur le vrai premier temps."), countIn);
    add(1, TR("Signature automatique"),
        TR("Le logiciel reconnaît la mesure de chaque loop (4/4, 3/4, 6/8) et règle la signature tout seul."), toggle(ids::autoMeter));
    add(1, TR("Métronome"), TR("Clic sur les temps, accent sur le premier."), toggle(ids::metronome));
    // 2. bibliothèque
    add(2, TR("Dossier des loops"), TR("Toutes les loops du dossier sont analysées et rangées par style."), button(TR("CHANGER"), [this] {
            if (onChooseFolder) onChooseFolder();
        }));
    add(2, TR("Analyser à nouveau"), TR("Relit tout le dossier : tempo, percussions, styles. Les styles choisis à la main sont gardés."),
        button(TR("ANALYSER"), [this] {
            const auto d = proc.libraryFolder();
            if (d.isDirectory()) proc.scanFolderAsync(d, true);
        }));
    // 3. Ableton / DAW
    add(3, "Ableton Link", TR("Même tempo et mêmes mesures que les autres logiciels Link."), toggle(ids::link));
    add(3, TR("Enregistrer les changements de loop"),
        TR("Ableton : bouton Automation Arm allumé, puis enregistrement. Logic : automation en Latch ou Touch. Chaque loop revient à sa place."),
        nullptr);
    add(3, TR("Barre d'espace"), TR("Dans Ableton, elle reste à Ableton (Play / Stop) : le plugin suit."), nullptr);
    // 4. enregistrement
    add(4, TR("Dossier des enregistrements (● REC)"), TR("Documents / African Loops / Enregistrements"),
        button(TR("OUVRIR"), [] {
            auto d = AfricanLoopsProcessor::recordingsFolder();
            d.createDirectory();
            d.startAsProcess();
        }));
    add(4, TR("Originaux des loops modifiées"), TR("Documents / African Loops / Originaux"), button(TR("OUVRIR"), [] {
            auto d = LoopEditorPage::originalsFolder();
            d.createDirectory();
            d.startAsProcess();
        }));
    // 6. licence
    add(6, TR("Licence"), TR("Code de cet ordinateur et activation."), button(TR("VOIR"), [this] {
            if (onLicence) onLicence();
        }));
    buildAudio();
    for (auto& l : lines)
        if (l.control) addChildComponent(l.control);
    refresh();
    showSection(1);
}

// ---------------------------------------------------------------- sortie audio (logiciel autonome)

namespace {
juce::String bufferText(int n, double sr) { return juce::String(n) + "  (" + juce::String(sr > 0 ? n * 1000.0 / sr : 0, 1) + " ms)"; }

template <typename F>
void showMenu(juce::Component* target, const juce::StringArray& items, const juce::String& current, F choose) {
    juce::PopupMenu m;
    for (int i = 0; i < items.size(); ++i) m.addItem(i + 1, items[i], true, items[i] == current);
    juce::Component::SafePointer<juce::Component> safe(target);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target), [safe, items, choose](int r) {
        if (safe != nullptr && r > 0) choose(r - 1, items[r - 1]);
    });
}
}  // namespace

void SettingsPage::buildAudio() {
    if (audioout::devices() == nullptr) {  // dans Ableton, Logic… : c'est le logiciel hôte qui gère la carte son
        add(7, TR("Carte son"), TR("Dans un logiciel de musique, la carte son se règle dans ce logiciel (Préférences › Audio)."), nullptr);
        return;
    }
    audioout::startWatchdog();
    auto pick = [&] {
        auto* b = new PickButton();
        owned.add(b);
        return b;
    };
    pDriver = pick();
    pDevice = pick();
    pOutputs = pick();
    pRate = pick();
    pBuffer = pick();
    pDriver->onPick = [this] {
        auto* dm = audioout::devices();
        if (!dm) return;
        juce::StringArray names;
        for (auto* t : dm->getAvailableDeviceTypes()) names.add(t->getTypeName());
        showMenu(pDriver, names, dm->getCurrentAudioDeviceType(), [this](int, const juce::String& n) {
            if (auto* d = audioout::devices()) d->setCurrentAudioDeviceType(n, true);
            refreshAudio();
        });
    };
    pDevice->onPick = [this] {
        auto* dm = audioout::devices();
        if (!dm || !dm->getCurrentDeviceTypeObject()) return;
        auto* type = dm->getCurrentDeviceTypeObject();
        type->scanForDevices();
        showMenu(pDevice, type->getDeviceNames(false), dm->getAudioDeviceSetup().outputDeviceName, [this](int, const juce::String& n) {
            if (auto* d = audioout::devices()) {
                auto st = d->getAudioDeviceSetup();
                st.outputDeviceName = n;
                st.useDefaultOutputChannels = true;
                d->setAudioDeviceSetup(st, true);
            }
            refreshAudio();
        });
    };
    pOutputs->onPick = [this] {
        auto* dm = audioout::devices();
        auto* dev = dm ? dm->getCurrentAudioDevice() : nullptr;
        if (!dev) return;
        const auto ch = dev->getOutputChannelNames();
        juce::StringArray pairs;
        for (int i = 0; i + 1 < ch.size(); i += 2) pairs.add(juce::String(i + 1) + "-" + juce::String(i + 2) + "   (" + ch[i] + " / " + ch[i + 1] + ")");
        if (pairs.isEmpty()) pairs.add("1");
        showMenu(pOutputs, pairs, pOutputs->getButtonText(), [this](int i, const juce::String&) {
            if (auto* d = audioout::devices()) {
                auto st = d->getAudioDeviceSetup();
                st.useDefaultOutputChannels = false;
                st.outputChannels.clear();
                st.outputChannels.setRange(i * 2, 2, true);
                d->setAudioDeviceSetup(st, true);
            }
            refreshAudio();
        });
    };
    pRate->onPick = [this] {
        auto* dm = audioout::devices();
        auto* dev = dm ? dm->getCurrentAudioDevice() : nullptr;
        if (!dev) return;
        juce::StringArray items;
        for (auto r : dev->getAvailableSampleRates()) items.add(juce::String((int)r) + " Hz");
        showMenu(pRate, items, pRate->getButtonText(), [this](int, const juce::String& t) {
            if (auto* d = audioout::devices()) {
                auto st = d->getAudioDeviceSetup();
                st.sampleRate = t.getIntValue();
                d->setAudioDeviceSetup(st, true);
            }
            refreshAudio();
        });
    };
    pBuffer->onPick = [this] {
        auto* dm = audioout::devices();
        auto* dev = dm ? dm->getCurrentAudioDevice() : nullptr;
        if (!dev) return;
        juce::StringArray items;
        for (auto n : dev->getAvailableBufferSizes()) items.add(bufferText(n, dev->getCurrentSampleRate()));
        showMenu(pBuffer, items, pBuffer->getButtonText(), [this](int, const juce::String& t) {
            if (auto* d = audioout::devices()) {
                auto st = d->getAudioDeviceSetup();
                st.bufferSize = t.getIntValue();
                d->setAudioDeviceSetup(st, true);
            }
            refreshAudio();
        });
    };
    add(7, TR("Pilote"), TR("Windows : WASAPI (Windows Audio), DirectSound ou ASIO (le plus rapide). Mac : CoreAudio."), pDriver);
    add(7, TR("Carte son"), TR("La sortie qui joue les loops (carte son, casque, table de mixage USB)."), pDevice);
    add(7, TR("Sorties"), TR("Paire de sorties de la carte son (1-2, 3-4…), par exemple vers la console de l'église."), pOutputs);
    add(7, TR("Fréquence"), TR("44100 ou 48000 Hz conviennent. Même valeur que la console si possible."), pRate);
    add(7, TR("Tampon"), TR("Plus petit : réaction plus rapide. Plus grand : plus sûr si le son craque. 256 est un bon choix."), pBuffer);
    pPanel = new ui::HwButton(TR("OUVRIR"), ui::HwButton::Style::Plain);
    owned.add(pPanel);
    pPanel->onClick = [this] {
        auto* dm = audioout::devices();
        auto* dev = dm ? dm->getCurrentAudioDevice() : nullptr;
        if (dev && dev->hasControlPanel() && dev->showControlPanel()) {
            dm->closeAudioDevice();  // le pilote a changé ses réglages : on rouvre
            dm->restartLastAudioDevice();
        }
        refreshAudio();
    };
    add(7, TR("Réglages du pilote"), TR("Fenêtre du pilote ASIO de la carte son (tampon, sorties)."), pPanel);
    auto* test = new ui::HwButton(TR("ÉCOUTER"), ui::HwButton::Style::Plain);
    owned.add(test);
    test->onClick = [] {
        if (auto* dm = audioout::devices()) dm->playTestSound();
    };
    add(7, TR("Son de test"), TR("Un bip court sur la sortie choisie, pour vérifier le branchement."), test);
}

void SettingsPage::refreshAudio() {
    auto* dm = audioout::devices();
    if (!dm || !pDriver) return;
    auto* dev = dm->getCurrentAudioDevice();
    const auto st = dm->getAudioDeviceSetup();
    pDriver->setButtonText(dm->getCurrentAudioDeviceType());
    pDevice->setButtonText(dev ? dev->getName() : juce::String("-"));
    juce::String outs = "-";
    if (dev) {
        const auto active = dev->getActiveOutputChannels();
        const int first = active.findNextSetBit(0);
        if (first >= 0) outs = juce::String(first + 1) + "-" + juce::String(first + 2);
    }
    pOutputs->setButtonText(outs);
    pRate->setButtonText(dev ? juce::String((int)dev->getCurrentSampleRate()) + " Hz" : juce::String("-"));
    pBuffer->setButtonText(dev ? bufferText(dev->getCurrentBufferSizeSamples(), dev->getCurrentSampleRate()) : juce::String("-"));
    pPanel->setEnabled(dev && dev->hasControlPanel());
    juce::ignoreUnused(st);
    const auto s = audioout::status();
    if (s != audioStatus) {
        audioStatus = s;
        repaint();
    }
}

void SettingsPage::add(int s, const juce::String& title, const juce::String& help, juce::Component* c) { lines.push_back({title, help, c, s}); }

void SettingsPage::refresh() {
    if (langSeg) langSeg->setSelected((int)lang::current());
    if (sizeSeg) sizeSeg->setSelected(ui::textSize());
    if (countIn) countIn->setToggleState(africanloops::trimCountIn(), juce::dontSendNotification);
    refreshAudio();
    repaint();
}

void SettingsPage::showSection(int s) {
    section = s;
    for (int i = 0; i < tabs.size(); ++i) tabs[i]->setToggleState(i == s, juce::dontSendNotification);
    for (auto& l : lines)
        if (l.control) l.control->setVisible(l.section == s);
    if (s == 7 && pDriver) startTimer(1000);
    else stopTimer();
    refresh();
    resized();
}

void SettingsPage::resized() {
    close.setBounds(getWidth() - 14 - 110, 12, 110, 30);
    // SORTIE AUDIO juste sous GÉNÉRAL
    for (int i = 0; i < tabs.size(); ++i) {
        const int pos = i == 7 ? 1 : i >= 1 ? i + 1 : i;
        tabs[i]->setBounds(14, 60 + pos * 42, 220, 34);
    }
    int y = 104;
    for (auto& l : lines) {
        if (l.section != section) continue;
        if (l.control) {
            const int w = dynamic_cast<Seg*>(l.control) ? 400 : dynamic_cast<PickButton*>(l.control) ? 340
                          : dynamic_cast<ChoiceRow*>(l.control) ? 300 : 120;
            l.control->setBounds(getWidth() - 34 - w, y + 16, w, 30);
        }
        y += 72;
    }
}

void SettingsPage::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    pagePanel(g, b);
    pageTitle(g, TR("PARAMÈTRES"), "African Loops Pro 1.0  -  by JB Praise");
    g.setColour(col::line);
    g.drawLine(248, 50, 248, b.getHeight() - 10);
    const char* heads[] = {"GÉNÉRAL", "LECTURE & TEMPO", "BIBLIOTHÈQUE", "ABLETON / DAW", "ENREGISTREMENT", "MODIFIER UNE LOOP", "LICENCE", "SORTIE AUDIO"};
    ui::drawEngraved(g, TR(heads[section]), {264, 64, 500, 24}, 13.f, juce::Justification::centredLeft, col::amber);
    int y = 104;
    for (const auto& l : lines) {
        if (l.section != section) continue;
        auto r = juce::Rectangle<float>(264, (float)y, b.getWidth() - 264 - 20, 62);
        ui::drawLcd(g, r, 6);
        g.setColour(juce::Colours::white);
        g.setFont(ui::font(13.5f, true));
        ui::fitText(g, l.title, r.reduced(16, 0).withHeight(30).translated(0, 6), juce::Justification::centredLeft, true);
        g.setColour(col::lcdDim);
        g.setFont(ui::font(11.5f));
        g.drawFittedText(l.help, r.reduced(16, 0).withTrimmedTop(30).withTrimmedRight(l.control ? (float)l.control->getWidth() + 30.f : 0.f).toNearestInt(),
                         juce::Justification::topLeft, 2);
        y += 72;
    }
    if (section == 7 && audioStatus.isNotEmpty())
        ui::drawGlowText(g, audioStatus, juce::Rectangle<float>(264, (float)y + 4, b.getWidth() - 284, 24), ui::font(12.5f, true), col::amber,
                         juce::Justification::centredLeft);
    if (section == 6) {
        const auto st = Licence::get().status();
        juce::String t = st.state == Licence::State::Licensed ? TR("Activée sur cet ordinateur.")
                         : st.state == Licence::State::Demo ? TR("Démo : ") + Licence::formatLeft(st.demoLeftSeconds)
                                                            : TR("Pas encore activée.");
        ui::drawGlowText(g, t + "   " + Licence::get().code(), juce::Rectangle<float>(264, (float)y + 6, 600, 24), ui::font(13.f, true), col::amber,
                         juce::Justification::centredLeft);
    }
}
