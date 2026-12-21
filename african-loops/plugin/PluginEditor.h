#pragma once

#include "FxPage.h"
#include "LicencePanel.h"
#include "SetLive.h"
#include "Settings.h"
#include "LookAndFeel.h"
#include "PluginProcessor.h"

#include <juce_audio_utils/juce_audio_utils.h>

using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

juce::Colour kindColour(const juce::String& kind);

// Forme d'onde de la loop + tête de lecture. On l'attrape à la souris pour la
// déposer dans le logiciel de musique (au tempo et avec le mix entendus).
class WaveformView : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit WaveformView(AfricanLoopsProcessor& p);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override { setMouseCursor(juce::MouseCursor::DraggingHandCursor); }

private:
    AfricanLoopsProcessor& proc;
    bool dragStarted = false;
};

// Liste des styles : on peut y déposer une loop pour la ranger.
class StyleListBox : public juce::ListBox, public juce::DragAndDropTarget {
public:
    StyleListBox(const juce::String& name, juce::ListBoxModel* m) : juce::ListBox(name, m) {}
    std::function<bool(int row)> canDrop;
    std::function<void(int row, const juce::String& path)> onDrop;
    int dropRow = -1;  // style survolé pendant le glisser
    bool isInterestedInDragSource(const SourceDetails& d) override { return d.description.toString().startsWith("loop:"); }
    void itemDragMove(const SourceDetails& d) override;
    void itemDragExit(const SourceDetails&) override { dropRow = -1; repaint(); }
    void itemDropped(const SourceDetails& d) override;
};

// Case de recherche : elle ne prend le clavier que si on clique dedans ; la barre d'espace
// dans une case vide reste Play / Stop (celui d'Ableton dans le plugin).
class SearchBox : public juce::TextEditor {
public:
    SearchBox() { setWantsKeyboardFocus(false); }
    void mouseDown(const juce::MouseEvent& e) override {
        setWantsKeyboardFocus(true);
        grabKeyboardFocus();
        juce::TextEditor::mouseDown(e);
    }
    bool keyPressed(const juce::KeyPress& k) override {
        if (k == juce::KeyPress::spaceKey && getText().isEmpty()) {
            release();
            return false;  // remonte : Play / Stop
        }
        if (k == juce::KeyPress::returnKey) {
            release();
            return true;
        }
        return juce::TextEditor::keyPressed(k);
    }
    void focusLost(FocusChangeType t) override {
        juce::TextEditor::focusLost(t);
        setWantsKeyboardFocus(false);
    }
    void release() {
        setWantsKeyboardFocus(false);
        giveAwayKeyboardFocus();
    }
};

