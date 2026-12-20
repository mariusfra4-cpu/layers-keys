#pragma once
// Licence d'African Loops Pro : une clé = un ordinateur, sans Internet. Sans licence : rien ne s'affiche ni ne joue.
// L'état est commun à l'ordinateur : la version seule et le VST3 / AU partagent la même licence.

#include <juce_core/juce_core.h>

#include <atomic>
#include <mutex>

class Licence {
public:
    enum class State { Locked, Licensed };
    struct Status {
        State state = State::Locked;
    };

    static Licence& get();

    juce::String code();                     // JBA-XXXX-XXXX-XXXX-XXXX
    Status status();                         // relit l'état (fil de l'interface)
    juce::String activate(const juce::String& key);  // "" si c'est bon, sinon le message d'erreur (en français)
    bool canPlay() const { return playing.load(std::memory_order_relaxed); }  // pour le fil audio

    // --- tests seulement
    void useFolderForTests(const juce::File& dir, const juce::String& machineId);
    void forceForTests(bool licensed);

private:
    Licence();
    juce::String machineId();
    juce::Array<juce::File> dirs() const;
    bool readLicence();

    std::mutex mu;
    juce::String cachedCode, testMachine;
    juce::File testDir;
    bool licensed = false, checked = false;
    int forced = -1;
    std::atomic<bool> playing{false};
};
