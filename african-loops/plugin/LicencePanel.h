#pragma once

#include "Licence.h"
#include "LookAndFeel.h"

// Écran « Autoriser le logiciel » : tant qu'il n'y a pas de licence, c'est la seule chose affichée
// (la façade est entièrement cachée et rien ne joue).
class LicencePanel : public juce::Component {
public:
    LicencePanel();
    void paint(juce::Graphics&) override;
    void resized() override;
    void refresh(const Licence::Status& st);  // textes selon l'état
    std::function<void()> onDone;             // licence activée

private:
    juce::Rectangle<int> box() const;
    juce::TextEditor key;
    ui::HwButton copy{"COPIER", ui::HwButton::Style::Plain}, paste{"COLLER", ui::HwButton::Style::Plain},
        activate{"ACTIVER", ui::HwButton::Style::Amber};
    juce::String message;
    bool messageOk = false;
};
