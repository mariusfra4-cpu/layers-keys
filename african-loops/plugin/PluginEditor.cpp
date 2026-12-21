#include "PluginEditor.h"
#include "Lang.h"

using namespace africanloops;
namespace col = ui::col;

namespace {
constexpr int X0 = 34;  // largeur des joues en bois

juce::String fileStem(const std::string& path) {
    // le chemin de la bibliothèque utilise "/" : sous Windows, juce::File ne le coupe pas,
    // et le nom du dossier (style) restait collé devant le nom de la loop
    auto name = juce::String::fromUTF8(path.c_str()).replaceCharacter('\\', '/').fromLastOccurrenceOf("/", false, false);
    return name.containsChar('.') ? name.upToLastOccurrenceOf(".", false, false) : name;
}

juce::String bpmText(double bpm) {
    if (bpm <= 0) return "--";
    return juce::String((int)std::lround(bpm));  // toujours sans décimales
}

void setParam(AfricanLoopsProcessor& p, const juce::String& id, float plainValue) {
    if (auto* prm = p.params.getParameter(id)) {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost(prm->convertTo0to1(plainValue));
        prm->endChangeGesture();
    }
}

float paramValue(const AfricanLoopsProcessor& p, const juce::String& id) {
    return p.params.getRawParameterValue(id)->load();
}

void styleKnob(juce::Slider& s, bool bipolar = false) {
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    s.getProperties().set("bipolar", bipolar);
    s.setPopupDisplayEnabled(true, true, nullptr);
    s.setMouseDragSensitivity(180);
}

// Petite fenêtre « nom » (nouveau style, renommer, setup…).
void askText(const juce::String& title, const juce::String& prompt, const juce::String& initial,
             std::function<void(const juce::String&)> done) {
    auto* w = new juce::AlertWindow(title, prompt, juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("t", initial);
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton(TR("Annuler"), 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->enterModalState(true, juce::ModalCallbackFunction::create([w, done](int res) {
                           auto t = w->getTextEditorContents("t").trim();
                           if (res == 1 && t.isNotEmpty()) done(t);
                       }),
                       true);
}

// Lance le glisser-déposer d'un fichier vers le logiciel de musique.
void dragOut(const juce::File& f, juce::Component* source) {
    if (f.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles({f.getFullPathName()}, false, source);
}
}  // namespace

juce::Colour kindColour(const juce::String& k) {
    if (k == perc::Kick) return juce::Colour(0xffff7a45);
    if (k == perc::Snare) return juce::Colour(0xffffd04a);
    if (k == perc::Hat) return juce::Colour(0xffe8f06a);
    if (k == perc::Hand) return juce::Colour(0xffff9fd0);
    if (k == perc::Talking) return juce::Colour(0xffc79bff);
    return col::amber;
}

// ====================================================================== forme d'onde

WaveformView::WaveformView(AfricanLoopsProcessor& p) : proc(p) {
    setOpaque(true);
    setTooltip(juce::String::fromUTF8("Attrapez la forme d'onde et déposez-la sur une piste de votre logiciel de musique"));
}

void WaveformView::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.fillAll(col::lcd);
    g.setColour(col::line);
    g.drawLine(b.getX(), b.getY() + 0.5f, b.getRight(), b.getY() + 0.5f);
    auto c = proc.current();
    const float mid = b.getCentreY(), half = b.getHeight() * 0.42f;
    const float play = (float)proc.playheadPosition();
    if (!c || c->overview.empty()) {
        g.setColour(col::lcdDim.withAlpha(0.6f));
        g.setFont(ui::font(11.f));
        ui::fitText(g, TR("Choisissez une loop, ou déposez un fichier WAV / MP3 ici"), b,
                   juce::Justification::centred);
        return;
    }
    const auto& ov = c->overview;
    float mx = 1e-6f;
    for (float v : ov) mx = std::max(mx, v);
    const int w = (int)b.getWidth();
    for (int x = 0; x < w; x += 2) {
        int i0 = (int)((juce::int64)x * (juce::int64)ov.size() / w), i1 = (int)((juce::int64)(x + 2) * (juce::int64)ov.size() / w);
        float v = 0;
        for (int i = i0; i < std::max(i0 + 1, i1) && i < (int)ov.size(); ++i) v = std::max(v, ov[(size_t)i]);
        float a = std::max(0.6f, v / mx * half);
        bool past = (float)x / w <= play && proc.isPlaying();
        g.setColour(past ? col::amber : juce::Colour(0xff8a6230));
        g.fillRect(b.getX() + x, mid - a, 1.2f, a * 2);
    }
    if (proc.isPlaying()) {
        float px = b.getX() + play * b.getWidth();
        g.setColour(juce::Colours::white);
        g.fillRect(px - 0.75f, b.getY() + 1, 1.5f, b.getHeight() - 1);
    }
    auto hint = juce::Rectangle<float>(b.getRight() - 190, b.getY() + 3, 184, 12);
    g.setColour(col::lcd.withAlpha(0.8f));
    g.fillRoundedRectangle(hint, 2);
    g.setColour(col::lcdDim);
    g.setFont(ui::font(8.5f, true));
    ui::fitText(g, TR("GLISSER VERS VOTRE LOGICIEL  >>"), hint, juce::Justification::centred);
}

void WaveformView::mouseDown(const juce::MouseEvent&) { dragStarted = false; }

void WaveformView::mouseDrag(const juce::MouseEvent& e) {
    if (dragStarted || e.getDistanceFromDragStart() < 6) return;
    dragStarted = true;
    dragOut(proc.bounceToFile(-1), this);
}

// ====================================================================== navigateur

BrowserPanel::BrowserPanel(AfricanLoopsProcessor& p) : proc(p), wave(p) {
    for (juce::ListBox* lb : {static_cast<juce::ListBox*>(&catList), &loopList}) {
        lb->setRowHeight(22);
        lb->setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        lb->setOutlineThickness(0);
        addAndMakeVisible(*lb);
    }
    search.setTextToShowWhenEmpty(TR("Rechercher une loop…"), col::lcdDim.withAlpha(0.7f));
    search.setFont(ui::font(12.f));
    search.setIndents(8, 4);
    search.onTextChange = [this] { rebuildLoops(); };
    search.onEscapeKey = [this] {
        search.clear();
        rebuildLoops();
        search.release();
    };
    addAndMakeVisible(search);
    folderButton.setTooltip(juce::String::fromUTF8("Choisir le dossier de vos loops : elles sont toutes analysées et classées par style"));
    folderButton.onClick = [this] { chooseFolder(); };
    fileButton.setTooltip(juce::String::fromUTF8("Ouvrir un fichier WAV ou MP3"));
    fileButton.onClick = [this] { chooseFile(); };
    addAndMakeVisible(folderButton);
    addAndMakeVisible(fileButton);
    styleButton.setTooltip(juce::String::fromUTF8("Créer un nouveau style"));
    styleButton.onClick = [this] { newStyle(); };
    favButton.setTooltip(juce::String::fromUTF8("Ajouter la loop qui joue à vos favoris (ou l'en retirer)"));
    favButton.onClick = [this] { toggleCurrentFavorite(); };
    addAndMakeVisible(styleButton);
    addAndMakeVisible(favButton);
    addAndMakeVisible(wave);
    loopList.setMultipleSelectionEnabled(false);
    catList.canDrop = [this](int row) { return isRealStyle(row); };
    catList.onDrop = [this](int row, const juce::String& path) {
        // seulement les loops du dossier du client (chemin complet -> chemin dans le dossier)
        if (!isRealStyle(row) || !lib) return;
        const juce::File root(juce::String::fromUTF8(lib->root.c_str())), f(path);
        if (f.isAChildOf(root)) proc.setCategory(f.getRelativePathFrom(root).replaceCharacter('\\', '/'), categories[row]);
    };
    refreshLibrary();
}

juce::String BrowserPanel::favoritesLabel() { return TR("★ Favoris"); }

// ligne 0 : Favoris, ligne 1 : toutes les loops, puis « AFRICAN LOOPS » (incluses) et « MES LOOPS » (dossier)
bool BrowserPanel::isRealStyle(int row) const { return row >= 0 && row < (int)catKind.size() && catKind[(size_t)row] == kUser; }

juce::File BrowserPanel::fileOfRow(int row) const {
    if (row < 0 || row >= (int)rows.size()) return {};
    const auto& L = rowPack[(size_t)row] ? packLib : lib;
    if (!L) return {};
    return juce::File(juce::String::fromUTF8(L->root.c_str())).getChildFile(juce::String::fromUTF8(rows[(size_t)row]->path.c_str()));
}

void BrowserPanel::toggleCurrentFavorite() {
    auto c = proc.current();
    if (!c) return;
    std::shared_ptr<const Library> holder;
    if (const Entry* e = proc.findEntry(c->file, holder))
        proc.setFavorite(juce::String::fromUTF8(e->path.c_str()), !e->favorite, AfricanLoopsProcessor::isBuiltIn(c->file));
}

void BrowserPanel::updateFavButton() {
    bool fav = false, can = false;
    if (auto c = proc.current()) {
        std::shared_ptr<const Library> holder;
        if (const Entry* e = proc.findEntry(c->file, holder)) { can = true; fav = e->favorite; }
    }
    favButton.setEnabled(can);
    favButton.setButtonText(fav ? juce::String::fromUTF8("★ FAVORI") : juce::String::fromUTF8("☆ FAVORI"));
    favButton.setToggleState(fav, juce::dontSendNotification);
}

void BrowserPanel::newStyle() {
    juce::Component::SafePointer<BrowserPanel> safe(this);
    askText(TR("Nouveau style"), TR("Nom du style :"), "", [safe](const juce::String& n) {
        if (safe && safe->proc.addStyle(n)) {
            safe->refreshLibrary();
            int r = safe->categories.indexOf(n);
            if (r >= 0) safe->catList.selectRow(r);
        }
    });
}

void BrowserPanel::importInto(const juce::String& style) {
    chooser = std::make_unique<juce::FileChooser>(TR("Loops à copier dans « ") + style + TR(" »"),
                                                  juce::File::getSpecialLocation(juce::File::userMusicDirectory), "*.wav;*.wave;*.mp3");
    juce::Component::SafePointer<BrowserPanel> safe(this);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles |
                             juce::FileBrowserComponent::canSelectMultipleItems,
                         [safe, style](const juce::FileChooser& fc) {
                             if (safe) safe->proc.importLoops(fc.getResults(), style);
                         });
}

void BrowserPanel::chooseImport() {
    if (!lib) { chooseFolder(); return; }  // pas encore de dossier de loops
    const int r = catList.getSelectedRow();
    if (isRealStyle(r) && categories[r] != juce::String::fromUTF8(kUncategorized)) {
        importInto(categories[r]);
        return;
    }
    // aucun style choisi : on demande lequel
    juce::PopupMenu m;
    m.addSectionHeader(TR("Importer dans le style…"));
    for (int i = 0; i < categories.size(); ++i)
        if (isRealStyle(i) && categories[i] != juce::String::fromUTF8(kUncategorized)) m.addItem(100 + i, categories[i]);
    m.addSeparator();
    m.addItem(1, TR("Nouveau style…"));
    juce::Component::SafePointer<BrowserPanel> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&styleButton), [safe](int res) {
        if (!safe || res == 0) return;
        if (res >= 100) { safe->importInto(safe->categories[res - 100]); return; }
        askText(TR("Nouveau style"), TR("Nom du style :"), "", [safe](const juce::String& n) {
            if (safe && safe->proc.addStyle(n)) safe->importInto(n);
        });
    });
}

