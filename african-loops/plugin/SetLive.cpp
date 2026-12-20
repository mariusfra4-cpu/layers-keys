#include "SetLive.h"
#include "AppFolder.h"

#include "Lang.h"
#include "PluginEditor.h"

using namespace ui;
using africanloops::Library;

// ====================================================================== sets enregistrés

juce::File LiveSet::folder() {
    return africanloops::appFolder().getChildFile("Sets");
}

juce::StringArray LiveSet::list() {
    juce::StringArray out;
    for (const auto& f : folder().findChildFiles(juce::File::findFiles, false, "*.alset")) {
        auto v = juce::JSON::parse(f.loadFileAsString());
        out.add(v["name"].toString().isNotEmpty() ? v["name"].toString() : f.getFileNameWithoutExtension());
    }
    out.sortNatural();
    return out;
}

juce::String LiveSet::lastUsed() { return folder().getChildFile("dernier.txt").loadFileAsString().trim(); }

LiveSet LiveSet::starter(const juce::String& name) {
    LiveSet s;
    s.name = name;
    for (auto* r : {"ENTRÉE", "LOUANGE", "ADORATION", "SORTIE"}) {
        Row row;
        row.name = lang::tr(juce::String::fromUTF8(r));
        s.rows.push_back(row);
    }
    return s;
}

LiveSet LiveSet::load(const juce::String& name) {
    LiveSet s;
    s.name = name;
    auto v = juce::JSON::parse(folder().getChildFile(juce::File::createLegalFileName(name) + ".alset").loadFileAsString());
    if (auto* rows = v["rows"].getArray())
        for (const auto& r : *rows) {
            Row row;
            row.name = r["name"].toString();
            if (auto* pads = r["pads"].getArray())
                for (int i = 0; i < kPads && i < pads->size(); ++i) row.pads[(size_t)i] = (*pads)[i].toString();
            s.rows.push_back(row);
        }
    if (s.rows.empty()) s = starter(name);
    return s;
}

bool LiveSet::save() const {
    if (name.isEmpty()) return false;
    folder().createDirectory();
    auto* o = new juce::DynamicObject();
    o->setProperty("name", name);
    juce::Array<juce::var> rs;
    for (const auto& r : rows) {
        auto* ro = new juce::DynamicObject();
        ro->setProperty("name", r.name);
        juce::Array<juce::var> pads;
        for (const auto& p : r.pads) pads.add(p);
        ro->setProperty("pads", pads);
        rs.add(juce::var(ro));
    }
    o->setProperty("rows", rs);
    folder().getChildFile("dernier.txt").replaceWithText(name);
    return file().replaceWithText(juce::JSON::toString(juce::var(o)));
}

// ====================================================================== page

