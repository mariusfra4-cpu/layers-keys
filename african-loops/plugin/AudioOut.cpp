#include "AudioOut.h"

#include "Lang.h"

namespace audioout {
namespace {
std::function<juce::AudioDeviceManager*()>& provider() {
    static std::function<juce::AudioDeviceManager*()> p;
    return p;
}

class Watchdog : private juce::Timer {
public:
    void start() {
        if (!isTimerRunning()) startTimer(1500);
    }

private:
    int missing = 0;
    void timerCallback() override {
        auto* dm = devices();
        if (dm == nullptr) return;
        if (dm->getCurrentAudioDevice() != nullptr) {
            missing = 0;
            return;
        }
        // deux contrôles de suite sans carte son : on relance la dernière, sinon celle par défaut
        if (++missing < 2) return;
        missing = 0;
        dm->restartLastAudioDevice();
        if (dm->getCurrentAudioDevice() == nullptr) dm->initialiseWithDefaultDevices(0, 2);
    }
};
}  // namespace

juce::AudioDeviceManager* devices() { return provider() ? provider()() : nullptr; }
void setProvider(std::function<juce::AudioDeviceManager*()> p) { provider() = std::move(p); }

void startWatchdog() {
    static Watchdog w;
    w.start();
}

juce::String status() {
    auto* dm = devices();
    if (dm == nullptr) return {};
    auto* d = dm->getCurrentAudioDevice();
    if (d == nullptr) return TR("Aucune carte son ouverte : choisissez une carte son ci-dessus.");
    const double sr = d->getCurrentSampleRate();
    const int bs = d->getCurrentBufferSizeSamples();
    const double ms = sr > 0 ? bs * 1000.0 / sr : 0;
    return d->getTypeName() + "  ·  " + d->getName() + "  ·  " + juce::String((int)sr) + " Hz  ·  " + juce::String(bs) + " " +
           TR("échantillons") + " (" + juce::String(ms, 1) + " ms)";
}
}  // namespace audioout
