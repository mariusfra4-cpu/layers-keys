#pragma once
// Sortie audio du logiciel autonome (comme Layers Keys) : pilote, carte son, sorties, fréquence, tampon.
// Dans un logiciel de musique (VST3 / AU), c'est le logiciel hôte qui gère la carte son : devices() == nullptr.

#include <functional>
#include <juce_audio_devices/juce_audio_devices.h>

namespace audioout {
juce::AudioDeviceManager* devices();
void setProvider(std::function<juce::AudioDeviceManager*()> p);  // logiciel autonome (et tests)
// Gardien : si la carte son disparaît (débranchée, mise en veille…), l'audio est relancé tout seul.
void startWatchdog();
// texte d'état : « Windows Audio · Haut-parleurs · 48000 Hz · 256 échantillons (5,3 ms) »
juce::String status();
}  // namespace audioout
