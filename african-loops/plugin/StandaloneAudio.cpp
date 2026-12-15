// Branche la sortie audio du logiciel autonome (fenêtre JUCE) sur la page PARAMÈTRES › SORTIE AUDIO.
// Compilé seulement dans le vrai logiciel (pas dans les tests).
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#if JucePlugin_Build_Standalone
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#include "AudioOut.h"

namespace {
struct Hook {
    Hook() {
        audioout::setProvider([]() -> juce::AudioDeviceManager* {
            if (auto* h = juce::StandalonePluginHolder::getInstance()) return &h->deviceManager;
            return nullptr;
        });
    }
} hook;
}  // namespace
#endif