juce::var BrowserPanel::getDragSourceDescription(const juce::SparseSet<int>& sel) {
    if (sel.size() != 1) return {};
    const int r = sel[0];
    if (r < 0 || r >= (int)rows.size()) return {};
    return "loop:" + fileOfRow(r).getFullPathName();  // chemin complet (loop incluse ou du dossier)
}

void StyleListBox::itemDragMove(const SourceDetails& d) {
    const int r = getRowContainingPosition(d.localPosition.x, d.localPosition.y);
    const int nr = (canDrop && canDrop(r)) ? r : -1;
    if (nr != dropRow) { dropRow = nr; repaint(); }
}

void StyleListBox::itemDropped(const SourceDetails& d) {
    const int r = getRowContainingPosition(d.localPosition.x, d.localPosition.y);
    dropRow = -1;
    repaint();
    if (onDrop && canDrop && canDrop(r)) onDrop(r, d.description.toString().fromFirstOccurrenceOf("loop:", false, false));
}

BrowserPanel::~BrowserPanel() {
    catList.setModel(nullptr);
    loopList.setModel(nullptr);
}

void BrowserPanel::chooseFolder() {
    chooser = std::make_unique<juce::FileChooser>(TR("Dossier de vos loops"), proc.libraryFolder());
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                         [this](const juce::FileChooser& fc) {
                             auto f = fc.getResult();
                             if (f.isDirectory()) proc.scanFolderAsync(f);
                         });
}

void BrowserPanel::chooseFile() {
    chooser = std::make_unique<juce::FileChooser>(TR("Ouvrir une loop"), proc.libraryFolder(), "*.wav;*.wave;*.mp3");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this](const juce::FileChooser& fc) {
                             auto f = fc.getResult();
                             if (f.existsAsFile()) proc.chooseLoop(f);
                         });
}

void BrowserPanel::refreshLibrary() {
    const auto previous = selectedCategory();
    const int prevKind = catList.getSelectedRow() >= 0 && catList.getSelectedRow() < (int)catKind.size() ? catKind[(size_t)catList.getSelectedRow()] : -1;
    lib = proc.library();
    packLib = proc.builtInLibrary();
    categories.clear();
    categoryCounts.clear();
    catKind.clear();
    auto add = [&](const juce::String& label, int count, int kind) {
        categories.add(label);
        categoryCounts.push_back(count);
        catKind.push_back(kind);
    };
    add(favoritesLabel(), (lib ? lib->favoriteCount() : 0) + (packLib ? packLib->favoriteCount() : 0), kFav);
    add(TR("Toutes les loops"), (lib ? (int)lib->entries.size() : 0) + (packLib ? (int)packLib->entries.size() : 0), kAll);
    if (packLib) {
        add("AFRICAN LOOPS", (int)packLib->entries.size(), kHeadPack);
        for (const auto& c : packLib->categories()) add(juce::String::fromUTF8(c.name.c_str()), c.count, kPack);
    }
    add(TR("MES LOOPS"), lib ? (int)lib->entries.size() : 0, kHeadUser);
    if (lib)
        for (const auto& c : lib->categories()) add(juce::String::fromUTF8(c.name.c_str()), c.count, kUser);
    else
        add(TR("Choisir un dossier…"), 0, kChooseFolder);
    catList.updateContent();
    int sel = -1;
    for (int i = 0; i < categories.size() && sel < 0; ++i)
        if (catKind[(size_t)i] == prevKind && (previous.isEmpty() || categories[i] == previous)) sel = i;
    if (sel < 0) sel = 1;
    catList.selectRow(sel, true, true);
    // bibliothèque mise à jour (analyse en cours, étoile…) : la liste ne saute pas, elle reste où on l'a laissée
    const bool sameList = sel == catList.getSelectedRow() && catKind[(size_t)sel] == prevKind;
    const int keepY = loopList.getViewport() ? loopList.getViewport()->getViewPositionY() : 0;
    rebuildLoops(!sameList);
    if (sameList && loopList.getViewport()) loopList.getViewport()->setViewPosition(0, keepY);
    updateFavButton();
    repaint();
}

juce::String BrowserPanel::selectedCategory() const {
    int r = catList.getSelectedRow();
    if (r < 0 || r >= (int)catKind.size()) return {};
    return catKind[(size_t)r] == kUser || catKind[(size_t)r] == kPack ? categories[r] : juce::String();
}

void BrowserPanel::rebuildLoops(bool scrollToCurrent) {
    rows.clear();
    rowPack.clear();
    const int r = catList.getSelectedRow();
    const int kind = r >= 0 && r < (int)catKind.size() ? catKind[(size_t)r] : kAll;
    const std::string text = search.getText().toStdString(), cat = selectedCategory().toStdString();
    auto take = [&](const std::shared_ptr<const Library>& L, bool pack, const std::string& category, bool favOnly) {
        if (!L) return;
        for (const Entry* e : L->search(category, text)) {
            if (favOnly && !e->favorite) continue;
            rows.push_back(e);
            rowPack.push_back(pack ? 1 : 0);
        }
    };
    switch (kind) {
        case kFav: take(packLib, true, "", true); take(lib, false, "", true); break;
        case kHeadPack: take(packLib, true, "", false); break;
        case kPack: take(packLib, true, cat, false); break;
        case kHeadUser: take(lib, false, "", false); break;
        case kUser: take(lib, false, cat, false); break;
        case kChooseFolder: break;
        default: take(packLib, true, "", false); take(lib, false, "", false); break;
    }
    loopList.updateContent();
    // garde la loop jouée en surbrillance (comparaison de chemins relatifs : rapide même avec 5 000 loops)
    int sel = -1;
    if (auto c = proc.current()) {
        const bool pack = AfricanLoopsProcessor::isBuiltIn(c->file);
        const auto& L = pack ? packLib : lib;
        if (L) {
            const std::string rel = c->file.getRelativePathFrom(juce::File(juce::String::fromUTF8(L->root.c_str()))).replaceCharacter('\\', '/').toStdString();
            for (size_t i = 0; i < rows.size() && sel < 0; ++i)
                if ((rowPack[i] != 0) == pack && rows[i]->path == rel) sel = (int)i;
        }
    }
    keyboardLoad = false;
    if (sel >= 0) {
        loopList.selectRow(sel, true, true);
        if (scrollToCurrent) loopList.scrollToEnsureRowIsOnscreen(sel);  // la loop jouée reste visible
    }
    else loopList.deselectAllRows();
    loopList.repaint();
}

void BrowserPanel::CategoryModel::paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) {
    if (row < 0 || row >= owner.categories.size()) return;
    if (selected) {
        g.setGradientFill(juce::ColourGradient(col::amber.withAlpha(0.3f), 0, 0, col::amber.withAlpha(0.06f), (float)w, 0, false));
        g.fillRect(0, 0, w, h);
        g.setColour(col::amber);
        g.fillRect(0, 0, 3, h);
    }
    if (row == owner.catList.dropRow) {  // une loop survole ce style
        g.setColour(col::amber.withAlpha(0.35f));
        g.fillRect(0, 0, w, h);
        g.setColour(col::amber);
        g.drawRect(0, 0, w, h, 1);
    }
    const int kind = row < (int)owner.catKind.size() ? owner.catKind[(size_t)row] : kAll;
    if (kind == kHeadPack || kind == kHeadUser) {  // titre de section
        g.setColour(kind == kHeadPack ? col::amber : col::lcdText.withAlpha(0.85f));
        g.setFont(ui::font(10.5f, true).withExtraKerningFactor(0.12f));
        ui::fitText(g, (kind == kHeadPack ? juce::String::fromUTF8("◆ ") : juce::String()) + owner.categories[row], 10, 0, w - 50, h,
                    juce::Justification::centredLeft, true);
        g.setColour(col::lcdDim);
        ui::fitText(g, juce::String(owner.categoryCounts[(size_t)row]), w - 40, 0, 32, h, juce::Justification::centredRight);
        g.setColour(col::line);
        g.fillRect(8, h - 1, w - 16, 1);
        return;
    }
    if (kind == kChooseFolder) {
        g.setColour(col::lcdDim);
        g.setFont(ui::font(11.5f));
        ui::fitText(g, "+ " + owner.categories[row], 18, 0, w - 24, h, juce::Justification::centredLeft, true);
        return;
    }
    const int indent = kind == kPack || kind == kUser ? 18 : 10;
    g.setFont(ui::font(12.f));
    g.setColour(selected ? juce::Colours::white : col::lcdText);
    if (row == 0) {
        g.setColour(col::amber);
        ui::fitText(g, juce::String::fromUTF8("★"), 10, 0, 14, h, juce::Justification::centredLeft);
        g.setColour(selected ? juce::Colours::white : col::lcdText);
        ui::fitText(g, TR("Favoris"), 26, 0, w - 60, h, juce::Justification::centredLeft, true);
    } else {
        ui::fitText(g, row == 1 || owner.catKind[(size_t)row] != kUser || owner.categories[row] == juce::String::fromUTF8(kUncategorized) ? lang::tr(owner.categories[row]) : owner.categories[row], indent, 0, w - indent - 34, h, juce::Justification::centredLeft, true);
    }
    g.setColour(col::lcdDim);
    ui::fitText(g, juce::String(owner.categoryCounts[(size_t)row]), w - 40, 0, 32, h, juce::Justification::centredRight);
}

