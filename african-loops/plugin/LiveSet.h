#pragma once
// Un set live : des rangées de loops (chemins complets), enregistré dans un dossier commun
// à la version seule et au plugin.
#include <juce_core/juce_core.h>

#include <array>
#include <vector>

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
