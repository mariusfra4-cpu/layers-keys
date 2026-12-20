#include "Licence.h"
#include "AppFolder.h"

#include "Lang.h"

#include "../licence/KeyCrypto.h"
#include "../licence/LicenceCore.h"

#if JUCE_WINDOWS
 #include <windows.h>
#elif JUCE_MAC
 #include <CoreFoundation/CoreFoundation.h>
 #include <IOKit/IOKitLib.h>
#endif

namespace {
const char* kLicFile = "licence.dat";
}  // namespace

Licence& Licence::get() {
    static Licence l;
    return l;
}

Licence::Licence() { status(); }

// identifiant interne de l'ordinateur (même lecture que Layers Keys)
juce::String Licence::machineId() {
    if (testMachine.isNotEmpty()) return testMachine;
#if JUCE_WINDOWS
    wchar_t buf[128] = {};
    DWORD size = sizeof(buf);
    // vue 64 bits : la version 32 bits, la version 64 bits et le VST3 donnent le même code
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", L"MachineGuid",
                     RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, nullptr, buf, &size) == ERROR_SUCCESS)
        return "windows|" + juce::String(buf);
    return "windows-inconnu|" + juce::SystemStats::getComputerName();
#elif JUCE_MAC
    juce::String id;
    io_service_t svc = IOServiceGetMatchingService(0, IOServiceMatching("IOPlatformExpertDevice"));
    if (svc != 0) {
        if (auto v = (CFStringRef)IORegistryEntryCreateCFProperty(svc, CFSTR("IOPlatformUUID"), kCFAllocatorDefault, 0)) {
            char s[128] = {};
            if (CFStringGetCString(v, s, sizeof(s), kCFStringEncodingUTF8)) id = juce::String(s).trim();
            CFRelease(v);
        }
        IOObjectRelease(svc);
    }
    return id.isNotEmpty() ? "mac|" + id : juce::String("mac-inconnu");
#else
    auto id = juce::File("/etc/machine-id").loadFileAsString().trim();
    return id.isNotEmpty() ? "linux|" + id : juce::String("linux-inconnu|") + juce::SystemStats::getComputerName();
#endif
}

// dossier commun à l'ordinateur, puis dossier de l'utilisateur
juce::Array<juce::File> Licence::dirs() const {
    if (testDir != juce::File()) return {testDir.getChildFile("commun"), testDir.getChildFile("utilisateur")};
    juce::Array<juce::File> d;
#if JUCE_WINDOWS
    d.add(juce::File::getSpecialLocation(juce::File::commonApplicationDataDirectory).getChildFile("JB Praise").getChildFile("African Loops"));
#elif JUCE_MAC
    d.add(juce::File("/Library/Application Support/JB Praise/African Loops"));
#endif
    d.add(juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("African Loops").getChildFile("Licence"));
    // le vrai dossier de l'utilisateur, même quand le logiciel hôte enferme le plugin (Mac) : licence partagée
    d.addIfNotAlreadyThere(africanloops::appFolder().getChildFile("Licence"));
    return d;
}

juce::String Licence::code() {
    std::lock_guard<std::mutex> lk(mu);
    if (cachedCode.isEmpty())
        cachedCode = juce::String(licence::formatCode(licence::africanLoops(), machineId().toStdString()));
    return cachedCode;
}

bool Licence::readLicence() {
    const auto c = cachedCode.toStdString();
    for (const auto& d : dirs()) {
        auto lines = juce::StringArray::fromTokens(d.getChildFile(kLicFile).loadFileAsString(), true);
        lines.removeEmptyStrings();
        if (lines.size() >= 3 && lines[0] == "AL1" && licence::normalizeCode(licence::africanLoops(), lines[1].toStdString()) == c &&
            licence::verifyKey(licence::africanLoops(), licence::kAfricanLoopsPublicKey.data(), c, lines[2].toStdString()))
            return true;
    }
    return false;
}

juce::String Licence::activate(const juce::String& key) {
    const auto c = code();
    std::lock_guard<std::mutex> lk(mu);
    const auto k = licence::formatKey(key.toStdString());
    if (key.trim().isEmpty()) return juce::String::fromUTF8("Collez d'abord la clé de licence.");
    if (k.empty() || !licence::verifyKey(licence::africanLoops(), licence::kAfricanLoopsPublicKey.data(), c.toStdString(), k))
        return juce::String::fromUTF8("Cette clé n'est pas valable pour cet ordinateur. Vérifiez qu'elle est complète, "
                                      "ou redemandez-la avec le code affiché.");
    const auto content = "AL1\n" + c + "\n" + juce::String(k) + "\n";
    bool ok = false;
    for (const auto& d : dirs())
        if (d.createDirectory() && d.getChildFile(kLicFile).replaceWithText(content)) ok = true;
    if (!ok) return juce::String::fromUTF8("Impossible d'enregistrer la licence sur cet ordinateur (droits d'écriture refusés).");
    licensed = checked = true;
    playing = true;
    return {};
}

Licence::Status Licence::status() {
    if (cachedCode.isEmpty()) code();
    std::lock_guard<std::mutex> lk(mu);
    Status st;
    if (forced >= 0) {
        st.state = forced ? State::Licensed : State::Locked;
        playing = forced != 0;
        return st;
    }
    if (!checked || !licensed) {
        licensed = readLicence();
        checked = true;
    }
    if (licensed) {
        playing = true;
        st.state = State::Licensed;
        return st;
    }
    playing = false;  // pas de licence : rien ne joue
    return st;
}

void Licence::useFolderForTests(const juce::File& dir, const juce::String& id) {
    {
        std::lock_guard<std::mutex> lk(mu);
        testDir = dir;
        testMachine = id;
        cachedCode = {};
        licensed = checked = false;
        forced = -1;
    }
    code();
}

void Licence::forceForTests(bool on) {
    std::lock_guard<std::mutex> lk(mu);
    forced = on ? 1 : 0;
    playing = on;
}