void BrowserPanel::CategoryModel::listBoxItemClicked(int row, const juce::MouseEvent& e) {
    auto& o = owner;
    const int kind = row >= 0 && row < (int)o.catKind.size() ? o.catKind[(size_t)row] : -1;
    if (kind == kChooseFolder) { o.chooseFolder(); return; }
    // clic droit sur un style du dossier : tout gérer (les styles inclus ne se modifient pas)
    if (!e.mods.isPopupMenu() || kind == kPack || kind == kHeadPack) return;
    const bool real = o.isRealStyle(row) && o.categories[row] != juce::String::fromUTF8(kUncategorized);
    const juce::String name = real ? o.categories[row] : juce::String();
    juce::PopupMenu m;
    if (real) {
        m.addSectionHeader(name);
        m.addItem(1, TR("Renommer ce style…"));
        m.addItem(3, TR("Importer des loops dans ce style…"));
        m.addItem(4, TR("Ouvrir le dossier"), o.proc.styleFolder(name).isDirectory());
        m.addSeparator();
    }
    m.addItem(5, TR("Nouveau style…"), o.lib != nullptr);
    if (real) {
        m.addSeparator();
        m.addItem(2, TR("Supprimer ce style (ses loops vont dans « Non classés »)"));
    }
    juce::Component::SafePointer<BrowserPanel> safe(&o);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&o.catList), [safe, name](int r) {
        if (!safe || r == 0) return;
        switch (r) {
            case 1:
                askText(TR("Renommer le style"), TR("Nouveau nom :"), name,
                        [safe, name](const juce::String& to) {
                            if (safe && to != name) safe->proc.renameCategory(name, to);
                        });
                break;
            case 2: safe->proc.removeCategory(name); break;
            case 3: safe->importInto(name); break;
            case 4: safe->proc.styleFolder(name).startAsProcess(); break;
            case 5: safe->newStyle(); break;
            default: break;
        }
    });
}

void BrowserPanel::paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) {
    if (row < 0 || row >= (int)rows.size()) return;
    const Entry& e = *rows[(size_t)row];
    if (selected) {
        g.setColour(col::amber.withAlpha(0.14f));
        g.fillRect(0, 0, w, h);
    }
    g.setColour(juce::Colour(0xff1f1810));
    g.fillRect(0, h - 1, w, 1);
    const bool bad = !e.error.empty();
    g.setFont(ui::font(12.f));
    g.setColour(bad ? col::red.withAlpha(0.8f) : selected ? juce::Colours::white : col::lcdText);
    juce::String name = (selected && proc.isPlaying() ? juce::String::fromUTF8("▶ ") : juce::String()) + fileStem(e.path);
    const int chipsW = 0, bpmW = 64;  // seulement le nom et le tempo : pas de pastilles de couleur
    // étoile : un clic dessus = favori
    g.setFont(ui::font(14.f));
    g.setColour(e.favorite ? col::amber : juce::Colour(0xff4a3c2c));
    ui::fitText(g, juce::String::fromUTF8(e.favorite ? "★" : "☆"), 4, 0, 18, h, juce::Justification::centred);
    g.setFont(ui::font(12.f));
    g.setColour(bad ? col::red.withAlpha(0.8f) : selected ? juce::Colours::white : col::lcdText);
    ui::fitText(g, name, 24, 0, w - chipsW - bpmW - 30, h, juce::Justification::centredLeft, true);
    if (bad) {
        g.setFont(ui::font(10.f));
        ui::fitText(g, TR("illisible (survoler)"), w - 120, 0, 116, h, juce::Justification::centredRight);
        return;
    }
    ui::drawGlowText(g, e.info.tempo.bpm > 0 ? juce::String((int)std::lround(e.info.tempo.bpm)) + " BPM" : juce::String("--"),
                     juce::Rectangle<float>((float)(w - bpmW - 10), 0, (float)bpmW, (float)h),
                     ui::font(11.f, true), col::amber, juce::Justification::centredRight);
}

juce::String BrowserPanel::getTooltipForRow(int row) {
    if (row < 0 || row >= (int)rows.size()) return {};
    const Entry& e = *rows[(size_t)row];
    if (!e.error.empty()) return TR("Illisible : ") + lang::tr(juce::String::fromUTF8(e.error.c_str()));
    return juce::String::fromUTF8(e.path.c_str());
}

void BrowserPanel::loadRow(int row) {
    if (row < 0 || row >= (int)rows.size()) return;
    auto f = fileOfRow(row);
    if (f == juce::File()) return;
    if (auto c = proc.current(); c && c->file == f) return;
    proc.chooseLoop(f);  // enregistrée par Ableton / Logic (automation « Loop »)
}

void BrowserPanel::step(int delta) {
    if (rows.empty()) return;
    int r = loopList.getSelectedRow();
    r = r < 0 ? (delta > 0 ? 0 : (int)rows.size() - 1) : juce::jlimit(0, (int)rows.size() - 1, r + delta);
    keyboardLoad = false;
    loopList.selectRow(r);
    loopList.scrollToEnsureRowIsOnscreen(r);
    loadRow(r);
}

void BrowserPanel::selectedRowsChanged(int row) {
    // flèches du clavier : la loop se charge aussitôt
    if (keyboardLoad && row >= 0) loadRow(row);
    keyboardLoad = true;
}

void BrowserPanel::listBoxItemClicked(int row, const juce::MouseEvent& e) {
    if (row < 0 || row >= (int)rows.size()) return;
    const std::string path = rows[(size_t)row]->path;
    const bool fav = rows[(size_t)row]->favorite, pack = rowPack[(size_t)row] != 0;
    if (!e.mods.isPopupMenu()) {
        if (e.x < 22) {  // clic sur l'étoile : favori ou non, sans changer de loop
            proc.setFavorite(juce::String::fromUTF8(path.c_str()), !fav, pack);
            return;
        }
        loadRow(row);
        return;
    }
    if (pack) {  // loop incluse : seulement les favoris
        juce::PopupMenu pm;
        pm.addSectionHeader(fileStem(path));
        pm.addItem(2, fav ? TR("☆  Retirer des favoris") : TR("★  Ajouter aux favoris"));
        juce::Component::SafePointer<BrowserPanel> safe(this);
        pm.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&loopList), [safe, path, fav](int r) {
            if (safe && r == 2) safe->proc.setFavorite(juce::String::fromUTF8(path.c_str()), !fav, true);
        });
        return;
    }
    // clic droit : favori, ranger dans un style, montrer le fichier
    juce::PopupMenu m, into;
    for (int i = 0; i < categories.size(); ++i)
        if (isRealStyle(i)) into.addItem(100 + i, categories[i] == juce::String::fromUTF8(kUncategorized) ? lang::tr(categories[i]) : categories[i]);
    into.addSeparator();
    into.addItem(1, TR("Nouveau style…"));
    m.addSectionHeader(fileStem(path));
    m.addItem(2, fav ? TR("☆  Retirer des favoris") : TR("★  Ajouter aux favoris"));
    m.addSubMenu(TR("Ranger dans le style"), into);
    m.addItem(3, TR("Montrer le fichier"));
    juce::Component::SafePointer<BrowserPanel> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&loopList), [safe, path, fav](int r) {
        if (!safe || r == 0) return;
        auto& self = *safe;
        const auto p = juce::String::fromUTF8(path.c_str());
        if (r >= 100) { self.proc.setCategory(p, self.categories[r - 100]); return; }
        if (r == 2) { self.proc.setFavorite(p, !fav); return; }
        if (r == 3) {
            if (self.lib) juce::File(juce::String::fromUTF8(self.lib->root.c_str())).getChildFile(p).revealToUser();
            return;
        }
        askText(TR("Nouveau style"), TR("Nom du style :"), "", [safe, p](const juce::String& n) {
            if (safe) safe->proc.setCategory(p, n);
        });
    });
}

void BrowserPanel::resized() {
    auto b = getLocalBounds();
    auto top = b.removeFromTop(36).reduced(10, 7);
    fileButton.setBounds(top.removeFromRight(70));
    top.removeFromRight(5);
    folderButton.setBounds(top.removeFromRight(70));
    top.removeFromRight(5);
    favButton.setBounds(top.removeFromRight(72));
    top.removeFromRight(5);
    styleButton.setBounds(top.removeFromRight(64));
    top.removeFromRight(8);
    search.setBounds(top);
    titleArea = b.removeFromTop(28);
    wave.setBounds(b.removeFromBottom(38));
    catList.setBounds(b.removeFromLeft(168).reduced(0, 4));
    b.removeFromLeft(1);
    loopList.setBounds(b.reduced(0, 4));
}

void BrowserPanel::paint(juce::Graphics& g) {
    ui::drawLcd(g, getLocalBounds().toFloat());
    // barre de titre : la loop en cours
    auto t = titleArea.toFloat();
    g.setColour(col::amber.withAlpha(0.08f));
    g.fillRect(t);
    g.setColour(col::line);
    g.drawLine(t.getX(), t.getY(), t.getRight(), t.getY());
    g.drawLine(t.getX(), t.getBottom(), t.getRight(), t.getBottom());
    juce::String title;
    juce::Colour tc = juce::Colours::white;
    auto c = proc.current();
    if (proc.isLoading()) {
        title = TR("Analyse de la loop… (tempo, percussions, séparation)");
        tc = col::amber;
    } else if (auto err = proc.loadError(); err.isNotEmpty()) {
        title = lang::tr(err);
        tc = col::red;
    } else if (c) {
        title = bpmText(c->info.tempo.bpm) + " BPM  -  " + c->file.getFileNameWithoutExtension();
    } else {
        title = TR("Bienvenue dans African Loops Pro");
    }
    ui::drawGlowText(g, title, t.reduced(10, 0), ui::font(14.f, true), tc);
    // séparation entre styles et loops
    g.setColour(col::line);
    g.fillRect(catList.getRight(), catList.getY(), 1, catList.getHeight());
    // bibliothèque vide / analyse en cours
    if (proc.isScanning() && (lib || packLib)) {
        // simple vérification du dossier : la liste reste utilisable
        int d, n;
        proc.scanProgress(d, n);
        if (n > 0) {
            g.setColour(col::amber);
            g.setFont(ui::font(9.5f, true));
            ui::fitText(g, TR("Nouvelles loops : ") + juce::String(d) + " / " + juce::String(n),
                       wave.getBounds().translated(0, -14).withHeight(12).reduced(8, 0), juce::Justification::left);
        }
    } else if (proc.isScanning()) {
        int d, n;
        proc.scanProgress(d, n);
        auto r = loopList.getBounds().toFloat();
        g.setColour(col::lcd.withAlpha(0.85f));
        g.fillRect(r);
        ui::drawGlowText(g, TR("Analyse du dossier… ") + juce::String(d) + " / " + juce::String(n),
                         r.withTrimmedBottom(r.getHeight() * 0.3f), ui::font(13.f, true), col::amber);
        auto bar = r.withSizeKeepingCentre(r.getWidth() * 0.7f, 8).translated(0, 14);
        g.setColour(juce::Colours::black);
        g.fillRoundedRectangle(bar, 4);
        g.setColour(col::amber);
        g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * (n > 0 ? (float)d / n : 0.f)), 4);
        g.setColour(col::lcdDim);
        g.setFont(ui::font(10.f));
        ui::fitText(g, TR("Fait une seule fois : ensuite chaque loop se charge aussitôt"),
                   bar.translated(0, 18).withHeight(16).expanded(60, 0), juce::Justification::centred);
    } else if (!lib && !packLib) {
        auto r = loopList.getBounds().toFloat().reduced(10);
        g.setColour(col::lcdDim);
        g.setFont(ui::font(12.f));
        g.drawFittedText(TR("Cliquez sur DOSSIER pour choisir le dossier de vos loops.\n"
                                                "Elles seront analysées (tempo, percussions) et classées par style."),
                         r.toNearestInt(), juce::Justification::centred, 4);
    } else if (rows.empty()) {
        g.setColour(col::lcdDim);
        g.setFont(ui::font(12.f));
        ui::fitText(g, TR("Aucune loop"), loopList.getBounds(), juce::Justification::centred);
    }
}

