// africanloops-pack : prépare les loops intégrées au logiciel (outil de fabrication, jamais livré).
//
//   africanloops-pack prep <entree.wav> <nom> <mp3 0|1> <sortie.wav> <sortie.json>
//       la loop telle que le logiciel la jouerait (décompte coupé, calée sur le premier temps) ;
//       une longue piste (au-delà de 75 s) est coupée sur un nombre entier de mesures, au meilleur
//       endroit pour boucler sans saut, avec un fondu enchaîné de quelques millisecondes à la jonction
//   africanloops-pack index <liste.tsv> <sortie.json>
//       liste : wav décodé <TAB> chemin dans la bibliothèque <TAB> style <TAB> nom ; écrit l'index
//       (analyse complète de ce que le logiciel lira vraiment)
#include "AfricanLoops/AfricanLoops.h"
#include "KeyCrypto.h"
#include "../plugin/PackKey.h"

#include <random>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

using namespace africanloops;

namespace {

bool readFile(const std::string& p, std::vector<uint8_t>& b) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    b.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

bool load(const std::string& p, Audio& a) {
    std::vector<uint8_t> b;
    std::string err;
    if (!readFile(p, b) || !parseWAV(b, a, err)) {
        std::fprintf(stderr, "%s : %s\n", p.c_str(), err.c_str());
        return false;
    }
    return a.frames() > 0;
}

// enveloppe d'énergie (pas de 2 ms), mono
std::vector<float> envelope(const Audio& a, int hop) {
    const int n = a.frames() / hop;
    std::vector<float> e((size_t)std::max(0, n));
    for (int i = 0; i < n; ++i) {
        double s = 0;
        for (int k = 0; k < hop; ++k) {
            const auto j = (size_t)(i * hop + k);
            const double m = 0.5 * (a.L[j] + a.R[j]);
            s += m * m;
        }
        e[(size_t)i] = (float)std::sqrt(s / hop);
    }
    return e;
}

// ressemblance (corrélation normalisée) entre deux fenêtres de l'enveloppe
double similar(const std::vector<float>& e, int a, int b, int len) {
    if (a < 0 || b < 0 || a + len > (int)e.size() || b + len > (int)e.size() || len <= 0) return -1;
    double ma = 0, mb = 0;
    for (int i = 0; i < len; ++i) { ma += e[(size_t)(a + i)]; mb += e[(size_t)(b + i)]; }
    ma /= len; mb /= len;
    double sab = 0, saa = 0, sbb = 0;
    for (int i = 0; i < len; ++i) {
        const double x = e[(size_t)(a + i)] - ma, y = e[(size_t)(b + i)] - mb;
        sab += x * y; saa += x * x; sbb += y * y;
    }
    return saa > 0 && sbb > 0 ? sab / std::sqrt(saa * sbb) : -1;
}

std::string jsonInfo(const LoopInfo& i, double inSec, double outSec, int bars, double startSec, double seam) {
    std::ostringstream o;
    o << "{\"bpm\": " << i.tempo.bpm << ", \"beats\": " << i.tempo.beats << ", \"bars\": " << i.tempo.bars
      << ", \"source\": \"" << i.tempo.source << "\", \"confidence\": " << i.tempo.confidence << ", \"meter\": " << i.meter
      << ", \"beatsPerBar\": " << i.beatsPerBar << ", \"inSeconds\": " << inSec << ", \"seconds\": " << outSec
      << ", \"cutBars\": " << bars << ", \"cutStart\": " << startSec << ", \"seam\": " << seam << "}";
    return o.str();
}

int prep(const std::string& in, const std::string& name, bool mp3, const std::string& outWav, const std::string& outJson) {
    Audio a;
    if (!load(in, a)) return 1;
    const double inSec = a.seconds();
    prepareLoop(a, mp3);  // comme à l'ouverture dans le logiciel : décompte coupé, premier temps
    LoopInfo info = analyse(a, name);
    int cutBars = 0;
    double cutStart = 0, seam = 0;
    const double bpm = info.tempo.bpm;
    const int bpb = std::max(1, info.beatsPerBar);
    if (a.seconds() > 75 && bpm >= 40 && bpm <= 240) {
        const double barSec = bpb * 60.0 / bpm;
        int B = 16;
        while (B > 2 && B * barSec > 40) B /= 2;
        const int hop = std::max(1, a.rate / 500);  // 2 ms
        const auto e = envelope(a, hop);
        const double fr = (double)a.rate / hop;   // images d'enveloppe par seconde
        const int barE = (int)std::lround(barSec * fr), L = (int)std::lround(B * barSec * fr);
        const int search = (int)std::lround(0.06 * fr);  // ±60 ms : le jeu humain dérive un peu
        // le motif de référence : la première mesure (calée sur le premier temps par prepareLoop)
        auto snap = [&](int pos) {  // recale une position sur le premier temps le plus proche
            int best = pos;
            double bs = -2;
            for (int d = -search; d <= search; ++d) {
                const double s = similar(e, 0, pos + d, barE);
                if (s > bs) { bs = s; best = pos + d; }
            }
            return std::make_pair(best, bs);
        };
        double bestScore = -9;
        int bestS = -1, bestEnd = -1;
        const int first = std::max(1, (int)std::ceil(4.0 / barSec));
        for (int k = first;; ++k) {
            const int s0 = (int)std::lround(k * barSec * fr);
            if (s0 + L + 2 * barE + search >= (int)e.size()) break;
            auto [s, ss] = snap(s0);
            auto [t, ts] = snap(s + L);
            // la jonction : ce qui suit la fin ressemble à ce qui suit le début, ce qui précède la fin à ce qui précède le début
            const double after = similar(e, s, t, barE), before = similar(e, s - barE, t - barE, barE);
            const double score = ss + ts + after + before;
            if (score > bestScore) { bestScore = score; bestS = s; bestEnd = t; }
            if (k > first + 64) break;
        }
        const char* minEnv = std::getenv("AL_SEAM_MIN");
        if (bestS > 0 && bestScore > (minEnv ? std::atof(minEnv) : 1.6)) {
            const int s = bestS * hop, len = (bestEnd - bestS) * hop;
            const int x = std::min(len / 8, a.rate * 8 / 1000);  // fondu enchaîné de 8 ms à la jonction
            Audio c;
            c.rate = a.rate;
            c.L.assign(a.L.begin() + s, a.L.begin() + s + len);
            c.R.assign(a.R.begin() + s, a.R.begin() + s + len);
            for (int i = 0; i < x; ++i) {
                const float g = 0.5f - 0.5f * std::cos(3.14159265f * (float)i / (float)x);
                c.L[(size_t)i] = c.L[(size_t)i] * g + a.L[(size_t)(s + len + i)] * (1 - g);
                c.R[(size_t)i] = c.R[(size_t)i] * g + a.R[(size_t)(s + len + i)] * (1 - g);
            }
            cutBars = B;
            cutStart = (double)s / a.rate;
            seam = bestScore;
            a = std::move(c);
            info = analyse(a, name);
        }
    }
    auto w = encodeWAV(a, 0, 0);
    std::ofstream f(outWav, std::ios::binary);
    f.write((const char*)w.data(), (std::streamsize)w.size());
    std::ofstream j(outJson);
    j << jsonInfo(info, inSec, a.seconds(), cutBars, cutStart, seam) << "\n";
    std::printf("%s : %.2f BPM, %d/%d, %.1f s -> %.1f s%s\n", name.c_str(), info.tempo.bpm, info.meter, info.beatsPerBar, inSec, a.seconds(),
                cutBars ? (" (coupée : " + std::to_string(cutBars) + " mesures)").c_str() : "");
    return f && j ? 0 : 1;
}

int index(const std::string& list, const std::string& out) {
    std::ifstream f(list);
    std::string line;
    Library lib;
    lib.root = "";
    int n = 0;
    while (std::getline(f, line)) {
        std::vector<std::string> t;
        std::stringstream ss(line);
        std::string part;
        while (std::getline(ss, part, '\t')) t.push_back(part);
        if (t.size() < 4) continue;
        Audio a;
        if (!load(t[0], a)) return 1;
        Entry e;
        e.path = t[1];
        e.category = t[2];
        e.info = analyse(a, t[1]);  // chemin complet : le dossier du style (« 6-8/ ») aide à reconnaître la mesure
        e.size = 1;  // toujours à jour : la bibliothèque intégrée ne change pas
        e.mtime = 0;
        e.manualStyle = true;
        lib.entries.push_back(std::move(e));
        std::printf("%d %s : %.2f BPM\n", ++n, t[1].c_str(), lib.entries.back().info.tempo.bpm);
        std::fflush(stdout);
    }
    std::ofstream o(out, std::ios::binary);
    o << lib.toJson();
    return o ? 0 : 1;
}

// Paquet chiffré : « ALPACK01 », u32 taille de l'en-tête, en-tête chiffré (iv 12 + données + étiquette),
// puis chaque fichier chiffré à part (iv 12 + données + étiquette). En-tête en clair : u32 nombre, puis par
// fichier u16 longueur + chemin, u64 position (après l'en-tête), u32 taille ; puis u32 longueur + index JSON.
int seal(const std::string& list, const std::string& indexJson, const std::string& out) {
    const auto key = packkey::key();
    std::random_device rd;
    auto iv = [&] {
        std::array<uint8_t, 12> v{};
        for (auto& b : v) b = (uint8_t)rd();
        return v;
    };
    auto put32 = [](std::vector<uint8_t>& b, uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back((uint8_t)(v >> (8 * i))); };
    std::vector<uint8_t> blobs, table;
    std::ifstream f(list);
    std::string line;
    std::vector<std::pair<std::string, std::pair<uint64_t, uint32_t>>> files;
    while (std::getline(f, line)) {
        const auto tab = line.find('\t');
        if (tab == std::string::npos) continue;
        std::vector<uint8_t> data;
        if (!readFile(line.substr(0, tab), data)) { std::fprintf(stderr, "illisible : %s\n", line.c_str()); return 1; }
        const auto v = iv();
        auto enc = keycrypto::aes256GcmEncrypt(key.data(), v.data(), 12, data.data(), data.size());
        files.push_back({line.substr(tab + 1), {blobs.size(), (uint32_t)(12 + enc.size())}});
        blobs.insert(blobs.end(), v.begin(), v.end());
        blobs.insert(blobs.end(), enc.begin(), enc.end());
    }
    put32(table, (uint32_t)files.size());
    for (const auto& [p, ol] : files) {
        table.push_back((uint8_t)(p.size() & 0xff));
        table.push_back((uint8_t)(p.size() >> 8));
        table.insert(table.end(), p.begin(), p.end());
        for (int i = 0; i < 8; ++i) table.push_back((uint8_t)(ol.first >> (8 * i)));
        put32(table, ol.second);
    }
    std::vector<uint8_t> js;
    if (!readFile(indexJson, js)) return 1;
    put32(table, (uint32_t)js.size());
    table.insert(table.end(), js.begin(), js.end());
    const auto v = iv();
    auto head = keycrypto::aes256GcmEncrypt(key.data(), v.data(), 12, table.data(), table.size());
    std::ofstream o(out, std::ios::binary);
    std::vector<uint8_t> pre = {'A', 'L', 'P', 'A', 'C', 'K', '0', '1'};
    put32(pre, (uint32_t)(12 + head.size()));
    o.write((const char*)pre.data(), (std::streamsize)pre.size());
    o.write((const char*)v.data(), 12);
    o.write((const char*)head.data(), (std::streamsize)head.size());
    o.write((const char*)blobs.data(), (std::streamsize)blobs.size());
    std::printf("%zu fichiers, %.1f Mo\n", files.size(), (double)(pre.size() + 12 + head.size() + blobs.size()) / 1e6);
    return o ? 0 : 1;
}

}  // namespace

// Contrôle : décompte aux baguettes restant au début de chaque fichier (une ligne par fichier).
int countin(const std::string& list) {
    std::ifstream f(list);
    std::string path;
    while (std::getline(f, path)) {
        Audio a;
        if (path.empty() || !load(path, a)) continue;
        const int c = countInLength(a);
        const auto g = fitGrid(a, path, true);
        std::printf("%s\t%.3f\t%.3f\t%.3f\t%.2f\n", path.c_str(), (double)c / a.rate, g.countIn, g.start, g.onGrid);
    }
    return 0;
}

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "countin") return countin(argv[2]);
    if (argc == 7 && std::string(argv[1]) == "prep") return prep(argv[2], argv[3], std::string(argv[4]) == "1", argv[5], argv[6]);
    if (argc == 4 && std::string(argv[1]) == "index") return index(argv[2], argv[3]);
    if (argc == 5 && std::string(argv[1]) == "seal") return seal(argv[2], argv[3], argv[4]);
    std::fprintf(stderr, "utilisation : africanloops-pack prep|index ...\n");
    return 2;
}