// Navigateur : dossier de loops, styles, recherche, liste des loops.
class BrowserPanel : public juce::Component, private juce::ListBoxModel {
public:
    explicit BrowserPanel(AfricanLoopsProcessor& p);
    ~BrowserPanel() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void refreshLibrary();
    void refreshTitle() { repaint(titleArea); }
    // pendant une analyse : seulement le titre et la ligne de progression (pas toute la liste)
    void repaintBusy(bool overlay) {
        repaint(titleArea);
        if (overlay) repaint(loopList.getBounds());
        else repaint(wave.getBounds().translated(0, -14).withHeight(12));
    }
    void chooseFolder();
    void chooseFile();
    void step(int delta);  // loop précédente / suivante (live)
    void newStyle();
    void importInto(const juce::String& style);
    void chooseImport();
    static juce::String favoritesLabel();

private:
    // liste des styles (catégories)
    struct CategoryModel : juce::ListBoxModel {
        BrowserPanel& owner;
        explicit CategoryModel(BrowserPanel& o) : owner(o) {}
        int getNumRows() override { return owner.categories.size(); }
        void paintListBoxItem(int row, juce::Graphics&, int w, int h, bool selected) override;
        void selectedRowsChanged(int) override { owner.rebuildLoops(); }
        void listBoxItemClicked(int row, const juce::MouseEvent& e) override;
    };
    // ListBoxModel : liste des loops
    int getNumRows() override { return (int)rows.size(); }
    void paintListBoxItem(int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    void returnKeyPressed(int row) override { loadRow(row); }
    juce::String getTooltipForRow(int row) override;
    void selectedRowsChanged(int row) override;
    juce::var getDragSourceDescription(const juce::SparseSet<int>& rows) override;
    bool isRealStyle(int row) const;  // un style du dossier du client (on peut y ranger, renommer…)

    void rebuildLoops(bool scrollToCurrent = true);
    void loadRow(int row);
    juce::String selectedCategory() const;
    juce::File fileOfRow(int row) const;
    void toggleCurrentFavorite();
public:
    void updateFavButton();
    // pour la vidéo de présentation : affiche un style de la bibliothèque intégrée
    void showPackStyle(const juce::String& name) {
        for (int i = 0; i < categories.size(); ++i)
            if (categories[i] == name && i < (int)catKind.size() && catKind[(size_t)i] == kPack) { catList.selectRow(i); return; }
    }
private:
    // lignes de la liste des styles : favoris, toutes, puis les loops incluses et celles du client
    enum Kind { kFav, kAll, kHeadPack, kPack, kHeadUser, kUser, kChooseFolder };

    AfricanLoopsProcessor& proc;
    std::shared_ptr<const africanloops::Library> lib, packLib;
    juce::StringArray categories;
    std::vector<int> categoryCounts, catKind;
    std::vector<const africanloops::Entry*> rows;
    std::vector<char> rowPack;  // la loop vient de la bibliothèque intégrée
    CategoryModel catModel{*this};
    StyleListBox catList{"styles", &catModel};
    juce::ListBox loopList{"loops", this};
    SearchBox search;
    ui::HwButton folderButton{"DOSSIER", ui::HwButton::Style::Plain}, fileButton{"+ FICHIER", ui::HwButton::Style::Plain},
        styleButton{"+ STYLE", ui::HwButton::Style::Plain}, favButton{"FAVORI", ui::HwButton::Style::Plain};
    WaveformView wave;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> titleArea;
    bool keyboardLoad = false;

    friend class AfricanLoopsEditor;
    friend struct BrowserProbe;  // tests : mesure du défilement
};

// Affichage du tempo : glisser vers le haut / le bas, double-clic pour taper.
class BpmDisplay : public juce::Slider {
public:
    explicit BpmDisplay(AfricanLoopsProcessor& p);
    void paint(juce::Graphics&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void leavePreset();

private:
    AfricanLoopsProcessor& proc;
};

// Une tranche du mixer.
// Une tranche = une loop. On y glisse une loop de la bibliothèque ; toutes les tranches jouent ensemble.
class ChannelStrip : public juce::Component, public juce::SettableTooltipClient, public juce::DragAndDropTarget {
public:
    ChannelStrip(AfricanLoopsProcessor& p, int index);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override { dragStarted = false; }
    void setName(const juce::String& n) { if (n != name) { name = n; repaint(); } }
    void setChosen(bool on) { if (on != chosen) { chosen = on; repaint(); } }
    void updateMeter();
    bool isInterestedInDragSource(const SourceDetails& d) override { return d.description.toString().startsWith("loop:"); }
    void itemDragEnter(const SourceDetails&) override { dropHover = true; repaint(); }
    void itemDragExit(const SourceDetails&) override { dropHover = false; repaint(); }
    void itemDropped(const SourceDetails& d) override;
    std::function<void(int track, const juce::String& path)> onLoopDropped;  // chemin dans la bibliothèque

private:
    AfricanLoopsProcessor& proc;
    int idx;
    juce::String name;
    juce::Slider pan, fader;
    ui::HwButton mute{"M", ui::HwButton::Style::Mute}, solo{"S", ui::HwButton::Style::Solo};
    std::unique_ptr<SliderAtt> panAtt, faderAtt;
    std::unique_ptr<ButtonAtt> muteAtt, soloAtt;
    float level = 0;
    bool dragStarted = false, chosen = false, dropHover = false;
    juce::Rectangle<int> handle;
};

// Time feel : la mesure (4/4, 3/4, 6/8) et la vitesse (normale, ×2, ÷2).
class SignatureTable : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit SignatureTable(AfricanLoopsProcessor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;

private:
    AfricanLoopsProcessor& proc;
};

class AfricanLoopsEditor : public juce::AudioProcessorEditor,
                           public juce::DragAndDropContainer,
                           public juce::FileDragAndDropTarget,
                           private juce::Timer {
    friend struct BrowserProbe;  // tests
public:
    explicit AfricanLoopsEditor(AfricanLoopsProcessor&);
    ~AfricanLoopsEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int, int) override;

    static constexpr int kW = 1200, kH = 740;

private:
    // Toute la façade, dessinée à taille fixe puis mise à l'échelle.
    struct Face : juce::Component {
        AfricanLoopsEditor& ed;
        explicit Face(AfricanLoopsEditor& e) : ed(e) {}
        void paint(juce::Graphics&) override;
        void paintStatic(juce::Graphics&);
        void paintMeters(juce::Graphics&, juce::Rectangle<float> mr);
        void paintMasterLcd(juce::Graphics&);
        void paintOverChildren(juce::Graphics&) override;
        juce::Image background;
        float backgroundScale = 0;
    };
    void timerCallback() override;
    void layout();
    void syncChannelNames();