// ====================================================================== tempo

BpmDisplay::BpmDisplay(AfricanLoopsProcessor& p) : proc(p) {
    setSliderStyle(juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    setMouseDragSensitivity(400);
    setVelocityBasedMode(false);
    setTooltip(juce::String::fromUTF8("Tempo : glissez vers le haut ou le bas, double-cliquez pour le taper. "
                                      "ORIGINAL allumé : la loop joue à son propre tempo."));
    // on règle le tempo alors que la loop joue à son propre tempo : on part de
    // celui-ci et on passe en tempo global
    onDragStart = [this] { leavePreset(); };
}

void BpmDisplay::leavePreset() {
    if (paramValue(proc, ids::presetBpm) < 0.5f) return;
    if (auto c = proc.current(); c && c->info.tempo.bpm > 0) setValue(c->info.tempo.bpm, juce::sendNotificationSync);
    setParam(proc, ids::presetBpm, 0);
}

void BpmDisplay::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    ui::drawRecess(g, b, 6);
    auto lcd = b.reduced(4);
    ui::drawLcd(g, lcd);
    ui::drawGlowText(g, bpmText(proc.displayedBPM()), lcd, ui::font(lcd.getHeight() * 0.72f, true),
                     isEnabled() ? col::amber : col::lcdText);
}

void BpmDisplay::mouseDoubleClick(const juce::MouseEvent&) {
    if (!isEnabled()) return;
    auto* w = new juce::AlertWindow(TR("Global BPM"), TR("Tempo (40 à 240) :"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("bpm", bpmText(proc.displayedBPM()));
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton(TR("Annuler"), 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<BpmDisplay> safe(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([safe, w](int r) {
                           double v = w->getTextEditorContents("bpm").replaceCharacter(',', '.').getDoubleValue();
                           if (safe && r == 1 && v >= 40 && v <= 240) {
                               safe->leavePreset();
                               safe->setValue(v, juce::sendNotificationSync);
                           }
                       }),
                       true);
}

// ====================================================================== tranche du mixer

ChannelStrip::ChannelStrip(AfricanLoopsProcessor& p, int index) : proc(p), idx(index) {
    styleKnob(pan, true);
    pan.setDoubleClickReturnValue(true, 0.0);
    fader.setSliderStyle(juce::Slider::LinearVertical);
    fader.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    fader.setPopupDisplayEnabled(true, true, nullptr);
    fader.setDoubleClickReturnValue(true, 1.0);
    for (auto* c : std::initializer_list<juce::Component*>{&pan, &fader, &mute, &solo}) addAndMakeVisible(c);
    mute.setClickingTogglesState(true);
    solo.setClickingTogglesState(true);
    panAtt = std::make_unique<SliderAtt>(p.params, ids::pan(idx), pan);
    faderAtt = std::make_unique<SliderAtt>(p.params, ids::gain(idx), fader);
    muteAtt = std::make_unique<ButtonAtt>(p.params, ids::mute(idx), mute);
    soloAtt = std::make_unique<ButtonAtt>(p.params, ids::solo(idx), solo);
    setTooltip(juce::String::fromUTF8("Glissez une loop ici depuis la bibliothèque. Clic sur le nom : cette tranche reçoit la loop cliquée. "
                                      "Clic droit : vider. Attrapez le numéro pour déposer la loop dans votre logiciel."));
}

void ChannelStrip::resized() {
    pan.setBounds(14, 36, 50, 50);
    mute.setBounds(12, 92, 26, 19);
    solo.setBounds(42, 92, 26, 19);
    fader.setBounds(4, 116, 40, 176);
    handle = {0, 296, getWidth(), 20};
}

void ChannelStrip::updateMeter() {
    float v = proc.trackPeak(idx);
    if (std::abs(v - level) > 0.002f) {
        level = v;
        repaint(52, 126, 14, 162);
    }
}

void ChannelStrip::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    const bool empty = name.isEmpty();
    g.setColour(juce::Colours::white.withAlpha(0.025f));
    g.fillPath(ui::cut(b, 9));
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.strokePath(ui::cut(b.reduced(0.5f), 9), juce::PathStrokeType(1.f));
    // (chaque partie n'est dessinée que si elle est dans la zone à redessiner : le vumètre change 30 fois par
    //  seconde, le reste presque jamais)
    // nom de la piste
    // nom de la loop de la tranche (« + LOOP » : vide, on y glisse une loop)
    auto nr = juce::Rectangle<float>(6, 8, b.getWidth() - 12, 22);
    if (g.clipRegionIntersects(nr.toNearestInt().expanded(3))) {
        ui::drawRecess(g, nr, 3);
        ui::drawLcd(g, nr.reduced(2));
        if (chosen || dropHover) {  // tranche choisie : c'est elle qui reçoit la loop cliquée dans la bibliothèque
            g.setColour(col::amber.withAlpha(dropHover ? 0.9f : 0.7f));
            g.strokePath(ui::cut(nr.expanded(1.5f), 5), juce::PathStrokeType(dropHover ? 2.f : 1.4f));
        }
        g.setFont(ui::font(empty ? 9.f : 9.5f, true));
        g.setColour(empty ? col::lcdDim : col::amber);
        ui::fitText(g, empty ? TR("+ LOOP") : name, nr.reduced(4, 0).toNearestInt(), juce::Justification::centred);
    }
    // graduations du fader
    if (g.clipRegionIntersects({0, fader.getY(), 14, fader.getHeight()})) {
        g.setFont(ui::font(7.f));
        g.setColour(col::engraveDark);
        for (auto [label, gain] : {std::pair<const char*, double>{"+3", 1.41}, {"0", 1.0}, {"-6", 0.5}, {"-12", 0.25},
                                   {"-24", 0.063}, {"-48", 0.004}}) {
            double prop = fader.valueToProportionOfLength(gain);
            float y = (float)fader.getY() + 15 + (float)(1 - prop) * (fader.getHeight() - 30);
            ui::fitText(g, label, 0, (int)y - 5, 14, 10, juce::Justification::centredLeft);
        }
    }
    // vumètre
    if (g.clipRegionIntersects({52, 126, 14, 160})) ui::drawLedBar(g, {52, 126, 14, 160}, level, 30);
    // poignée de glisser-déposer + numéro
    if (g.clipRegionIntersects(handle.toNearestInt())) {
        g.setColour(dragStarted ? col::amber : col::engrave);
        g.setFont(ui::font(12.f, true));
        ui::fitText(g, TR("☰ ") + juce::String(idx + 1), handle, juce::Justification::centred);
    }
    if (empty) {  // tranche vide : un peu éteinte (sauf son nom, pour qu'on voie où déposer)
        g.setColour(juce::Colour(0xff171615).withAlpha(0.45f));
        g.fillRoundedRectangle(b.withTrimmedTop(34), 5);
    }
}

void ChannelStrip::mouseDown(const juce::MouseEvent& e) {
    if (e.y > 34) return;  // le nom en haut : choisir la tranche, ou (clic droit) la vider
    if (e.mods.isPopupMenu()) {
        if (name.isEmpty()) return;
        juce::PopupMenu m;
        m.addItem(1, TR("Vider la tranche"));
        juce::Component::SafePointer<ChannelStrip> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [safe](int r) {
            if (safe && r == 1) safe->proc.clearTrack(safe->idx);
        });
        return;
    }
    proc.setTargetTrack(idx);
}

void ChannelStrip::itemDropped(const SourceDetails& d) {
    dropHover = false;
    repaint();
    if (onLoopDropped) onLoopDropped(idx, d.description.toString().fromFirstOccurrenceOf("loop:", false, false));
}

void ChannelStrip::mouseDrag(const juce::MouseEvent& e) {
    if (dragStarted || name.isEmpty() || !handle.contains(e.getMouseDownPosition()) || e.getDistanceFromDragStart() < 6) return;
    dragStarted = true;
    repaint();
    dragOut(proc.bounceToFile(idx), this);
}

// ====================================================================== signature

// deux rangées de touches : en haut la mesure, en bas la vitesse
namespace {
constexpr float kSigLabelW = 66.f;
}

void SignatureTable::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    ui::drawRecess(g, b, 6);
    auto lcd = b.reduced(4);
    ui::drawLcd(g, lcd);
    const int feel = (int)paramValue(proc, ids::feel), sig = (int)paramValue(proc, ids::signature);
    const char* rows[2][3] = {{"4/4", "3/4", "6/8"}, {"NORMAL", "DOUBLE TIME", "HALF TIME"}};
    const char* names[2] = {"TIME SIG.", "FEEL"};
    const int chosen[2] = {sig, feel};
    const float rh = lcd.getHeight() / 2;
    for (int r = 0; r < 2; ++r) {
        auto row = juce::Rectangle<float>(lcd.getX(), lcd.getY() + r * rh, lcd.getWidth(), rh);
        g.setColour(col::lcdDim);
        g.setFont(ui::font(8.5f, true));
        ui::fitText(g, names[r], row.withWidth(kSigLabelW).reduced(8, 0), juce::Justification::centredLeft);
        auto keys = row.withTrimmedLeft(kSigLabelW).reduced(3, 4);
        const float kw = keys.getWidth() / 3;
        for (int k = 0; k < 3; ++k) {
            auto key = juce::Rectangle<float>(keys.getX() + k * kw, keys.getY(), kw, keys.getHeight()).reduced(2, 0);
            const bool on = k == chosen[r];
            g.setColour(on ? col::amber.withAlpha(0.28f) : juce::Colours::white.withAlpha(0.03f));
            g.fillRoundedRectangle(key, 4);
            g.setColour(on ? col::amber : juce::Colours::white.withAlpha(0.08f));
            g.drawRoundedRectangle(key.reduced(0.5f), 4, on ? 1.2f : 1.f);
            ui::drawGlowText(g, juce::String(juce::CharPointer_UTF8(rows[r][k])), key, ui::font(r == 0 ? 10.5f : 8.5f, true),
                             on ? juce::Colours::white : col::lcdDim);
        }
    }
}

