#include "Settings.h"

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
    g.drawText(tag, juce::Rectangle<float>(14, 14, w, 26), juce::Justification::centred);
    g.setColour(col::lcdDim);
    g.setFont(ui::font(12.5f));
    g.drawText(sub, juce::Rectangle<float>(w + 26, 14, 500, 26), juce::Justification::centredLeft);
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
        g.drawText(lang::tr(labels[i]), r, juce::Justification::centred, true);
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
    list.setModel(nullptr);
}

void LoopEditorPage::visibilityChanged() {
    if (isVisible()) {
        rebuildList();
        if (file == juce::File())
            if (auto c = proc.current()) open(c->file);  // la loop en cours, tout de suite
        startTimerHz(20);
    } else {
        stopTimer();
    }
}

void LoopEditorPage::timerCallback() { repaint(waveArea()); }

void LoopEditorPage::rebuildList() {
    rows.clear();
    auto lib = proc.library();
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
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.check && !b.check; });
    list.updateContent();
    list.repaint();
}

void LoopEditorPage::paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) {
    if (row < 0 || row >= rows.size()) return;
    const auto& r = rows.getReference(row);
    const bool cur = r.file == file;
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
    g.drawText(r.name, 10, 0, w - 70, h, juce::Justification::centredLeft, true);
    if (r.check) {
        g.setColour(col::red.withAlpha(0.9f));
        g.fillEllipse((float)w - 62, h / 2.f - 3, 6, 6);
        g.setFont(ui::font(9.5f));
        g.drawText(TR("à caler"), w - 54, 0, 50, h, juce::Justification::centredLeft);
    } else {
        g.setColour(col::amber);
        g.setFont(ui::font(11.f, true));
        g.drawText(r.bpm > 0 ? juce::String((int)std::lround(r.bpm)) : juce::String("--"), w - 46, 0, 38, h, juce::Justification::centredRight);
    }
}

void LoopEditorPage::listBoxItemClicked(int row, const juce::MouseEvent&) {
    if (row >= 0 && row < rows.size()) open(rows.getReference(row).file);
}

bool LoopEditorPage::open(const juce::File& f) {
    Audio a;
    juce::String err;
    {
        africanloops::KeepCountIn keep;  // on montre le fichier tel qu'il est, décompte compris
        if (!AfricanLoopsProcessor::loadAudio(f, a, err)) {
            status = err;
            statusOk = false;
            repaint();
            return false;
        }
    }
    file = f;
    raw = std::move(a);
    // attaques (pour l'aimant des repères) et calage proposé
    auto info = africanloops::analyse(raw, "");
    hits.clear();
    for (const auto& h : info.hits) hits.push_back(h.time);
    viewFrom = 0;
    viewTo = std::max(0.1, raw.seconds());
    autoAlign();
    origBpm = bpm;
    origStart = startSec;
    origBars = bars;
    status = TR("Calage proposé. Vérifiez à l'écoute, ajustez si besoin, puis enregistrez.");
    statusOk = true;
    list.repaint();
    refreshPeaks();
    return true;
}

void LoopEditorPage::autoAlign() {
    if (raw.frames() == 0) return;
    // 1. premier temps : après le décompte aux baguettes, sinon la première attaque franche
    const int c = trimCount.getToggleState() ? africanloops::countInLength(raw) : 0;
    startSec = c > 0 ? (double)c / raw.rate : (!hits.empty() && hits.front() < 0.6 ? hits.front() : 0.0);
    // 2. tempo exact du morceau à partir de ce premier temps
    Audio rest;
    rest.rate = raw.rate;
    const auto from = (size_t)std::lround(startSec * raw.rate);
    rest.L.assign(raw.L.begin() + (long)std::min(from, raw.L.size()), raw.L.end());
    rest.R.assign(raw.R.begin() + (long)std::min(from, raw.R.size()), raw.R.end());
    const auto info = africanloops::analyse(rest, file.getFileName().toStdString());
    if (info.tempo.bpm > 0) bpm = info.tempo.bpm;
    if (std::abs(bpm - std::round(bpm)) < 0.1) bpm = std::round(bpm);  // tempos de studio : nombres entiers
    sig = 0;
    sigSeg.setSelected(0);
    // 3. longueur : le plus grand nombre de mesures entier (1, 2, 4, 8) qui tient dans le son
    const double avail = raw.seconds() - startSec;
    bars = 1;
    for (int b : {8, 4, 2, 1})
        if (b * barSeconds() <= avail + 0.03) {
            bars = b;
            break;
        }
    changed();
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

juce::Rectangle<int> LoopEditorPage::waveArea() const { return {300, 108, getWidth() - 314, getHeight() - 108 - 196}; }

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
    // nom de la loop
    g.setColour(juce::Colours::white);
    g.setFont(ui::font(14.f, true));
    g.drawText(file == juce::File() ? TR("Choisissez une loop dans la liste") : file.getFileNameWithoutExtension(),
               juce::Rectangle<int>(300, 18, 560, 22).translated(260, -4), juce::Justification::centredLeft, true);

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
                g.drawText(juce::String(i / (int)beatsPerBar() + 1), juce::Rectangle<float>(x + 4, wa.getY() + 2, 30, 12), juce::Justification::left);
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
            g.drawText(t, r, juce::Justification::centred);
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
    } else {
        ui::drawGlowText(g, TR("Choisissez une loop dans la liste"), wa, ui::font(14.f, true), col::lcdDim);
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
    g.drawFittedText(status, juce::Rectangle<int>(604, ty + 84, getWidth() - 604 - 14, 40), juce::Justification::centredLeft, 2);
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
    if (raw.frames() == 0 || file == juce::File()) return false;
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
    // la bibliothèque relit la loop (tempo écrit dans le fichier) et elle rejoue tout de suite
    const auto folder = proc.libraryFolder();
    if (folder.isDirectory()) proc.scanFolderAsync(folder, true);
    proc.chooseLoop(dest);
    file = dest;
    open(dest);
    return true;
}