namespace {
juce::String bpmShort(double b) { return b <= 0 ? juce::String("--") : juce::String((int)std::lround(b)); }

void askName(const juce::String& title, const juce::String& initial, std::function<void(const juce::String&)> done) {
    auto* w = new juce::AlertWindow(title, TR("Nom :"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("t", initial);
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton(TR("Annuler"), 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->enterModalState(true, juce::ModalCallbackFunction::create([w, done](int r) {
                           auto t = w->getTextEditorContents("t").trim();
                           if (r == 1 && t.isNotEmpty()) done(t);
                       }),
                       true);
}

// couleur d'une rangée (repère visuel de loin, sur scène)
juce::Colour rowColour(int i) {
    static const juce::uint32 c[] = {0xffff9f1c, 0xff5fd16a, 0xff4fb3ff, 0xffc79bff, 0xffff6b8b, 0xffe8f06a, 0xff4fe0c8, 0xffff7a45};
    return juce::Colour(c[(size_t)i % 8]);
}
}  // namespace

SetLivePage::SetLivePage(AfricanLoopsProcessor& p) : proc(p), current(p.liveSet()) {
    setOpaque(true);
    for (auto* b : {&setsButton, &addRow, &favorites, &stopButton, &playButton, &close, &fill}) addAndMakeVisible(b);
    addAndMakeVisible(passage);
    fill.setTooltip(juce::String::fromUTF8("Remplir le set : la bibliothèque reste visible au-dessus, glissez les loops dans les cases"));
    fill.onClick = [this] { setFillMode(!fillMode); };
    setsButton.onClick = [this] { setsMenu(); };
    addRow.onClick = [this] {
        LiveSet::Row r;
        r.name = TR("RANGÉE") + " " + juce::String((int)current.rows.size() + 1);
        current.rows.push_back(r);
        changed();
    };
    favorites.setTooltip(juce::String::fromUTF8("Ajouter une rangée avec vos loops préférées (étoile ★ dans la bibliothèque)"));
    favorites.onClick = [this] { addFavoritesRow(); };
    stopButton.setTooltip(juce::String::fromUTF8("Arrêt (en fondu si FADE est allumé)"));
    stopButton.onClick = [this] { stopAll(); };
    playButton.onClick = [this] { proc.setPlaying(!proc.isPlaying()); };
    close.onClick = [this] {
        if (onClose) onClose();
    };
    startTimerHz(15);
}

SetLivePage::~SetLivePage() { stopTimer(); }

void SetLivePage::openSet(const juce::String& name) {
    current = LiveSet::load(name);
    current.save();
    scroll = 0;
    repaint();
}

void SetLivePage::changed() {
    current.save();
    repaint();
}

juce::Rectangle<int> SetLivePage::gridArea() const { return getLocalBounds().reduced(14, 0).withTrimmedTop(topOfGrid()).withTrimmedBottom(26); }

void SetLivePage::setFillMode(bool on) {
    fillMode = on;
    fill.setToggleState(on, juce::dontSendNotification);
    stopButton.setVisible(!on);
    playButton.setVisible(!on);
    passage.setVisible(!on);
    scroll = 0;
    if (onFillMode) onFillMode(on);
    resized();
    repaint();
}

juce::Rectangle<int> SetLivePage::rowHeaderBounds(int row) const {
    auto g = gridArea();
    return {g.getX(), g.getY() + (row - scroll) * rowHeight(), 150, rowHeight() - 8};
}

juce::Rectangle<int> SetLivePage::padBounds(int row, int pad) const {
    auto g = gridArea();
    const int x0 = g.getX() + 158, w = (g.getRight() - x0 + 8) / LiveSet::kPads;
    return {x0 + pad * w, g.getY() + (row - scroll) * rowHeight(), w - 8, rowHeight() - 8};
}

SetLivePage::Cell SetLivePage::cellAt(juce::Point<int> p) const {
    if (!gridArea().contains(p)) return {};
    const int row = scroll + (p.y - gridArea().getY()) / rowHeight();
    if (row < 0 || row >= (int)current.rows.size()) return {};
    if (rowHeaderBounds(row).contains(p)) return {row, -1};
    for (int i = 0; i < LiveSet::kPads; ++i)
        if (padBounds(row, i).contains(p)) return {row, i};
    return {};
}

void SetLivePage::resized() {
    auto top = getLocalBounds().reduced(14, 10).withHeight(34);
    close.setBounds(top.removeFromRight(110));
    top.removeFromRight(8);
    fill.setBounds(top.removeFromRight(110));
    top.removeFromRight(8);
    setsButton.setBounds(top.removeFromRight(130));
    top.removeFromRight(8);
    favorites.setBounds(top.removeFromRight(130));
    top.removeFromRight(8);
    addRow.setBounds(top.removeFromRight(100));
    auto t2 = getLocalBounds().reduced(14, 0).withTrimmedTop(56).withHeight(44);
    playButton.setBounds(t2.removeFromRight(90));
    t2.removeFromRight(8);
    stopButton.setBounds(t2.removeFromRight(130));
    t2.removeFromRight(10);
    passage.setBounds(t2.removeFromRight(220).withSizeKeepingCentre(220, 30));
}

juce::String SetLivePage::padTitle(const juce::String& path) const { return juce::File(path).getFileNameWithoutExtension(); }

double SetLivePage::padBpm(const juce::String& path) const {
    std::shared_ptr<const africanloops::Library> holder;
    if (auto* e = proc.findEntry(juce::File(path), holder)) return e->info.tempo.bpm;
    return 0;
}

juce::String SetLivePage::padStyle(const juce::String& path) const {
    std::shared_ptr<const africanloops::Library> holder;
    if (auto* e = proc.findEntry(juce::File(path), holder)) return lang::tr(juce::String::fromUTF8(e->category.c_str()));
    return {};
}

void SetLivePage::launch(int row, int pad) {
    if (row < 0 || row >= (int)current.rows.size() || pad < 0 || pad >= LiveSet::kPads) return;
    const auto path = current.rows[(size_t)row].pads[(size_t)pad];
    juce::File f(path);
    if (path.isEmpty() || !AfricanLoopsProcessor::loopExists(f)) return;
    const bool stopping = proc.trackOf(f) >= 0 && proc.isPlaying();  // re-clic : elle s'arrête
    proc.requestLiveSlot(row, pad);  // enregistré par Ableton (automation « Set Live »)
    queued = stopping ? juce::String() : path;
    repaint();
}

void SetLivePage::stopAll() {
    proc.setPlaying(false);
    queued.clear();
    repaint();
}

void SetLivePage::addFavoritesRow() {
    LiveSet::Row r;
    r.name = TR("FAVORIS");
    int n = 0;
    for (const auto& lib : {proc.builtInLibrary(), proc.library()})
        if (lib)
            for (const auto& e : lib->entries)
                if (e.favorite && n < LiveSet::kPads)
                    r.pads[(size_t)n++] = juce::File(juce::String::fromUTF8(lib->root.c_str())).getChildFile(juce::String::fromUTF8(e.path.c_str())).getFullPathName();
    if (n == 0) {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, TR("Aucune loop préférée"),
                                               TR("Mettez une étoile ★ sur vos loops dans la bibliothèque, puis recommencez."));
        return;
    }
    current.rows.push_back(r);
    changed();
}

void SetLivePage::timerCallback() {
    ++ticks;
    const bool b = (ticks / 4) % 2 == 0;  // clignotement de la case qui attend sa mesure
    if (b != blink || proc.isPlaying()) {
        blink = b;
        repaint();
    }
    if (queued.isNotEmpty()) {
        const int t = proc.trackOf(juce::File(queued));
        if (t >= 0 && !proc.switchPending() && !proc.isLoading()) queued.clear();  // elle joue
    }
}

void SetLivePage::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff26241f), 0, 0, juce::Colour(0xff141311), 0, b.getHeight(), false));
    g.fillAll();
    g.setColour(juce::Colours::black);
    g.drawRoundedRectangle(b.reduced(0.5f), 8, 1);
    // titre
    g.setColour(juce::Colour(0xffff9f1c));
    g.fillRoundedRectangle(14, 14, 92, 26, 5);
    g.setColour(juce::Colour(0xff2a1600));
    g.setFont(ui::font(12.f, true).withExtraKerningFactor(0.14f));
    ui::fitText(g, "SET LIVE", 14, 14, 92, 26, juce::Justification::centred);
    g.setColour(juce::Colour(0xfff3e7d3));
    g.setFont(ui::font(17.f, true));
    ui::fitText(g, current.name, 118, 12, 380, 30, juce::Justification::centredLeft, true);

    if (fillMode) {
        g.setColour(col::lcdDim);
        g.setFont(ui::font(10.5f));
        ui::fitText(g, TR("Glissez les loops de la bibliothèque (au-dessus) dans les cases."), getLocalBounds().withTop(getHeight() - 22).reduced(14, 0),
                   juce::Justification::centredLeft, true);
        paintGrid(g);
        return;
    }
    // bandeau : loop en cours, tempo, temps de la mesure
    auto info = juce::Rectangle<float>(14, 56, b.getWidth() - 28 - 240 - 230, 44);
    ui::drawLcd(g, info, 6);
    auto c = proc.current();
    const double bpm = proc.displayedBPM();
    const int bpb = juce::jlimit(1, 8, (int)std::lround(proc.barBeats()));  // 4/4, 3/4, 6/8 : la mesure de la loop
    const double beats = c && c->info.tempo.beats > 0 ? c->info.tempo.beats : 4;
    const int beat = (int)std::floor(std::fmod(proc.playheadPosition() * beats, (double)bpb));
    // les loops qui jouent ensemble (une par tranche)
    juce::StringArray playingNames;
    for (int i = 0; i < africanloops::kNumTracks; ++i)
        if (auto ci = proc.currentOf(i)) playingNames.add(ci->file.getFileNameWithoutExtension());
    juce::String now = playingNames.isEmpty() ? TR("Cliquez sur une case pour lancer une loop") : playingNames.joinIntoString("  +  ");
    ui::drawGlowText(g, now, info.withTrimmedLeft(14).withTrimmedRight(260), ui::font(16.f, true), juce::Colours::white,
                     juce::Justification::centredLeft);
    ui::drawGlowText(g, bpmShort(bpm) + " BPM", info.withTrimmedLeft(info.getWidth() - 250).withWidth(100), ui::font(18.f, true), col::amber);
    for (int i = 0; i < bpb; ++i) {
        const float step = std::min(34.f, 136.f / bpb);
        auto r = juce::Rectangle<float>(info.getRight() - 142 + i * step, info.getY() + 11, step - 6, 22);
        const bool on = proc.isPlaying() && i == beat;
        g.setColour(on ? (i == 0 ? col::amber : col::green) : juce::Colour(0xff2a2118));
        g.fillRoundedRectangle(r, 4);
    }
    if (proc.isLinkActive() || proc.isTempoPushActive() || proc.isHostSynced()) {
        g.setColour(col::green);
        g.setFont(ui::font(9.f, true));
        ui::fitText(g, proc.isHostSynced() ? TR("CALÉ SUR L'HÔTE") : "LINK", info.withTrimmedLeft(info.getWidth() - 150).withHeight(12).translated(0, -12),
                   juce::Justification::centredLeft);
    }

    paintGrid(g);
    g.setColour(juce::Colour(0xff8a8073));
    g.setFont(ui::font(10.5f));
    ui::fitText(g, TR("Clic : la loop part avec les autres, calée sur le temps. Re-clic : elle s'arrête. Clic droit : options."),
               getLocalBounds().withTop(getHeight() - 22).reduced(14, 0), juce::Justification::centredLeft, true);
}