void SignatureTable::mouseDown(const juce::MouseEvent& e) {
    auto lcd = getLocalBounds().toFloat().reduced(4);
    if (e.position.x < lcd.getX() + kSigLabelW) return;
    const int row = e.position.y < lcd.getCentreY() ? 0 : 1;
    const float kw = (lcd.getWidth() - kSigLabelW) / 3;
    const int k = juce::jlimit(0, 2, (int)((e.position.x - lcd.getX() - kSigLabelW) / kw));
    setParam(proc, row == 0 ? ids::signature : ids::feel, (float)k);
    repaint();
}

// ====================================================================== éditeur

AfricanLoopsEditor::AfricanLoopsEditor(AfricanLoopsProcessor& p)
    : juce::AudioProcessorEditor(&p), proc(p), browser(p), bpm(p), signature(p) {
    setLookAndFeel(&lnf);
    juce::LookAndFeel::setDefaultLookAndFeel(&lnf);  // menus et fenêtres
    addAndMakeVisible(face);

    // texture fine de la façade (métal brossé)
    noise = juce::Image(juce::Image::ARGB, 256, 256, true);
    juce::Random rnd(7);
    for (int y = 0; y < 256; ++y)
        for (int x = 0; x < 256; ++x)
            noise.setPixelAt(x, y, juce::Colours::white.withAlpha((float)rnd.nextInt(24) / 255.f));

    for (auto* c : std::initializer_list<juce::Component*>{&browser, &bpm, &presetBpm, &hostSync, &linkButton, &lp, &hp, &warmth, &masterFx,
                                                            &sendFx, &modFx, &fade, &master, &metroVol, &metronome, &setupSave, &setupList, &settings, &rec,
                                                            &masterMute, &mono, &signature, &stop, &play})
        face.addAndMakeVisible(c);
    for (int i = 0; i < kNumTracks; ++i) {
        strips.push_back(std::make_unique<ChannelStrip>(p, i));
        face.addAndMakeVisible(*strips.back());
        strips.back()->onLoopDropped = [this](int track, const juce::String& rel) {
            juce::File f;
            if (juce::File::isAbsolutePath(rel)) f = juce::File(rel);  // chemin complet (loop incluse ou du dossier)
            else if (auto lib = proc.library()) f = juce::File(juce::String::fromUTF8(lib->root.c_str())).getChildFile(rel);
            if (!AfricanLoopsProcessor::loopExists(f)) return;
            proc.setTargetTrack(track);
            if (auto c = proc.currentOf(track); c && c->file == f) return;
            proc.chooseLoop(f);  // sur cette tranche ; enregistrée par Ableton / Logic (automation « Loop »)
        };
    }

    sliderAtts.push_back(std::make_unique<SliderAtt>(p.params, ids::bpm, bpm));
    styleKnob(lp);
    styleKnob(hp);
    styleKnob(warmth);
    lp.setDoubleClickReturnValue(true, 1.0);
    hp.setDoubleClickReturnValue(true, 0.0);
    warmth.setDoubleClickReturnValue(true, 0.0);
    styleKnob(master);
    master.setDoubleClickReturnValue(true, 1.0);
    styleKnob(metroVol);
    metroVol.setDoubleClickReturnValue(true, 1.0);
    sliderAtts.push_back(std::make_unique<SliderAtt>(p.params, ids::lp, lp));
    sliderAtts.push_back(std::make_unique<SliderAtt>(p.params, ids::hp, hp));
    sliderAtts.push_back(std::make_unique<SliderAtt>(p.params, ids::warmth, warmth));
    sliderAtts.push_back(std::make_unique<SliderAtt>(p.params, ids::master, master));
    sliderAtts.push_back(std::make_unique<SliderAtt>(p.params, ids::metroVol, metroVol));

    for (auto [b, id] : {std::pair<ui::HwButton*, juce::String>{&presetBpm, ids::presetBpm}, {&hostSync, ids::syncHost}, {&linkButton, ids::link},

                         {&metronome, ids::metronome}, {&masterMute, ids::masterMute}, {&mono, ids::mono}}) {
        b->setClickingTogglesState(true);
        buttonAtts.push_back(std::make_unique<ButtonAtt>(p.params, id, *b));
    }
    presetBpm.setLed(false);
    presetBpm.setTooltip(proc.isInHost() ? juce::String::fromUTF8("Allumé : chaque loop joue à son propre tempo (LINK allumé : le tempo du DAW)")
                                         : juce::String::fromUTF8("Allumé : la loop joue à son tempo d'origine"));
    hostSync.setTooltip(juce::String::fromUTF8("Allumé : suit le tempo et la lecture de votre logiciel de musique"));
    linkButton.setTooltip(juce::String::fromUTF8("LINK : les loops prennent le tempo de votre DAW et suivent son Play et ses mesures"));
    linkButton.setVisible(proc.isInHost());  // le logiciel seul n'a pas de DAW à suivre
    masterFx.setTooltip(juce::String::fromUTF8("MIX BUS : égaliseur, compresseur et limiteur du mix. Un clic l'allume et ouvre sa page, un autre l'éteint"));
    sendFx.setTooltip(juce::String::fromUTF8("Réverbération et envoi de chaque piste (ouvre la page)"));
    modFx.setTooltip(juce::String::fromUTF8("Chorus, flanger, phaser, trémolo et écho (ouvre la page)"));
    fade.setTooltip(juce::String::fromUTF8("Fondus et fondu enchaîné (ouvre la page)"));
    // les boutons du rack ouvrent la page des effets ; allumés = effet actif
    // MIX BUS : un clic l'allume (et ouvre sa page), un autre l'éteint
    masterFx.onClick = [this] {
        const bool on = paramValue(proc, ids::masterFx) > 0.5f;
        setParam(proc, ids::masterFx, on ? 0.f : 1.f);
        masterFx.setToggleState(!on, juce::dontSendNotification);
        if (!on) openFx(FxPage::Master);
        else if (fxPage.isVisible()) closeFx();
    };
    sendFx.onClick = [this] { openFx(FxPage::Send); };
    modFx.onClick = [this] { openFx(FxPage::Mod); };
    fade.onClick = [this] { openFx(FxPage::Fade); };
    fxPage.onClose = [this] { closeFx(); };
    face.addChildComponent(fxPage);
    face.addChildComponent(activateBtn);
    activateBtn.setTooltip(juce::String::fromUTF8("Entrer la clé de licence"));
    activateBtn.setToggleState(true, juce::dontSendNotification);  // toujours allumé
    activateBtn.onClick = [this] {
        licenceOpenedByUser = true;
        updateLicence();
    };
    face.addChildComponent(setLive);
    setLive.onClose = [this] { showSetLive(false); };
    setLive.onFillMode = [this](bool on) {
        setLive.setBounds(on ? juce::Rectangle<int>(X0 + 6, 380, kW - 2 * X0 - 12, kH - 386) : juce::Rectangle<int>(X0 + 6, 54, kW - 2 * X0 - 12, kH - 62));
    };
    face.addAndMakeVisible(setLiveButton);
    setLiveButton.setTooltip(juce::String::fromUTF8("Le mode live : vos loops en rangées, un clic et elles partent à la mesure suivante"));
    setLiveButton.onClick = [this] { showSetLive(!setLive.isVisible()); };
    face.addChildComponent(licencePanel);
    licencePanel.onDone = [this] {
        licenceOpenedByUser = false;
        updateLicence();
    };
    rec.setTooltip(juce::String::fromUTF8("Enregistrer ce que joue le plugin (calé sur les mesures). Glissez ce bouton vers votre logiciel pour déposer le dernier enregistrement"));
    rec.onClick = [this] {
        if (proc.isRecording()) proc.stopRecording();
        else proc.startRecording();
        rec.setToggleState(proc.isRecording(), juce::dontSendNotification);
    };
    setupSave.setTooltip(juce::String::fromUTF8("Enregistrer tout : la loop, le tempo, le mixer et les effets"));
    setupSave.onClick = [this] { saveSetupDialog(); };
    setupList.setTooltip(juce::String::fromUTF8("Rappeler un setup enregistré"));
    setupList.onClick = [this] { setupsMenu(); };
    settings.setTooltip(juce::String::fromUTF8("Ouvrir les paramètres (langue)"));
    settings.onClick = [this] { showPage(settingsPage.isVisible() ? nullptr : &settingsPage); };
    face.addChildComponent(settingsPage);
    face.addChildComponent(loopEditor);
    settingsPage.onClose = [this] { showPage(nullptr); };
    settingsPage.onEditLoops = [this] { showPage(&loopEditor); };
    settingsPage.onLicence = [this] {
        showPage(nullptr);
        licenceOpenedByUser = true;
        updateLicence();
    };
    settingsPage.onChooseFolder = [this] { browser.chooseFolder(); };
    settingsPage.onLanguage = [this] { languageChanged(); };
    loopEditor.onClose = [this] { showPage(nullptr); };
    lp.setTooltip(juce::String::fromUTF8("Filtre passe-bas : enlève les aigus"));
    hp.setTooltip(juce::String::fromUTF8("Filtre passe-haut : enlève les graves"));
    warmth.setTooltip(juce::String::fromUTF8("Chaleur : saturation douce"));
    signature.setTooltip(juce::String::fromUTF8("En haut : la mesure — 3/4 rejoue chaque mesure en valse, 6/8 lui donne un "
                                                "balancement ternaire. En bas : la vitesse (normale, deux fois plus vite, deux fois plus lent)"));

    play.setClickingTogglesState(false);
    play.onClick = [this] { proc.setPlaying(true); };
    stop.onClick = [this] { proc.setPlaying(false); };

    constrainer.setFixedAspectRatio((double)kW / kH);
    constrainer.setSizeLimits(kW / 2, kH / 2, kW * 2, kH * 2);
    setConstrainer(&constrainer);
    setResizable(true, true);
    setWantsKeyboardFocus(!proc.isInHost());
    if (proc.isInHost()) {
        // dans Ableton : la barre d'espace et les raccourcis restent à Ableton (Play / Stop / enregistrement) ;
        // seules les cases de texte (recherche, noms) prennent le clavier quand on clique dedans
        std::function<void(juce::Component&)> noFocus = [&](juce::Component& c) {
            for (auto* ch : c.getChildren()) {
                if (dynamic_cast<juce::TextEditor*>(ch) == nullptr) {
                    ch->setMouseClickGrabsKeyboardFocus(false);
                    ch->setWantsKeyboardFocus(false);
                }
                noFocus(*ch);
            }
        };
        noFocus(*this);
    }
    setSize(kW, kH);
    layout();
    startTimerHz(30);
}

AfricanLoopsEditor::~AfricanLoopsEditor() {
    stopTimer();
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    setLookAndFeel(nullptr);
}

void AfricanLoopsEditor::paint(juce::Graphics& g) { g.fillAll(juce::Colours::black); }

void AfricanLoopsEditor::resized() {
    face.setBounds(0, 0, kW, kH);
    face.setTransform(juce::AffineTransform::scale((float)getWidth() / kW, (float)getHeight() / kH));
}

