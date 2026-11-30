#pragma once
// SET LIVE : une grille de loops rangées par rangées (Entrée, Louange, Adoration…).
// Un clic sur une case : la loop part à la mesure suivante, calée sur le tempo (Ableton, Link).
// Les sets sont enregistrés tout seuls, dans un dossier commun à la version seule et au plugin.

#include "LookAndFeel.h"
#include "PluginProcessor.h"

struct LiveSet {
    static constexpr int kPads = 8;  // cases par rangée
    struct Row {
        juce::String name;
        std::array<juce::String, kPads> pads;  // chemins complets des loops ("" = case vide)
    };
    juce::String name;
    std::vector<Row> rows;

    static juce::File folder();  // …/African Loops/Sets (commun à la version seule et au plugin)
    static juce::StringArray list();
    static LiveSet load(const juce::String& name);
    static juce::String lastUsed();
    bool save() const;  // et le note comme dernier set utilisé
    juce::File file() const { return folder().getChildFile(juce::File::createLegalFileName(name) + ".alset"); }
    static LiveSet starter(const juce::String& name);  // set neuf : quelques rangées vides
};

class SetLivePage : public juce::Component,
                    public juce::DragAndDropTarget,
                    public juce::FileDragAndDropTarget,
                    private juce::Timer {
public:
    explicit SetLivePage(AfricanLoopsProcessor& p);
    ~SetLivePage() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    std::function<void()> onClose;
    std::function<void(bool)> onFillMode;  // REMPLIR : la page descend, la bibliothèque reste visible pour glisser
    bool isFillMode() const { return fillMode; }
    void setFillMode(bool on);

    // glisser une loop de la bibliothèque (ou un fichier WAV / MP3) sur une case
    bool isInterestedInDragSource(const SourceDetails& d) override { return d.description.toString().startsWith("loop:"); }
    void itemDragMove(const SourceDetails& d) override;
    void itemDragExit(const SourceDetails&) override;
    void itemDropped(const SourceDetails& d) override;
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragMove(const juce::StringArray&, int x, int y) override;
    void fileDragExit(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    // pour les tests
    LiveSet& set() { return current; }
    void launch(int row, int pad);
    void openSet(const juce::String& name);
    void addFavoritesRow();

private:
    struct Cell {
        int row = -1, pad = -1;  // pad = -1 : nom de la rangée
    };
    Cell cellAt(juce::Point<int> p) const;
    juce::Rectangle<int> gridArea() const;
    int topOfGrid() const { return fillMode ? 52 : 112; }
    bool fillMode = false;
    juce::Rectangle<int> padBounds(int row, int pad) const;
    juce::Rectangle<int> rowHeaderBounds(int row) const;
    // rangées hautes quand il y en a peu (lisible de loin sur scène), 76 px au minimum
    int rowHeight() const {
        const int n = std::max(1, (int)current.rows.size());
        return juce::jlimit(76, 120, (getHeight() - topOfGrid() - 26) / n);
    }
    void timerCallback() override;
    void paintGrid(juce::Graphics&);
    void changed();  // enregistrement automatique
    void setsMenu();
    void padMenu(int row, int pad);
    void rowMenu(int row);
    void stopAll();
    juce::String padTitle(const juce::String& path) const;
    double padBpm(const juce::String& path) const;
    juce::String padStyle(const juce::String& path) const;

    AfricanLoopsProcessor& proc;
    LiveSet current;
    int scroll = 0;
    Cell hover, dropTarget;
    juce::String queued;  // loop cliquée qui attend la mesure suivante
    bool blink = false;
    int ticks = 0;
    ui::HwButton setsButton{juce::String::fromUTF8("MES SETS  ▾"), ui::HwButton::Style::Plain},
        addRow{juce::String::fromUTF8("+ RANGÉE"), ui::HwButton::Style::Plain},
        favorites{juce::String::fromUTF8("★ MES FAVORIS"), ui::HwButton::Style::Plain},
        stopButton{juce::String::fromUTF8("FIN EN FONDU"), ui::HwButton::Style::Plain},
        playButton{"", ui::HwButton::Style::Play},
        close{juce::String::fromUTF8("✕  RETOUR"), ui::HwButton::Style::Plain},
        fill{juce::String::fromUTF8("✎ REMPLIR"), ui::HwButton::Style::Amber};
};