void SetLivePage::paintGrid(juce::Graphics& g) {
    // grille
    g.saveState();
    g.reduceClipRegion(gridArea());
    const bool pending = proc.isLoading();
    for (int r = scroll; r < (int)current.rows.size(); ++r) {
        auto hb = rowHeaderBounds(r);
        if (hb.getY() > gridArea().getBottom()) break;
        const auto rc = rowColour(r);
        g.setColour(juce::Colour(0xff1d1a16));
        g.fillRoundedRectangle(hb.toFloat(), 6);
        g.setColour(rc);
        g.fillRoundedRectangle(hb.toFloat().withWidth(5), 2);
        g.setColour(juce::Colour(0xfff3e7d3));
        g.setFont(ui::font(13.f, true));
        g.drawFittedText(current.rows[(size_t)r].name, hb.reduced(14, 6), juce::Justification::centredLeft, 2);
        for (int i = 0; i < LiveSet::kPads; ++i) {
            auto pb = padBounds(r, i).toFloat();
            const auto& path = current.rows[(size_t)r].pads[(size_t)i];
            const bool isDrop = dropTarget.row == r && dropTarget.pad == i;
            if (path.isEmpty()) {
                g.setColour(isDrop ? rc.withAlpha(0.35f) : juce::Colour(0xff17140f));
                g.fillRoundedRectangle(pb, 6);
                g.setColour(isDrop ? rc : juce::Colour(0xff2c251c));
                g.drawRoundedRectangle(pb.reduced(0.5f), 6, 1);
                if (hover.row == r && hover.pad == i) {
                    g.setColour(juce::Colour(0xff6b5a44));
                    g.setFont(ui::font(10.f));
                    g.drawFittedText(TR("Glissez une loop ici"), pb.toNearestInt().reduced(6), juce::Justification::centred, 2);
                }
                continue;
            }
            const juce::File f(path);
            const int onTrack = proc.trackOf(f);
            const bool isCur = onTrack >= 0;
            const bool waiting = path == queued && (pending || !isCur);
            const bool playing = isCur && proc.isPlaying() && !waiting;
            juce::Colour base = playing ? col::green.darker(0.25f) : juce::Colour(0xff2b2722);
            if (waiting && blink) base = col::amber.darker(0.2f);
            g.setGradientFill(juce::ColourGradient(base.brighter(0.12f), 0, pb.getY(), base.darker(0.25f), 0, pb.getBottom(), false));
            g.fillRoundedRectangle(pb, 6);
            g.setColour(isDrop ? juce::Colours::white : rc.withAlpha(playing ? 1.f : 0.75f));
            g.fillRoundedRectangle(pb.withHeight(4), 2);
            if (hover.row == r && hover.pad == i) {
                g.setColour(juce::Colours::white.withAlpha(0.08f));
                g.fillRoundedRectangle(pb, 6);
            }
            if (playing) {  // numéro de la tranche qui la joue
                auto nb = juce::Rectangle<float>(pb.getRight() - 20, pb.getY() + 8, 14, 14);
                g.setColour(juce::Colour(0xff0b1a0d));
                g.fillEllipse(nb);
                g.setColour(col::green.brighter(0.4f));
                g.setFont(ui::font(9.f, true));
                ui::fitText(g, juce::String(onTrack + 1), nb.toNearestInt(), juce::Justification::centred);
            }
            if (playing) {  // avancée dans la boucle
                g.setColour(juce::Colours::black.withAlpha(0.35f));
                g.fillRect(pb.getX() + 6, pb.getBottom() - 8, pb.getWidth() - 12, 3.f);
                g.setColour(juce::Colours::white);
                g.fillRect(pb.getX() + 6, pb.getBottom() - 8, (pb.getWidth() - 12) * (float)proc.playheadPosition(), 3.f);
            }
            const bool dark = playing || (waiting && blink);
            g.setColour(dark ? juce::Colour(0xff0b1a0d) : juce::Colour(0xfff3e7d3));
            if (waiting && blink) g.setColour(juce::Colour(0xff2a1600));
            g.setFont(ui::font(11.5f, true));
            g.drawFittedText(padTitle(path), pb.toNearestInt().reduced(8, 8).withTrimmedBottom(16).withTrimmedRight(playing ? 14 : 0),
                             juce::Justification::topLeft, 2);
            g.setFont(ui::font(10.f, true));
            g.setColour(dark ? juce::Colour(0xff0b1a0d) : col::amber);
            if (waiting && blink) g.setColour(juce::Colour(0xff2a1600));
            juce::String foot = bpmShort(padBpm(path));
            if (waiting) foot = TR("À LA MESURE…");
            else if (!AfricanLoopsProcessor::loopExists(f)) foot = TR("FICHIER ABSENT");
            ui::fitText(g, foot, pb.toNearestInt().reduced(8, 0).withTrimmedBottom(10).withTrimmedTop((int)pb.getHeight() - 26),
                       juce::Justification::bottomLeft);
            if (!waiting && AfricanLoopsProcessor::loopExists(f)) {
                g.setColour(dark ? juce::Colour(0xff0b1a0d).withAlpha(0.7f) : col::lcdDim);
                g.setFont(ui::font(9.f));
                ui::fitText(g, padStyle(path), pb.toNearestInt().reduced(8, 0).withTrimmedBottom(10).withTrimmedTop((int)pb.getHeight() - 26),
                           juce::Justification::bottomRight, true);
            }
        }
    }
    g.restoreState();
    if (current.rows.size() > 0 && (int)current.rows.size() - scroll > gridArea().getHeight() / rowHeight()) {
        g.setColour(col::lcdDim);
        g.setFont(ui::font(10.f));
        ui::fitText(g, TR("Molette : autres rangées"), gridArea().withY(gridArea().getBottom()).withHeight(18), juce::Justification::centredRight);
    }
}

