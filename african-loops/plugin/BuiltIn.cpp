#include "BuiltIn.h"

#include <cstring>

#include "AppFolder.h"
#include "Licence.h"
#if __has_include("PackKey.h")
#include "PackKey.h"
#else  // copie sans la clé (dépôt public) : la bibliothèque intégrée ne s'ouvre pas
#include <array>
#include <cstdint>
namespace packkey {
inline std::array<uint8_t, 32> key() { return {}; }
}  // namespace packkey
#endif

#include "../licence/KeyCrypto.h"

#include <juce_audio_formats/juce_audio_formats.h>

using namespace africanloops;

namespace {
const char* kPackName = "AfricanLoops.alpack";

juce::uint32 rd32(const uint8_t* p) { return (juce::uint32)p[0] | ((juce::uint32)p[1] << 8) | ((juce::uint32)p[2] << 16) | ((juce::uint32)p[3] << 24); }
}  // namespace

BuiltInPack& BuiltInPack::get() {
    static BuiltInPack p;
    return p;
}

// même chemin sur tous les ordinateurs (un projet ouvert ailleurs retrouve ses loops incluses)
juce::File BuiltInPack::root() const {
    return juce::File::getSpecialLocation(juce::File::commonApplicationDataDirectory).getChildFile("JB Praise/African Loops/Inclus");
}

bool BuiltInPack::has(const juce::File& f) {
    if (!contains(f) || !Licence::get().canPlay()) return false;
    std::lock_guard<std::mutex> lk(mu);
    return open() && table.count(f.getRelativePathFrom(root()).replaceCharacter('\\', '/').toStdString()) > 0;
}

bool BuiltInPack::contains(const juce::File& f) const { return f.isAChildOf(root()); }

void BuiltInPack::useFileForTests(const juce::File& f) {
    std::lock_guard<std::mutex> lk(mu);
    testFile = f;
    tried = false;
    lib.reset();
    table.clear();
}

juce::File BuiltInPack::locate() const {
    if (testFile != juce::File()) return testFile;
    juce::Array<juce::File> c;
#if JUCE_WINDOWS
    c.add(juce::File::getSpecialLocation(juce::File::commonApplicationDataDirectory).getChildFile("JB Praise/African Loops").getChildFile(kPackName));
#elif JUCE_MAC
    c.add(juce::File("/Library/Application Support/JB Praise/African Loops").getChildFile(kPackName));
#endif
    const auto exe = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    c.add(exe.getSiblingFile(kPackName));
    c.add(exe.getParentDirectory().getSiblingFile("Resources").getChildFile(kPackName));  // paquet Mac
    c.add(appFolder().getChildFile(kPackName));
    for (const auto& f : c)
        if (f.existsAsFile()) return f;
    return {};
}

juce::File BuiltInPack::packFile() {
    std::lock_guard<std::mutex> lk(mu);
    return file != juce::File() ? file : locate();
}

bool BuiltInPack::open() {  // sous « mu »
    if (lib) return true;
    if (tried) return false;
    tried = true;
    file = locate();
    if (file == juce::File()) return false;
    juce::FileInputStream in(file);
    if (!in.openedOk()) return false;
    uint8_t pre[12];
    if (in.read(pre, 12) != 12 || std::memcmp(pre, "ALPACK01", 8) != 0) return false;
    const juce::uint32 headLen = rd32(pre + 8);
    if (headLen < 12 + 16 || headLen > 64u * 1024 * 1024) return false;
    std::vector<uint8_t> head(headLen);
    if (in.read(head.data(), (int)headLen) != (int)headLen) return false;
    keycrypto::Bytes plain;
    auto key = packkey::key();
    const bool ok = keycrypto::aes256GcmDecrypt(key.data(), head.data(), 12, head.data() + 12, headLen - 12, plain);
    keycrypto::wipe(key.data(), key.size());
    if (!ok || plain.size() < 8) return false;
    base = 12 + (juce::int64)headLen;
    size_t p = 0;
    auto need = [&](size_t n) { return p + n <= plain.size(); };
    const juce::uint32 n = rd32(plain.data());
    p = 4;
    for (juce::uint32 i = 0; i < n; ++i) {
        if (!need(2)) return false;
        const size_t len = plain[p] | ((size_t)plain[p + 1] << 8);
        p += 2;
        if (!need(len + 12)) return false;
        std::string path((const char*)plain.data() + p, len);
        p += len;
        juce::int64 off = 0;
        for (int k = 0; k < 8; ++k) off |= (juce::int64)plain[p + (size_t)k] << (8 * k);
        p += 8;
        table[path] = {off, rd32(plain.data() + p)};
        p += 4;
    }
    if (!need(4)) return false;
    const juce::uint32 jl = rd32(plain.data() + p);
    p += 4;
    if (!need(jl)) return false;
    auto l = std::make_shared<Library>();
    if (!Library::fromJson(std::string((const char*)plain.data() + p, jl), root().getFullPathName().toStdString(), *l)) return false;
    keycrypto::wipe(plain.data(), plain.size());
    for (auto& e : l->entries) e.size = 1;  // toujours à jour : rien à analyser
    lib = std::move(l);
    return true;
}

