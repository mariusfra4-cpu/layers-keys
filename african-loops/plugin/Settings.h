#pragma once
// PARAMÈTRES (fenêtre sobre, rubriques à gauche) et MODIFIER UNE LOOP (caler une loop sur le temps).
// Même habillage que le reste du logiciel : façade sombre, écrans LCD, boutons ambrés.

#include "FxPage.h"
#include "LookAndFeel.h"
#include "PluginProcessor.h"

// Choix « segmentés » (4/4 | 3/4 | 6/8…), sans réglage du plugin derrière.
class Seg : public juce::Component {
public:
    explicit Seg(juce::StringArray l) : labels(std::move(l)) {}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void setSelected(int i) { sel = i; repaint(); }
    int selected() const { return sel; }
    std::function<void(int)> onChange;

private:
    juce::StringArray labels;
    int sel = 0;
};

// Éditeur : forme d'onde, grille des temps, repères DÉBUT / FIN, calage automatique, écoute, enregistrement.
class LoopEditorPage : public juce::Component, private juce::ListBoxModel, private juce::Timer {
public:
    explicit LoopEditorPage(AfricanLoopsProcessor& p);
    ~LoopEditorPage() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void visibilityChanged() override;
    std::function<void()> onClose;

    // Ouvre une loop : lecture et calage dans un fil à part (la fenêtre ne se fige jamais).
    // Une nouvelle demande remplace la précédente (on peut cliquer d'une loop à l'autre sans attendre).
    bool open(const juce::File& f);
    void autoAlign();  // recalage automatique de la loop ouverte (aussi dans un fil à part)
    bool save(bool asCopy, juce::File* written = nullptr);
    bool busy() const { return working > 0; }
    juce::File current() const { return file; }
    juce::String statusText() const { return status; }
    double startSeconds() const { return startSec; }
    double tempo() const { return bpm; }
    int lengthBars() const { return bars; }
    double gridScore() const { return onGrid; }