void SetLivePage::mouseDown(const juce::MouseEvent& e) {
    const auto c = cellAt(e.getPosition());
    if (c.row < 0) return;
    if (e.mods.isPopupMenu()) {
        if (c.pad < 0) rowMenu(c.row);
        else padMenu(c.row, c.pad);
        return;
    }
    if (c.pad >= 0) launch(c.row, c.pad);
}

void SetLivePage::mouseDoubleClick(const juce::MouseEvent& e) {
    const auto c = cellAt(e.getPosition());
    if (c.row >= 0 && c.pad < 0) {
        juce::Component::SafePointer<SetLivePage> safe(this);
        const int r = c.row;
        askName(TR("Renommer la rangée"), current.rows[(size_t)r].name, [safe, r](const juce::String& n) {
            if (safe && r < (int)safe->current.rows.size()) {
                safe->current.rows[(size_t)r].name = n;
                safe->changed();
            }
        });
    }
}

void SetLivePage::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) {
    const int maxScroll = std::max(0, (int)current.rows.size() - gridArea().getHeight() / rowHeight());
    scroll = juce::jlimit(0, maxScroll, scroll + (w.deltaY < 0 ? 1 : -1));
    repaint();
}

void SetLivePage::padMenu(int row, int pad) {
    juce::PopupMenu m;
    auto c = proc.current();
    m.addItem(1, TR("Mettre ici la loop en cours"), c != nullptr);
    m.addItem(2, TR("Vider la case"), current.rows[(size_t)row].pads[(size_t)pad].isNotEmpty());
    juce::Component::SafePointer<SetLivePage> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(localAreaToGlobal(padBounds(row, pad))), [safe, row, pad](int r) {
        if (!safe || r == 0 || row >= (int)safe->current.rows.size()) return;
        auto& slot = safe->current.rows[(size_t)row].pads[(size_t)pad];
        if (r == 1) {
            if (auto cur = safe->proc.current()) slot = cur->file.getFullPathName();
        } else if (r == 2) {
            slot.clear();
        }
        safe->changed();
    });
}

