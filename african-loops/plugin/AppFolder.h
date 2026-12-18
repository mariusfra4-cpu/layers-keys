// Dossier partagé d'African Loops (sessions, setups, sets, réglages) : le MÊME pour le logiciel seul et pour le
// plugin dans n'importe quel logiciel hôte. Sur Mac, un hôte peut enfermer les plugins dans un « bac à sable »
// (un faux dossier personnel) : on prend toujours le vrai dossier de l'utilisateur.
#pragma once

#include <juce_core/juce_core.h>

#if JUCE_MAC
#include <pwd.h>
#include <unistd.h>
#endif

namespace africanloops {

inline juce::File appFolder() {
#if JUCE_MAC
    if (const passwd* pw = getpwuid(getuid()); pw != nullptr && pw->pw_dir != nullptr) {
        const juce::File home(juce::String::fromUTF8(pw->pw_dir));
        if (home.isDirectory()) return home.getChildFile("Library").getChildFile("African Loops");
    }
#endif
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("African Loops");
}

}  // namespace africanloops