    static juce::File originalsFolder();

private:
    // liste des loops
    int getNumRows() override { return rows.size(); }
    void paintListBoxItem(int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    void rebuildList();
    void timerCallback() override;

    juce::Rectangle<int> waveArea() const;
    double xToSec(float x) const;
    float secToX(double s) const;
    double beatsPerBar() const { return sig == 0 ? 4.0 : 3.0; }
    double barSeconds() const { return bpm > 0 ? beatsPerBar() * 60.0 / bpm : 2.0; }
    double endSec() const { return startSec + bars * barSeconds(); }
    void refreshPeaks();
    void changed();
    void applyFit(const africanloops::GridFit& g, bool remember);
    africanloops::Audio selection() const;
    void preview(bool after);
    void nudge(double ms);
    double snapToHit(double s) const;

    AfricanLoopsProcessor& proc;
    struct Row {
        juce::File file;
        juce::String name, style;
        double bpm = 0;
        bool check = false;  // pas sur le temps (à vérifier)
    };
    juce::Array<Row> rows;
    juce::ListBox list{"loops", this};
    juce::TextEditor search;
    juce::File file;
    africanloops::Audio raw;
    std::vector<double> hits;  // attaques du son (secondes)
    double bpm = 120, startSec = 0, viewFrom = 0, viewTo = 1, origBpm = 120, origStart = 0, onGrid = 0, countInSec = 0;
    int gen = 0, working = 0;          // demande en cours (la plus récente gagne) ; tâches en cours
    juce::File pending;                // loop en cours d'ouverture
    juce::File followed;               // dernière loop jouée vue par l'éditeur
    juce::Array<juce::File> selfPlayed;  // loops que l'éditeur a lui-même mises en lecture (pas encore vues)
    void followPlaying(bool force);    // ouvre la loop qui joue (et la montre dans la liste)
    void showRow(const juce::File& f);
    const void* shownLib = nullptr;    // bibliothèque affichée dans la liste (elle change après une analyse)
    juce::ThreadPool pool{1};
    int bars = 4, sig = 0, origBars = 4;
    std::vector<float> peaks;  // max par colonne de pixels
    enum class Drag { None, Start, End, View } drag = Drag::None;
    double dragFrom = 0, tapLast = 0;
    std::vector<double> taps;
    juce::String status;
    bool statusOk = true;

    ui::HwButton close{juce::String::fromUTF8("✕  FERMER"), ui::HwButton::Style::Plain},
        undo{juce::String::fromUTF8("↶  ANNULER"), ui::HwButton::Style::Plain},
        half{juce::String::fromUTF8("÷2"), ui::HwButton::Style::Plain}, dbl{juce::String::fromUTF8("×2"), ui::HwButton::Style::Plain},
        tap{"TAP", ui::HwButton::Style::Plain}, bpmDown{"-", ui::HwButton::Style::Plain}, bpmUp{"+", ui::HwButton::Style::Plain},
        autoBtn{juce::String::fromUTF8("CALER SUR LE TEMPS"), ui::HwButton::Style::Amber},
        n10b{juce::String::fromUTF8("◀◀ 10"), ui::HwButton::Style::Plain}, n1b{juce::String::fromUTF8("◀ 1"), ui::HwButton::Style::Plain},
        n1f{juce::String::fromUTF8("1 ▶"), ui::HwButton::Style::Plain}, n10f{juce::String::fromUTF8("10 ▶▶"), ui::HwButton::Style::Plain},
        listen{juce::String::fromUTF8("▶  ÉCOUTER"), ui::HwButton::Style::Amber},
        before{"AVANT", ui::HwButton::Style::Plain}, metro{"METRO", ui::HwButton::Style::Amber},
        trimCount{juce::String::fromUTF8("COUPER LE DÉCOMPTE"), ui::HwButton::Style::Amber},
        antiClick{"ANTI-CLIC", ui::HwButton::Style::Amber},
        saveCopy{juce::String::fromUTF8("ENREGISTRER UNE COPIE"), ui::HwButton::Style::Plain},
        saveBtn{juce::String::fromUTF8("✓  ENREGISTRER DANS LA LOOP"), ui::HwButton::Style::Amber},
        zoomIn{"+", ui::HwButton::Style::Plain}, zoomOut{"-", ui::HwButton::Style::Plain}, zoomAll{"TOUT", ui::HwButton::Style::Plain};
    Seg sigSeg{{"4/4", "3/4", "6/8"}}, lenSeg{{"1", "2", "4", "8"}};
};

// Bouton qui affiche le choix en cours et ouvre une liste (carte son, fréquence…).
class PickButton : public ui::HwButton {
public:
    PickButton() : ui::HwButton({}, ui::HwButton::Style::Plain) { onClick = [this] { if (onPick) onPick(); }; }
    std::function<void()> onPick;
};

// La fenêtre PARAMÈTRES.
class SettingsPage : public juce::Component, private juce::Timer {
public:
    explicit SettingsPage(AfricanLoopsProcessor& p);
    void paint(juce::Graphics&) override;
    void resized() override;
    void showSection(int s);
    std::function<void()> onClose, onEditLoops, onLicence, onChooseFolder, onLanguage;
    void refresh();

private:
    struct Line {
        juce::String title, help;
        juce::Component* control;
        int section;
    };
    void add(int section, const juce::String& title, const juce::String& help, juce::Component* c);
    void buildAudio();
    void refreshAudio();
    void timerCallback() override { refreshAudio(); }
    AfricanLoopsProcessor& proc;
    PickButton *pDriver = nullptr, *pDevice = nullptr, *pOutputs = nullptr, *pRate = nullptr, *pBuffer = nullptr;
    ui::HwButton* pPanel = nullptr;
    juce::String audioStatus;
    int section = 1;
    juce::OwnedArray<ui::HwButton> tabs;
    juce::OwnedArray<juce::Component> owned;
    std::vector<Line> lines;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> atts;
    ui::HwButton close{juce::String::fromUTF8("✕  FERMER"), ui::HwButton::Style::Plain};
    Seg* langSeg = nullptr;
    Seg* sizeSeg = nullptr;
    ui::HwButton* countIn = nullptr;
};