void SetLivePage::rowMenu(int row) {
    juce::PopupMenu m;
    m.addItem(1, TR("Renommer la rangée"));
    m.addItem(2, TR("Monter"), row > 0);
    m.addItem(3, TR("Descendre"), row + 1 < (int)current.rows.size());
    m.addSeparator();
    m.addItem(4, TR("Supprimer la rangée"));
    juce::Component::SafePointer<SetLivePage> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(localAreaToGlobal(rowHeaderBounds(row))), [safe, row](int r) {
        if (!safe || r == 0 || row >= (int)safe->current.rows.size()) return;
        auto& rows = safe->current.rows;
        if (r == 1) {
            askName(TR("Renommer la rangée"), rows[(size_t)row].name, [safe, row](const juce::String& n) {
                if (safe && row < (int)safe->current.rows.size()) {
                    safe->current.rows[(size_t)row].name = n;
                    safe->changed();
                }
            });
            return;
        }
        if (r == 2) std::swap(rows[(size_t)row], rows[(size_t)row - 1]);
        if (r == 3) std::swap(rows[(size_t)row], rows[(size_t)row + 1]);
        if (r == 4) rows.erase(rows.begin() + row);
        safe->changed();
    });
}

void SetLivePage::setsMenu() {
    const auto names = LiveSet::list();
    juce::PopupMenu m;
    m.addSectionHeader(TR("MES SETS LIVE"));
    for (int i = 0; i < names.size(); ++i) m.addItem(100 + i, names[i], true, names[i] == current.name);
    m.addSeparator();
    m.addItem(1, TR("Nouveau set…"));
    m.addItem(2, TR("Renommer ce set…"));
    m.addItem(3, TR("Supprimer ce set"), names.size() > 1);
    juce::Component::SafePointer<SetLivePage> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&setsButton), [safe, names](int r) {
        if (!safe || r == 0) return;
        if (r >= 100) {
            safe->openSet(names[r - 100]);
        } else if (r == 1) {
            askName(TR("Nouveau set"), TR("Culte du dimanche"), [safe](const juce::String& n) {
                if (!safe) return;
                safe->current = LiveSet::starter(n);
                safe->changed();
            });
        } else if (r == 2) {
            askName(TR("Renommer ce set"), safe->current.name, [safe](const juce::String& n) {
                if (!safe || n == safe->current.name) return;
                safe->current.file().deleteFile();
                safe->current.name = n;
                safe->changed();
            });
        } else if (r == 3) {
            safe->current.file().deleteFile();
            auto rest = LiveSet::list();
            safe->openSet(rest.isEmpty() ? TR("Mon set live") : rest[0]);
        }
    });
}