void AfricanLoopsEditor::layout() {
    browser.setBounds(X0 + 24, 92, 560, 274);
    bpm.setBounds(X0 + 608, 92, 84, 44);
    hostSync.setBounds(X0 + 608, 140, 41, 18);
    linkButton.setBounds(X0 + 651, 140, 41, 18);
    presetBpm.setBounds(X0 + 710, 98, 102, 26);
    lp.setBounds(X0 + 624, 182, 50, 50);
    hp.setBounds(X0 + 624, 246, 50, 50);
    warmth.setBounds(X0 + 624, 310, 50, 50);
    fxPage.setBounds(X0 + 6, 384, 782, 328);
    licencePanel.setBounds(0, 0, kW, kH);
    settingsPage.setBounds(X0 + 6, 54, kW - 2 * X0 - 12, kH - 62);
    loopEditor.setBounds(X0 + 6, 54, kW - 2 * X0 - 12, kH - 62);
    setLiveButton.setBounds(X0 + 40, 14, 130, 30);
    activateBtn.setBounds(0, 0, 0, 0);  // plus utilisé : sans licence, l'écran d'activation couvre tout
    if (!setLive.isFillMode()) setLive.setBounds(X0 + 6, 54, kW - 2 * X0 - 12, kH - 62);
    setupSave.setBounds(kW - X0 - 330, 17, 150, 26);
    setupList.setBounds(kW - X0 - 172, 17, 110, 26);
    settings.setBounds(kW - X0 - 56, 17, 32, 26);
    masterFx.setBounds(X0 + 712, 200, 54, 44);
    sendFx.setBounds(X0 + 770, 200, 54, 44);
    modFx.setBounds(X0 + 712, 250, 54, 44);
    fade.setBounds(X0 + 770, 250, 54, 44);
    for (int i = 0; i < kNumTracks; ++i) strips[(size_t)i]->setBounds(X0 + 66 + i * 90, 388, 79, 318);
    master.setBounds(X0 + 826, 410, 150, 150);
    metronome.setBounds(X0 + 1026, 408, 60, 24);
    metroVol.setBounds(X0 + 1034, 446, 44, 44);
    masterMute.setBounds(X0 + 1039, 506, 34, 22);
    mono.setBounds(X0 + 796, 574, 92, 18);
    signature.setBounds(X0 + 796, 596, 322, 72);
    stop.setBounds(X0 + 796, 676, 100, 34);
    rec.setBounds(X0 + 902, 676, 54, 34);
    play.setBounds(X0 + 962, 676, 156, 34);
}

void AfricanLoopsEditor::syncChannelNames() {
    juce::StringArray names;
    const int t = proc.targetTrack();
    for (int i = 0; i < kNumTracks; ++i) {
        auto c = proc.currentOf(i);
        const auto n = c ? c->file.getFileNameWithoutExtension() : juce::String();
        strips[(size_t)i]->setName(n);
        strips[(size_t)i]->setChosen(i == t);
        names.add(n);
    }
    fxPage.setTrackNames(names);
}

juce::String AfricanLoopsEditor::Tooltips::getTipFor(juce::Component& c) { return lang::tr(juce::TooltipWindow::getTipFor(c)); }

void AfricanLoopsEditor::GearButton::paintButton(juce::Graphics& g, bool over, bool down) {
    ui::HwButton::paintButton(g, over, down);
    // roue dentée
    auto c = getLocalBounds().toFloat().withTrimmedBottom(2).getCentre().translated(0, down ? 1.f : 0.f);
    juce::Path p;
    const int teeth = 8;
    const float ro = 7.5f, ri = 5.6f;
    for (int i = 0; i < teeth * 4; ++i) {
        const float a = juce::MathConstants<float>::twoPi * (float)i / (teeth * 4);
        const float r = (i % 4 == 0 || i % 4 == 1) ? ro : ri;
        const auto pt = c + juce::Point<float>(std::sin(a) * r, -std::cos(a) * r);
        if (i == 0) p.startNewSubPath(pt);
        else p.lineTo(pt);
    }
    p.closeSubPath();
    p.addEllipse(c.x - 2.4f, c.y - 2.4f, 4.8f, 4.8f);
    p.setUsingNonZeroWinding(false);
    g.setColour(over ? col::amber : col::engrave);
    g.fillPath(p);
}

void AfricanLoopsEditor::settingsMenu() {
    juce::PopupMenu m;
    m.addSectionHeader(TR("LANGUE"));
    for (int l = 0; l < lang::Count; ++l) m.addItem(1 + l, lang::nativeName((lang::Id)l), true, l == lang::current());
    m.addSeparator();
    m.addSectionHeader(TR("LOOPS"));
    m.addItem(50, TR("Couper le décompte des baguettes au début des beats"), true, africanloops::trimCountIn());
    juce::Component::SafePointer<AfricanLoopsEditor> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&settings), [safe](int r) {
        if (!safe || r <= 0) return;
        if (r == 50) {
            safe->proc.setCountInTrim(!africanloops::trimCountIn());
            return;
        }
        lang::set((lang::Id)(r - 1));
        safe->languageChanged();
    });
}

// Nouvelle langue : tout est redessiné (les textes sont traduits au dessin).
void AfricanLoopsEditor::languageChanged() {
    shownLang = lang::current();
    face.background = {};
    browser.search.setTextToShowWhenEmpty(TR("Rechercher une loop…"), col::lcdDim.withAlpha(0.7f));
    browser.refreshLibrary();
    std::function<void(juce::Component&)> all = [&](juce::Component& c) {
        c.repaint();
        for (auto* ch : c.getChildren()) all(*ch);
    };
    all(*this);
}

void AfricanLoopsEditor::showPage(juce::Component* page) {
    for (auto* c : std::initializer_list<juce::Component*>{&settingsPage, &loopEditor}) c->setVisible(c == page);
    if (page) {
        showSetLive(false);
        closeFx();
        page->toFront(false);
        if (licencePanel.isVisible()) licencePanel.toFront(false);
    }
    settings.setToggleState(page != nullptr, juce::dontSendNotification);
}

void AfricanLoopsEditor::showSetLive(bool on) {
    setLive.setVisible(on);
    setLiveButton.setToggleState(on, juce::dontSendNotification);
    if (!on && setLive.isFillMode()) setLive.setFillMode(false);
    if (on) {
        closeFx();
        settingsPage.setVisible(false);
        loopEditor.setVisible(false);
        setLive.toFront(false);
        if (licencePanel.isVisible()) licencePanel.toFront(false);
    }
}

void AfricanLoopsEditor::openFx(FxPage::Tab t) {
    fxPage.show(t);
    fxPage.setVisible(true);
    fxPage.toFront(false);
    for (auto& st : strips) st->setVisible(false);
}

void AfricanLoopsEditor::closeFx() {
    fxPage.setVisible(false);
    for (auto& st : strips) st->setVisible(true);
}

void AfricanLoopsEditor::saveSetupDialog() {
    auto c = proc.current();
    const auto suggestion = c ? c->file.getFileNameWithoutExtension() : juce::String("Mon setup");
    juce::Component::SafePointer<AfricanLoopsEditor> safe(this);
    askText(TR("Enregistrer le setup"),
            TR("Nom du setup (la loop, le tempo, le mixer et les effets sont gardés) :"), suggestion,
            [safe](const juce::String& name) {
                if (!safe) return;
                bool exists = false;
                for (const auto& si : safe->proc.setups()) exists |= si.name == name;
                if (!exists) { safe->proc.saveSetup(name); return; }
                juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, TR("Setup existant"),
                                                   TR("Remplacer le setup « ") + name + TR(" » ?"),
                                                   TR("Remplacer"), TR("Annuler"), nullptr,
                                                   juce::ModalCallbackFunction::create([safe, name](int r) {
                                                       if (safe && r == 1) safe->proc.saveSetup(name);
                                                   }));
            });
}

void AfricanLoopsEditor::setupsMenu() {
    const auto list = proc.setups();
    juce::PopupMenu m, ren, del;
    m.addSectionHeader(TR("CHARGER UN SETUP"));
    if (list.isEmpty()) m.addItem(-1, TR("Aucun setup enregistré pour l'instant"), false);
    for (int i = 0; i < list.size(); ++i) {
        const auto& si = list.getReference(i);
        juce::String t = si.name;
        if (si.loop.isNotEmpty()) t << "   -   " << si.loop;
        if (si.bpm > 0) t << "   " << bpmText(si.bpm) << " BPM";
        m.addItem(100 + i, t);
        ren.addItem(1000 + i, si.name);
        del.addItem(2000 + i, si.name);
    }
    if (!list.isEmpty()) {
        m.addSeparator();
        m.addSubMenu(TR("Renommer"), ren);
        m.addSubMenu(TR("Supprimer"), del);
    }
    m.addSeparator();
    m.addItem(1, TR("Ouvrir le dossier des setups"));
    juce::Component::SafePointer<AfricanLoopsEditor> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&setupList), [safe, list](int r) {
        if (!safe || r <= 0) return;
        if (r == 1) {
            auto d = AfricanLoopsProcessor::setupsFolder();
            d.createDirectory();
            d.startAsProcess();
        } else if (r >= 2000) {
            const auto name = list[r - 2000].name;
            juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon, TR("Supprimer le setup"),
                                               TR("Supprimer « ") + name + TR(" » ?"), TR("Supprimer"),
                                               TR("Annuler"), nullptr, juce::ModalCallbackFunction::create([safe, name](int res) {
                                                   if (safe && res == 1) safe->proc.deleteSetup(name);
                                               }));
        } else if (r >= 1000) {
            const auto name = list[r - 1000].name;
            askText(TR("Renommer le setup"), TR("Nouveau nom :"), name,
                    [safe, name](const juce::String& to) {
                        if (safe && to != name) safe->proc.renameSetup(name, to);
                    });
        } else if (r >= 100) {
            safe->proc.loadSetup(list[r - 100].name);
        }
    });
}

void AfricanLoopsEditor::updateLicence() {
    const auto st = Licence::get().status();
    const bool locked = st.state == Licence::State::Locked;
    activateBtn.setVisible(false);
    const bool show = locked;  // sans licence : seulement l'écran d'activation
    if (show) {
        licencePanel.refresh(st);
        if (!licencePanel.isVisible()) {
            licencePanel.setVisible(true);
            licencePanel.toFront(true);
        }
    } else {
        licencePanel.setVisible(false);
    }
}