    AfricanLoopsProcessor& proc;
    ui::LookAndFeel lnf;
    Face face{*this};
    // bulles d'aide traduites dans la langue choisie
    struct Tooltips : juce::TooltipWindow {
        using juce::TooltipWindow::TooltipWindow;
        juce::String getTipFor(juce::Component& c) override;
    } tooltips{this, 600};
    juce::Image noise;

    BrowserPanel browser;
    BpmDisplay bpm;
    ui::HwButton presetBpm{"ORIGINAL", ui::HwButton::Style::Amber}, hostSync{"HOST", ui::HwButton::Style::Plain},
        linkButton{"LINK", ui::HwButton::Style::Plain};
    juce::Slider lp, hp, warmth;
    ui::HwButton masterFx{"MIX BUS"}, sendFx{"REVERB"}, modFx{"MOTION"}, fade{"FADES"};
    juce::Slider master, metroVol;
    ui::HwButton metronome{"ON", ui::HwButton::Style::Amber}, masterMute{"M", ui::HwButton::Style::Mute},
        mono{"MONO", ui::HwButton::Style::Plain};
    SignatureTable signature;
    ui::HwButton stop{"STOP", ui::HwButton::Style::Plain}, play{"", ui::HwButton::Style::Play};
    // ● REC : clic = enregistrer / arrêter ; glisser le bouton = déposer le dernier enregistrement dans Ableton
    struct RecButton : ui::HwButton {
        AfricanLoopsProcessor& proc;
        bool dragged = false;
        explicit RecButton(AfricanLoopsProcessor& p) : ui::HwButton(juce::String::fromUTF8("● REC"), ui::HwButton::Style::Mute), proc(p) {}
        void mouseDown(const juce::MouseEvent& e) override {
            dragged = false;
            ui::HwButton::mouseDown(e);
        }
        void mouseDrag(const juce::MouseEvent& e) override {
            if (dragged || e.getDistanceFromDragStart() < 8 || proc.isRecording()) return;
            const auto f = proc.lastRecording();
            if (!f.existsAsFile()) return;
            dragged = true;
            juce::DragAndDropContainer::performExternalDragDropOfFiles({f.getFullPathName()}, false, this);
        }
        void mouseUp(const juce::MouseEvent& e) override {
            if (dragged) { dragged = false; setState(buttonNormal); return; }
            ui::HwButton::mouseUp(e);
        }
    } rec{proc};
    ui::HwButton setupSave{"ENREGISTRER SETUP", ui::HwButton::Style::Plain},
        setupList{juce::String::fromUTF8("MES SETUPS  ▾"), ui::HwButton::Style::Plain};
    // ⚙ : paramètres (langue)
    struct GearButton : ui::HwButton {
        GearButton() : ui::HwButton("", ui::HwButton::Style::Plain) {}
        void paintButton(juce::Graphics&, bool over, bool down) override;
    } settings;
    void settingsMenu();
    void languageChanged();
    int shownLang = -1;
    FxPage fxPage{proc};
    // licence : écran d'activation (seul affiché tant qu'il n'y a pas de licence)
    LicencePanel licencePanel;
    SetLivePage setLive{proc};
    SettingsPage settingsPage{proc};
    LoopEditorPage loopEditor{proc};
    void showPage(juce::Component* page);  // PARAMÈTRES ou MODIFIER UNE LOOP par-dessus la façade (nullptr : fermer)
    ui::HwButton setLiveButton{"SET LIVE", ui::HwButton::Style::Amber};
    void showSetLive(bool on);
    ui::HwButton activateBtn{"ACTIVER", ui::HwButton::Style::Amber};
    bool licenceOpenedByUser = false;
    int licenceTicks = 0;
    void updateLicence();
    void openFx(FxPage::Tab t);
    void closeFx();
    void saveSetupDialog();
    void setupsMenu();
    std::vector<std::unique_ptr<ChannelStrip>> strips;
    std::vector<std::unique_ptr<SliderAtt>> sliderAtts;
    std::vector<std::unique_ptr<ButtonAtt>> buttonAtts;

    int lastLibs = -1, lastLoads = -1;
    int busyTicks = 0;
    bool wasBusy = false, wasPlaying = false, wasSynced = false, metersIdle = false;
    int shownPeers = -1;
    double shownBpm = -1;
    float shownSignature = -1, shownMaster = -1;
    float peakHoldL = 0, peakHoldR = 0;
    int holdCount = 0;
    juce::ComponentBoundsConstrainer constrainer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AfricanLoopsEditor)
};