// --- glisser-déposer
void SetLivePage::itemDragMove(const SourceDetails& d) {
    const auto c = cellAt(d.localPosition.toInt());
    dropTarget = c.pad >= 0 ? c : Cell{};
    repaint();
}

void SetLivePage::itemDragExit(const SourceDetails&) {
    dropTarget = {};
    repaint();
}

void SetLivePage::itemDropped(const SourceDetails& d) {
    const auto c = cellAt(d.localPosition.toInt());
    dropTarget = {};
    auto lib = proc.library();
    const auto rel = d.description.toString().fromFirstOccurrenceOf("loop:", false, false);
    if (c.pad < 0 || (!lib && !juce::File::isAbsolutePath(rel))) return repaint();
    current.rows[(size_t)c.row].pads[(size_t)c.pad] =
        juce::File::isAbsolutePath(rel) ? rel : juce::File(juce::String::fromUTF8(lib->root.c_str())).getChildFile(rel).getFullPathName();
    changed();
}

bool SetLivePage::isInterestedInFileDrag(const juce::StringArray& files) {
    for (const auto& f : files)
        if (juce::File(f).hasFileExtension("wav;wave;mp3")) return true;
    return false;
}

void SetLivePage::fileDragMove(const juce::StringArray&, int x, int y) {
    const auto c = cellAt({x, y});
    dropTarget = c.pad >= 0 ? c : Cell{};
    repaint();
}

void SetLivePage::fileDragExit(const juce::StringArray&) {
    dropTarget = {};
    repaint();
}

void SetLivePage::filesDropped(const juce::StringArray& files, int x, int y) {
    auto c = cellAt({x, y});
    dropTarget = {};
    if (c.pad < 0) return repaint();
    // plusieurs fichiers : ils remplissent la rangée à partir de la case visée
    for (const auto& f : files) {
        if (!juce::File(f).hasFileExtension("wav;wave;mp3")) continue;
        if (c.pad >= LiveSet::kPads) break;
        current.rows[(size_t)c.row].pads[(size_t)c.pad++] = f;
    }
    changed();
}
