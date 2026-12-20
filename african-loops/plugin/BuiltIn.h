#pragma once
// Bibliothèque intégrée « African Loops » : toutes les loops de JB Praise dans un seul fichier chiffré
// (AES-256-GCM), installé avec le logiciel. Elles ne sont lisibles que par le logiciel, et seulement avec
// une licence valable sur cet ordinateur : jamais écrites en clair sur le disque, décodées en mémoire.
// Chaque loop est déjà préparée et analysée (premier temps, tempo, mesure) : elle part tout de suite.

#include <AfricanLoops/AfricanLoops.h>
#include <juce_core/juce_core.h>

#include <map>
#include <memory>
#include <mutex>

class BuiltInPack {
public:
    static BuiltInPack& get();

    // La bibliothèque (styles, tempos, analyse) ; nullptr sans licence ou sans fichier installé.
    std::shared_ptr<const africanloops::Library> library();
    // Dossier « virtuel » des loops intégrées (rien n'y est écrit) : leurs chemins commencent par lui.
    juce::File root() const;
    bool contains(const juce::File& f) const;
    bool has(const juce::File& f);  // loop incluse qui existe (avec licence)
    // Décode une loop intégrée en mémoire. false (+ message) si elle n'existe pas ou sans licence.
    bool decode(const juce::File& f, africanloops::Audio& out, juce::String& err);
    juce::File packFile();

    void useFileForTests(const juce::File& f);

private:
    BuiltInPack() = default;
    bool open();
    juce::File locate() const;

    std::mutex mu;
    juce::File file, testFile;
    bool tried = false;
    juce::int64 base = 0;
    std::map<std::string, std::pair<juce::int64, juce::uint32>> table;  // chemin -> (position, taille)
    std::shared_ptr<const africanloops::Library> lib;
};