// ====================================================================== paramètres

SettingsPage::SettingsPage(AfricanLoopsProcessor& p) : proc(p) {
    setOpaque(true);
    addAndMakeVisible(close);
    close.onClick = [this] {
        if (onClose) onClose();
    };
    const char* names[] = {"GÉNÉRAL", "LECTURE & TEMPO", "BIBLIOTHÈQUE", "ABLETON / DAW", "ENREGISTREMENT", "MODIFIER UNE LOOP", "LICENCE"};
    for (int i = 0; i < 7; ++i) {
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
    // 1. lecture & tempo
    add(1, TR("Tempo de chaque loop (PRESET)"),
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
    for (auto& l : lines)
        if (l.control) addChildComponent(l.control);
    refresh();
    showSection(1);
}

void SettingsPage::add(int s, const juce::String& title, const juce::String& help, juce::Component* c) { lines.push_back({title, help, c, s}); }

void SettingsPage::refresh() {
    if (langSeg) langSeg->setSelected((int)lang::current());
    if (countIn) countIn->setToggleState(africanloops::trimCountIn(), juce::dontSendNotification);
    repaint();
}

void SettingsPage::showSection(int s) {
    section = s;
    for (int i = 0; i < tabs.size(); ++i) tabs[i]->setToggleState(i == s, juce::dontSendNotification);
    for (auto& l : lines)
        if (l.control) l.control->setVisible(l.section == s);
    refresh();
    resized();
}

void SettingsPage::resized() {
    close.setBounds(getWidth() - 14 - 110, 12, 110, 30);
    for (int i = 0; i < tabs.size(); ++i) tabs[i]->setBounds(14, 60 + i * 42, 220, 34);
    int y = 104;
    for (auto& l : lines) {
        if (l.section != section) continue;
        if (l.control) {
            const int w = dynamic_cast<Seg*>(l.control) ? 400 : dynamic_cast<ChoiceRow*>(l.control) ? 300 : 120;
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
    const char* heads[] = {"GÉNÉRAL", "LECTURE & TEMPO", "BIBLIOTHÈQUE", "ABLETON / DAW", "ENREGISTREMENT", "MODIFIER UNE LOOP", "LICENCE"};
    ui::drawEngraved(g, TR(heads[section]), {264, 64, 500, 24}, 13.f, juce::Justification::centredLeft, col::amber);
    int y = 104;
    for (const auto& l : lines) {
        if (l.section != section) continue;
        auto r = juce::Rectangle<float>(264, (float)y, b.getWidth() - 264 - 20, 62);
        ui::drawLcd(g, r, 6);
        g.setColour(juce::Colours::white);
        g.setFont(ui::font(13.5f, true));
        g.drawText(l.title, r.reduced(16, 0).withHeight(30).translated(0, 6), juce::Justification::centredLeft, true);
        g.setColour(col::lcdDim);
        g.setFont(ui::font(11.5f));
        g.drawFittedText(l.help, r.reduced(16, 0).withTrimmedTop(30).withTrimmedRight(l.control ? 430.f : 0.f).toNearestInt(),
                         juce::Justification::topLeft, 2);
        y += 72;
    }
    if (section == 6) {
        const auto st = Licence::get().status();
        juce::String t = st.state == Licence::State::Licensed ? TR("Activée sur cet ordinateur.")
                         : st.state == Licence::State::Demo ? TR("Démo : ") + Licence::formatLeft(st.demoLeftSeconds)
                                                            : TR("Pas encore activée.");
        ui::drawGlowText(g, t + "   " + Licence::get().code(), juce::Rectangle<float>(264, (float)y + 6, 600, 24), ui::font(13.f, true), col::amber,
                         juce::Justification::centredLeft);
    }
}