std::shared_ptr<const Library> BuiltInPack::library() {
    if (!Licence::get().canPlay()) return nullptr;  // sans licence : rien
    std::lock_guard<std::mutex> lk(mu);
    open();
    return lib;
}

bool BuiltInPack::decode(const juce::File& f, Audio& out, juce::String& err) {
    if (!Licence::get().canPlay()) { err = juce::String::fromUTF8("licence nécessaire"); return false; }
    std::vector<uint8_t> blob;
    juce::File pf;
    {
        std::lock_guard<std::mutex> lk(mu);
        if (!open()) { err = juce::String::fromUTF8("bibliothèque intégrée introuvable"); return false; }
        const auto rel = f.getRelativePathFrom(root()).replaceCharacter('\\', '/');
        auto it = table.find(rel.toStdString());
        if (it == table.end()) { err = juce::String::fromUTF8("fichier introuvable"); return false; }
        juce::FileInputStream in(file);
        if (!in.openedOk() || !in.setPosition(base + it->second.first)) { err = juce::String::fromUTF8("impossible d'ouvrir le fichier"); return false; }
        blob.resize(it->second.second);
        if (in.read(blob.data(), (int)blob.size()) != (int)blob.size() || blob.size() < 12 + 16) { err = juce::String::fromUTF8("lecture impossible"); return false; }
    }
    keycrypto::Bytes ogg;
    auto key = packkey::key();
    const bool ok = keycrypto::aes256GcmDecrypt(key.data(), blob.data(), 12, blob.data() + 12, blob.size() - 12, ogg);
    keycrypto::wipe(key.data(), key.size());
    if (!ok) { err = juce::String::fromUTF8("fichier abîmé"); return false; }
    // son sans perte (FLAC, qualité d'origine) ; les anciens paquets en Ogg restent lisibles
    const bool flac = ogg.size() > 4 && std::memcmp(ogg.data(), "fLaC", 4) == 0;
    juce::FlacAudioFormat flacFmt;
    juce::OggVorbisAudioFormat oggFmt;
    juce::AudioFormat& fmt = flac ? (juce::AudioFormat&)flacFmt : (juce::AudioFormat&)oggFmt;
    std::unique_ptr<juce::AudioFormatReader> reader(fmt.createReaderFor(new juce::MemoryInputStream(ogg.data(), ogg.size(), false), true));
    if (!reader || reader->lengthInSamples <= 0) { err = juce::String::fromUTF8("lecture impossible"); return false; }
    const int n = (int)std::min(reader->lengthInSamples, (juce::int64)(reader->sampleRate * kMaxSeconds));
    juce::AudioBuffer<float> buf((int)std::max(1u, std::min(2u, reader->numChannels)), n);
    if (!reader->read(&buf, 0, n, 0, true, true)) { err = juce::String::fromUTF8("lecture impossible"); return false; }
    const int rate = (int)std::lround(reader->sampleRate);
    reader.reset();
    keycrypto::wipe(ogg.data(), ogg.size());
    out = Audio{};
    out.rate = rate;
    out.L.assign(buf.getReadPointer(0), buf.getReadPointer(0) + n);
    const float* r = buf.getReadPointer(buf.getNumChannels() > 1 ? 1 : 0);
    out.R.assign(r, r + n);
    return true;
}