void AfricanLoopsEditor::timerCallback() {
    if (shownLang != lang::current()) languageChanged();  // changée dans une autre fenêtre du plugin
    rec.setToggleState(proc.isRecording(), juce::dontSendNotification);
    if (--licenceTicks <= 0) {  // toutes les 2 secondes
        licenceTicks = 60;
        updateLicence();
    }
    if (proc.libraryCounter() != lastLibs) {
        lastLibs = proc.libraryCounter();
        browser.refreshLibrary();
    }
    if (proc.loadCounter() != lastLoads) {
        lastLoads = proc.loadCounter();
        syncChannelNames();
        browser.rebuildLoops();
        browser.repaint();
    }
    const bool busy = proc.isScanning() || proc.isLoading();
    if (busy && (!wasBusy || ++busyTicks % 6 == 0))  // 5 fois par seconde suffit pour un compteur
        browser.repaintBusy(proc.isScanning() && !proc.library() && !proc.builtInLibrary());
    if (!busy && wasBusy) browser.repaint();
    wasBusy = busy;
    const bool playing = proc.isPlaying();
    if (playing || playing != wasPlaying) browser.wave.repaint();
    if (playing != wasPlaying) browser.loopList.repaint();
    wasPlaying = playing;
    for (auto& s : strips) s->updateMeter();
    const bool synced = proc.isHostSynced();
    bpm.setEnabled(!synced);
    if (const double b = proc.displayedBPM(); std::abs(b - shownBpm) > 1e-6) {
        shownBpm = b;
        bpm.repaint();
    }
    play.setToggleState(playing, juce::dontSendNotification);
    masterFx.setToggleState(paramValue(proc, ids::masterFx) > 0.5f, juce::dontSendNotification);
    sendFx.setToggleState(paramValue(proc, ids::sendFx) > 0.5f, juce::dontSendNotification);
    modFx.setToggleState(paramValue(proc, ids::modFx) > 0.5f || paramValue(proc, ids::echo) > 0.5f, juce::dontSendNotification);
    fade.setToggleState(paramValue(proc, ids::fade) > 0.5f || paramValue(proc, ids::xfade) > 0.5f, juce::dontSendNotification);
    if (const float sig = paramValue(proc, ids::signature) * 10 + paramValue(proc, ids::feel); std::abs(sig - shownSignature) > 1e-3f) {
        shownSignature = sig;
        signature.repaint();
    }
    if (const float mv = paramValue(proc, ids::master); std::abs(mv - shownMaster) > 1e-5f) {
        shownMaster = mv;
        face.repaint(master.getBounds());
    }
    if (const int peers = proc.isFollowingDaw() ? -2 : proc.isLinkActive() || proc.isTempoPushActive() ? proc.linkPeers() + (proc.isTempoPushActive() ? 1000 : 0) : -1;
        synced != wasSynced || peers != shownPeers) {
        wasSynced = synced;
        shownPeers = peers;
        face.repaint(X0 + 300, kH - 22, kW - 2 * X0 - 320, 18);
    }
    float l, r;
    proc.meters(l, r);
    if (l < 0.0005f && r < 0.0005f && peakHoldL < 0.0005f && peakHoldR < 0.0005f && metersIdle) return;  // silence : rien à redessiner
    metersIdle = l < 0.0005f && r < 0.0005f;
    if (l >= peakHoldL || r >= peakHoldR || ++holdCount > 45) {
        peakHoldL = std::max(l, holdCount > 45 ? 0.f : peakHoldL);
        peakHoldR = std::max(r, holdCount > 45 ? 0.f : peakHoldR);
        if (holdCount > 45) holdCount = 0;
    }
    face.repaint(X0 + 830, 92, 300, 280);
}

bool AfricanLoopsEditor::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress::escapeKey && (settingsPage.isVisible() || loopEditor.isVisible())) {
        showPage(nullptr);
        return true;
    }
    if (k == juce::KeyPress::escapeKey && setLive.isVisible()) {
        showSetLive(false);
        return true;
    }
    if (k == juce::KeyPress::escapeKey && fxPage.isVisible()) {
        closeFx();
        return true;
    }
    if (k == juce::KeyPress::spaceKey) {
        if (proc.isInHost()) return false;  // Ableton : c'est son Play (le plugin suit)
        proc.setPlaying(!proc.isPlaying());
        return true;
    }
    if (k == juce::KeyPress::downKey || k == juce::KeyPress::upKey) {
        if (browser.search.hasKeyboardFocus(true) || browser.loopList.hasKeyboardFocus(true)) return false;  // gérées par la liste
        browser.step(k == juce::KeyPress::downKey ? 1 : -1);
        return true;
    }
    return false;
}

bool AfricanLoopsEditor::isInterestedInFileDrag(const juce::StringArray& files) {
    for (const auto& f : files) {
        juce::File file(f);
        if (file.isDirectory() || file.hasFileExtension("wav;wave;mp3")) return true;
    }
    return false;
}

void AfricanLoopsEditor::filesDropped(const juce::StringArray& files, int, int) {
    for (const auto& f : files) {
        juce::File file(f);
        if (file.isDirectory()) { proc.scanFolderAsync(file); return; }
        if (file.hasFileExtension("wav;wave;mp3")) { proc.chooseLoop(file); return; }
    }
}

// ---------------------------------------------------------------- façade

void AfricanLoopsEditor::Face::paint(juce::Graphics& g) {
    // Le fond (bois, métal, logo, étiquettes) ne change jamais : il est dessiné une
    // seule fois, à la résolution réelle de l'écran, puis simplement recopié.
    const float sc = std::max(0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (!background.isValid() || std::abs(sc - backgroundScale) > 0.01f) {
        backgroundScale = sc;
        background = juce::Image(juce::Image::RGB, std::max(1, juce::roundToInt(kW * sc)), std::max(1, juce::roundToInt(kH * sc)), false);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(sc));
        paintStatic(bg);
    }
    g.drawImageTransformed(background, juce::AffineTransform::scale(1.f / sc));
    // texte d'état (change rarement) : seulement si sa zone est à redessiner
    if (!g.clipRegionIntersects({X0 + 300, kH - 22, kW - 2 * X0 - 320, 18})) return;
    g.setColour(col::engraveDark);
    g.setFont(ui::font(9.f));
    juce::String status = juce::String((int)std::lround(ed.proc.getSampleRate() > 0 ? ed.proc.getSampleRate() : 44100)) + TR(" Hz  -  8 pistes");
    if (ed.proc.isLinkActive()) {
        const int n = ed.proc.linkPeers();
        status << TR("  -  Ableton Link : ") << (n == 0 ? TR("en attente d'un autre logiciel")
                                                                            : juce::String(n) + (n > 1 ? TR(" logiciels") : TR(" logiciel")));
    } else if (ed.proc.isFollowingDaw()) {
        status << TR("  -  LINK : au tempo du DAW");
    } else if (ed.proc.isHostSynced()) {
        status << TR("  -  calé sur le logiciel hôte");
    }
    if (ed.proc.isTempoPushActive())
        status << (ed.proc.linkPeers() > 0 ? TR("  -  Ableton prend le tempo des loops")
                                           : TR("  -  activez LINK dans Ableton pour qu'il prenne le tempo des loops"));
    if (ed.proc.isTempoPushActive() && ed.proc.linkPeers() == 0) g.setColour(col::amber);  // à faire dans Ableton : bien visible
    ui::fitText(g, status, X0 + 300, kH - 20, kW - 2 * X0 - 326, 14, juce::Justification::centredRight);
}

void AfricanLoopsEditor::Face::paintStatic(juce::Graphics& g) {
    const auto W = (float)kW, H = (float)kH;
    // joues en bois
    juce::Random rnd(3);
    for (float x0 : {0.f, W - X0}) {
        juce::ColourGradient wood(juce::Colour(0xff2b170d), x0, 0, juce::Colour(0xff22120a), x0 + X0, 0, false);
        wood.addColour(0.3, juce::Colour(0xff6b3e22));
        wood.addColour(0.55, juce::Colour(0xff80502e));
        wood.addColour(0.85, juce::Colour(0xff4a2a17));
        g.setGradientFill(wood);
        g.fillRect(x0, 0.f, (float)X0, H);
        for (int i = 0; i < 90; ++i) {  // veines du bois
            g.setColour(juce::Colours::black.withAlpha(0.08f + rnd.nextFloat() * 0.12f));
            float y = rnd.nextFloat() * H;
            g.fillRect(x0, y, (float)X0, 1.f + rnd.nextFloat() * 2);
        }
        // motif africain gravé dans le bois : losanges et chevrons, de haut en bas
        const float cx = x0 + X0 * 0.5f, hw = X0 * 0.3f;
        for (float y = 30; y < H - 20; y += 46) {
            juce::Path p;
            p.addQuadrilateral(cx, y - hw, cx + hw, y, cx, y + hw, cx - hw, y);
            p.addQuadrilateral(cx, y - hw * 0.45f, cx + hw * 0.45f, y, cx, y + hw * 0.45f, cx - hw * 0.45f, y);
            juce::Path ch;  // chevrons entre deux losanges
            for (float k : {0.f, 7.f}) {
                ch.startNewSubPath(cx - hw, y + hw + 6 + k);
                ch.lineTo(cx, y + hw + 12 + k);
                ch.lineTo(cx + hw, y + hw + 6 + k);
            }
            for (auto* path : {&p, &ch}) {
                g.setColour(juce::Colour(0xffd8a060).withAlpha(0.16f));
                g.strokePath(*path, juce::PathStrokeType(1.2f), juce::AffineTransform::translation(0, 1));
                g.setColour(juce::Colours::black.withAlpha(0.45f));
                g.strokePath(*path, juce::PathStrokeType(1.4f));
            }
        }
    }
    // façade en métal sombre
    auto panel = juce::Rectangle<float>((float)X0, 0, W - 2 * X0, H);
    juce::ColourGradient metal(col::panelTop, 0, 0, col::panelBottom, 0, H, false);
    metal.addColour(0.55, juce::Colour(0xff1d1c1b));
    g.setGradientFill(metal);
    g.fillRect(panel);
    g.setTiledImageFill(ed.noise, 0, 0, 0.5f);
    g.fillRect(panel);
    g.setColour(juce::Colour(0xff555555));
    g.drawLine(panel.getX(), 0.5f, panel.getRight(), 0.5f);
    // grands modules : TEMPO / TONE / EFFECTS, le mixer, la sortie et le rythme
    for (auto m : {juce::Rectangle<float>(X0 + 592.f, 64, 236, 312), juce::Rectangle<float>(X0 + 56.f, 383, 730, 330),
                   juce::Rectangle<float>(X0 + 790.f, 383, 338, 330)}) {
        g.setColour(juce::Colours::white.withAlpha(0.018f));
        g.fillPath(ui::cut(m, 16));
        g.setColour(juce::Colours::black.withAlpha(0.65f));
        g.strokePath(ui::cut(m, 16), juce::PathStrokeType(1.4f));
        g.setColour(col::amber.withAlpha(0.16f));
        g.strokePath(ui::cut(m.reduced(3), 14), juce::PathStrokeType(1.f));
    }
    // vis
    for (auto pt : {juce::Point<float>(X0 + 14, 14), {W - X0 - 14, 14}, {X0 + 14, H - 14}, {W - X0 - 14, H - 14}}) {
        juce::ColourGradient s(juce::Colour(0xffdddddd), pt.x - 2, pt.y - 2, juce::Colour(0xff333333), pt.x + 5, pt.y + 5, true);
        g.setGradientFill(s);
        g.fillEllipse(pt.x - 6, pt.y - 6, 12, 12);
        g.setColour(juce::Colour(0xff2a2a2a));
        g.drawLine(pt.x - 4, pt.y + 2.5f, pt.x + 4, pt.y - 2.5f, 2);
    }
    // en-tête : grilles d'aération, motifs, logo
    g.setColour(juce::Colour(0xff0a0a0a));
    g.drawLine(panel.getX(), 58, panel.getRight(), 58);
    g.setColour(juce::Colour(0xff3a3936));
    g.drawLine(panel.getX(), 59, panel.getRight(), 59);
    for (float vx : std::initializer_list<float>{}) {  // grilles d'aération retirées : bouton SET LIVE à gauche, setups à droite
        for (int i = 0; i < 22; ++i) {
            auto r = juce::Rectangle<float>(vx + i * 9, 18, 4, 22);
            g.setColour(juce::Colour(0xff444444));
            g.fillRoundedRectangle(r.translated(0, 1), 2);
            g.setColour(juce::Colour(0xff050505));
            g.fillRoundedRectangle(r, 2);
        }
    }
    {
        const juce::String name = "AFRICAN LOOPS";
        auto f = ui::fixedFont(27.7f, true).withExtraKerningFactor(0.09f);  // logo : même taille qu'avant l'agrandissement des textes
        juce::GlyphArrangement ga;
        ga.addLineOfText(f, name, 0, 0);
        juce::Path path;
        ga.createPath(path);
        auto pb = path.getBounds();
        const float proW = 58, total = pb.getWidth() + 14 + proW;
        const float x = (W - total) / 2, y = 41;
        path.applyTransform(juce::AffineTransform::translation(x - pb.getX(), y));
        pb = path.getBounds();  // position réelle du texte, pour placer « PRO » juste après
        g.setColour(juce::Colours::black.withAlpha(0.7f));
        g.fillPath(path, juce::AffineTransform::translation(0, 2));
        juce::ColourGradient gold(juce::Colour(0xfffff1cf), 0, y - 26, juce::Colour(0xfff1c27a), 0, y + 2, false);
        gold.addColour(0.45, juce::Colour(0xffe0a54a));
        gold.addColour(0.55, juce::Colour(0xff8d5a1c));
        g.setGradientFill(gold);
        g.fillPath(path);
        auto pro = juce::Rectangle<float>(pb.getRight() + 14, pb.getCentreY() - 11, proW, 22);
        g.setColour(col::amber);
        g.setFont(ui::fixedFont(12.f, true).withExtraKerningFactor(0.3f));
        ui::fitText(g, "PRO", pro.withTrimmedBottom(8), juce::Justification::centredLeft);  // en exposant, sans cadre
        // signature
        {
            auto fBy = ui::fixedFont(9.6f).italicised().withExtraKerningFactor(0.18f);
            auto fName = ui::fixedFont(9.6f, true).withExtraKerningFactor(0.22f);
            const float wBy = juce::GlyphArrangement::getStringWidth(fBy, "by "), wName = juce::GlyphArrangement::getStringWidth(fName, "JB PRAISE");
            const float bx = (W - wBy - wName) / 2, by0 = 41;
            g.setColour(juce::Colours::black.withAlpha(0.8f));
            g.setFont(fBy);
            ui::fitText(g, "by ", juce::Rectangle<float>(bx, by0 + 1, wBy, 13), juce::Justification::left);
            g.setFont(fName);
            ui::fitText(g, "JB PRAISE", juce::Rectangle<float>(bx + wBy, by0 + 1, wName + 4, 13), juce::Justification::left);
            g.setColour(juce::Colour(0xffe8c690));
            g.setFont(fBy);
            ui::fitText(g, "by ", juce::Rectangle<float>(bx, by0, wBy, 13), juce::Justification::left);
            g.setColour(juce::Colour(0xfff1c27a));
            g.setFont(fName);
            ui::fitText(g, "JB PRAISE", juce::Rectangle<float>(bx + wBy, by0, wName + 4, 13), juce::Justification::left);
        }
    }
    // étiquettes gravées
    auto label = [&](const char* t, int x, int y, int w, float size = 9.5f) {
        ui::drawEngraved(g, juce::String::fromUTF8(t), {x, y, w, 14}, size);
    };
    label("BIBLIOTHÈQUE DE LOOPS", X0 + 24, 72, 560);
    label("TEMPO", X0 + 600, 72, 100);
    label("LOOP TEMPO", X0 + 710, 72, 102);
    label("TONE", X0 + 594, 164, 110);
    label("EFFECTS", X0 + 712, 164, 112);
    label("LP", X0 + 624, 232, 50, 8);
    label("HP", X0 + 624, 296, 50, 8);
    label("WARMTH", X0 + 614, 360, 70, 8);
    label("LEVELS", X0 + 830, 72, 300);
    label("OUTPUT", X0 + 826, 392, 150);
    label("CLICK", X0 + 1006, 392, 100);
    label("VOLUME", X0 + 1006, 492, 100, 8);
    label("MUTE", X0 + 1006, 530, 100, 8);
    ui::drawEngraved(g, "RHYTHM", {X0 + 1000, 576, 118, 14}, 8.f, juce::Justification::centredRight);
    // séparation haut / bas
    g.setColour(juce::Colour(0xff0a0a0a));
    g.drawLine(X0 + 16, 378, W - X0 - 16, 378);
    g.setColour(juce::Colour(0xff3a3936));
    g.drawLine(X0 + 16, 379, W - X0 - 16, 379);
    // encastrements
    ui::drawRecess(g, juce::Rectangle<float>(X0 + 20.f, 88, 568, 282), 8);
    // vumètres
    auto mr = juce::Rectangle<float>(X0 + 830.f, 92, 300, 280);
    ui::drawRecess(g, mr, 6);
    g.setFont(ui::font(8.f));
    g.setColour(col::engraveDark);
    const char* marks[] = {"+6", "0", "-6", "-12", "-18", "-24", "-36", "-48", "-60"};
    const float dbs[] = {6, 0, -6, -12, -18, -24, -36, -48, -60};
    for (int i = 0; i < 9; ++i) {
        float y = juce::jmap(dbs[i], 6.f, -60.f, mr.getY() + 18, mr.getBottom() - 26);
        ui::fitText(g, marks[i], (int)mr.getX() + 70, (int)y - 5, 24, 10, juce::Justification::centredRight);
        ui::fitText(g, marks[i], (int)mr.getX() + 172, (int)y - 5, 24, 10, juce::Justification::centredLeft);
    }
}

void AfricanLoopsEditor::Face::paintOverChildren(juce::Graphics& g) {
    if (ed.licencePanel.isVisible() || (ed.setLive.isVisible() && !ed.setLive.isFillMode()) || ed.settingsPage.isVisible() || ed.loopEditor.isVisible())
        return;  // écran d'activation ou SET LIVE par-dessus tout
    // vumètres de sortie (seulement si leur zone est à redessiner : ailleurs, rien à faire)
    auto mr = juce::Rectangle<float>(X0 + 830.f, 92, 300, 280);
    if (g.clipRegionIntersects(mr.toNearestInt())) paintMeters(g, mr);
    if (ed.setLive.isVisible()) return;  // SET LIVE en mode REMPLIR : il couvre le bouton Master
    paintMasterLcd(g);
}

void AfricanLoopsEditor::Face::paintMeters(juce::Graphics& g, juce::Rectangle<float> mr) {
    float l, r;
    ed.proc.meters(l, r);
    auto barL = juce::Rectangle<float>(mr.getX() + 100, mr.getY() + 16, 26, mr.getHeight() - 40);
    ui::drawLedBar(g, barL, l, 40, true, ed.peakHoldL);
    ui::drawLedBar(g, barL.translated(40, 0), r, 40, true, ed.peakHoldR);
    g.setColour(col::engrave);
    g.setFont(ui::font(9.f, true));
    ui::fitText(g, "L", barL.withY(mr.getBottom() - 22).withHeight(14), juce::Justification::centred);
    ui::fitText(g, "R", barL.translated(40, 0).withY(mr.getBottom() - 22).withHeight(14), juce::Justification::centred);
    auto peak = juce::Rectangle<float>(mr.getRight() - 90, mr.getY() + 14, 76, 82);
    ui::drawLcd(g, peak);
    const float pk = std::max(ed.peakHoldL, ed.peakHoldR);
    auto in = peak.reduced(7, 5);
    g.setColour(col::lcdDim);
    g.setFont(ui::font(8.5f, true));
    ui::fitText(g, "PEAK dB", in.withHeight(11), juce::Justification::left);
    ui::drawGlowText(g, pk > 0.00001f ? juce::String(juce::Decibels::gainToDecibels(pk), 1) : juce::String("-inf"),
                     in.withTrimmedTop(12).withHeight(20), ui::font(15.f, true), pk > 0.99f ? col::red : col::amber,
                     juce::Justification::left);
    g.setColour(col::lcdDim);
    g.setFont(ui::font(8.5f, true));
    ui::fitText(g, "BPM", in.withTrimmedTop(38).withHeight(11), juce::Justification::left);
    ui::drawGlowText(g, bpmText(ed.proc.displayedBPM()), in.withTrimmedTop(50).withHeight(20), ui::font(15.f, true),
                     col::amber, juce::Justification::left);
}

void AfricanLoopsEditor::Face::paintMasterLcd(juce::Graphics& g) {
    // écran au centre du bouton Master
    auto mb = ed.master.getBounds().toFloat();
    auto c = mb.getCentre();
    auto lcd = juce::Rectangle<float>(mb.getWidth() * 0.36f, mb.getWidth() * 0.36f).withCentre(c);
    if (!g.clipRegionIntersects(lcd.toNearestInt().expanded(2))) return;
    g.setColour(juce::Colour(0xff0b0906));
    g.fillEllipse(lcd);
    g.setColour(juce::Colours::black);
    g.drawEllipse(lcd, 2);
    const float mv = paramValue(ed.proc, ids::master);
    ui::drawGlowText(g, juce::String(juce::roundToInt(mv * 100)) + "%", lcd.withTrimmedBottom(lcd.getHeight() * 0.2f),
                     ui::font(18.f, true), col::amber);
    g.setColour(col::lcdDim);
    g.setFont(ui::font(8.f, true));
    ui::fitText(g, mv > 0.0001f ? juce::String(juce::Decibels::gainToDecibels(mv), 1) + " dB" : juce::String("-inf dB"),
               lcd.withTrimmedTop(lcd.getHeight() * 0.58f), juce::Justification::centredTop);
}
