// Banc d'essai du calage : des centaines de loops fabriquées (styles, tempos, mesures, sons différents), avec ou sans
// décompte aux baguettes, silence, levée, réverbération… On mesure la part des loops bien calées :
//  - éditeur (fitGrid) : premier temps à ±12 ms, tempo à ±0,3 %, nombre de mesures ;
//  - lecture (prepareLoop) : la boucle jouée commence sur le premier temps et dure pile N mesures.
#include "AfricanLoops/AfricanLoops.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <map>
#include <random>
#include <string>
#include <vector>

using namespace africanloops;

namespace {
constexpr int kRate = 44100;
constexpr double kPi = 3.14159265358979323846;

struct Rng {
    std::mt19937 g;
    explicit Rng(unsigned s) : g(s) {}
    double u(double a = 0, double b = 1) { return std::uniform_real_distribution<double>(a, b)(g); }
    int i(int a, int b) { return std::uniform_int_distribution<int>(a, b)(g); }
    bool p(double x) { return u() < x; }
};

using Buf = std::vector<float>;

void put(Buf& b, double at, const Buf& s, double gain) {
    const long long o = std::llround(at * kRate);
    for (size_t k = 0; k < s.size(); ++k) {
        const long long j = o + (long long)k;
        if (j >= 0 && j < (long long)b.size()) b[(size_t)j] += (float)(gain * s[k]);
    }
}

// --- sons ---
struct Kit {
    Buf kick, snare, hat, shaker, conga, congaLo, bell, clap, logdrum, rim;
    double bassBase;
};

Buf kickS(Rng& r) {
    const double f0 = r.u(42, 62), sweep = r.u(40, 110), dec = r.u(0.08, 0.25);
    Buf b((size_t)(0.5 * kRate));
    for (size_t k = 0; k < b.size(); ++k) {
        const double t = (double)k / kRate;
        b[k] = (float)(0.9 * std::sin(2 * kPi * (f0 * t + sweep * 0.03 * (1 - std::exp(-t / 0.03)))) * std::exp(-t / dec));
    }
    return b;
}
Buf noiseS(Rng& r, double dur, double dec, double hp, double tone, double toneDec, double gain) {
    Buf b((size_t)(dur * kRate));
    double p1 = 0, p2 = 0;
    for (size_t k = 0; k < b.size(); ++k) {
        const double t = (double)k / kRate, x = r.u(-1, 1);
        double y = x;
        if (hp > 0) { y = x - 2 * p1 + p2; p2 = p1; p1 = x; y *= 0.5; }
        b[k] = (float)(gain * (y * std::exp(-t / dec) + (tone > 0 ? 0.7 * std::sin(2 * kPi * tone * t) * std::exp(-t / toneDec) : 0)));
    }
    return b;
}
Buf toneS(double f, double dec, double gain, double partial = 0, double pg = 0) {
    Buf b((size_t)(std::min(1.0, dec * 6) * kRate));
    for (size_t k = 0; k < b.size(); ++k) {
        const double t = (double)k / kRate;
        b[k] = (float)(gain * (std::sin(2 * kPi * f * t) + pg * std::sin(2 * kPi * f * partial * t)) * std::exp(-t / dec) *
                       std::min(1.0, t / 0.001));
    }
    return b;
}

Kit makeKit(Rng& r) {
    Kit k;
    k.kick = kickS(r);
    k.snare = noiseS(r, 0.3, r.u(0.04, 0.1), 0, r.u(160, 240), 0.05, 0.5);
    k.hat = noiseS(r, 0.15, r.u(0.015, 0.05), 1, 0, 0, 0.25);
    k.shaker = noiseS(r, 0.12, r.u(0.03, 0.06), 1, 0, 0, 0.12);
    k.conga = toneS(r.u(280, 420), r.u(0.06, 0.14), 0.45, 2.1, 0.3);
    k.congaLo = toneS(r.u(170, 240), r.u(0.08, 0.16), 0.5, 2.0, 0.3);
    k.bell = toneS(r.u(700, 1400), r.u(0.05, 0.15), 0.3, 2.76, 0.5);
    k.clap = noiseS(r, 0.2, 0.04, 0, 0, 0, 0.45);
    k.logdrum = toneS(r.u(55, 80), r.u(0.15, 0.3), 0.7, 1.5, 0.2);
    k.rim = toneS(r.u(1500, 2200), 0.012, 0.35, 1.6, 0.5);
    k.bassBase = r.u(45, 70);
    return k;
}

// baguettes (ou clave, ou métronome de bois), très différentes d'une loop à l'autre
Buf sticks(Rng& r, int& kind) {
    kind = r.i(0, 4);
    switch (kind) {
        case 0: return toneS(r.u(1800, 3600), r.u(0.004, 0.012), 0.8, 2.3, 0.4);      // baguettes sèches
        case 1: return noiseS(r, 0.08, r.u(0.006, 0.02), 1, r.u(2000, 3000), 0.01, 0.9);  // clic de bois bruité
        case 2: return toneS(r.u(900, 1500), r.u(0.015, 0.04), 0.7, 2.9, 0.6);        // clave, bloc de bois
        case 3: return toneS(r.u(2500, 5000), r.u(0.003, 0.008), 0.9);                // clic de métronome
        default: {                                                                   // voix « un, deux… » (grave)
            Buf b((size_t)(0.22 * kRate));
            const double f = r.u(110, 220);
            for (size_t k = 0; k < b.size(); ++k) {
                const double t = (double)k / kRate;
                double v = 0;
                for (int h = 1; h <= 8; ++h) v += std::sin(2 * kPi * f * h * t) / h * (h == 3 || h == 4 ? 1.6 : 1.0);
                b[k] = (float)(0.35 * v * std::min(1.0, t / 0.01) * std::min(1.0, (0.22 - t) / 0.05));
            }
            return b;
        }
    }
}

void reverb(Buf& b, double t60, double wet) {
    // trois filtres en peigne amortis : simple, suffisant pour baver sur les silences
    const int d[3] = {(int)(0.0297 * kRate), (int)(0.0371 * kRate), (int)(0.0411 * kRate)};
    Buf out = b;
    for (int c = 0; c < 3; ++c) {
        const double g = std::pow(10.0, -3.0 * d[c] / (t60 * kRate));
        Buf y(b.size(), 0.f);
        for (size_t k = 0; k < b.size(); ++k) y[k] = b[k] + (k >= (size_t)d[c] ? (float)(g * y[k - (size_t)d[c]]) : 0.f);
        for (size_t k = 0; k < b.size(); ++k) out[k] += (float)(wet / 3 * (y[k] - b[k]));
    }
    b.swap(out);
}

struct Hit { double pos; int inst; double vel; };  // pos en temps (noires), instrument
enum { KICK, SNARE, HAT, SHAKER, CONGA, CONGALO, BELL, CLAP, LOG, RIM, BASS };

struct Style {
    const char* name;
    int meter;       // 0 = 4/4, 2 = 6/8 (mesure de 3 noires)
    double lo, hi;   // tempo (noires)
    std::vector<Hit> bar;
};

std::vector<Style> styles() {
    auto st = [](double step) { return step / 4.0; };  // double croche → noire
    std::vector<Style> v;
    {   // gospel / pop
        Style s{"gospel", 0, 70, 125, {}};
        for (int k : {0, 10}) s.bar.push_back({st(k), KICK, 1});
        s.bar.push_back({st(8), KICK, 0.8});
        for (int k : {4, 12}) s.bar.push_back({st(k), SNARE, 1});
        for (int k = 0; k < 16; k += 2) s.bar.push_back({st(k), HAT, k % 4 ? 0.6 : 1});
        s.bar.push_back({0, BASS, 1});
        v.push_back(s);
    }
    {   // afrobeats
        Style s{"afrobeats", 0, 95, 115, {}};
        for (int k : {0, 3, 6, 8, 11, 14}) s.bar.push_back({st(k), k % 8 == 0 ? KICK : CONGALO, 1});
        for (int k : {4, 12}) s.bar.push_back({st(k), CLAP, 0.9});
        for (int k = 0; k < 16; ++k) s.bar.push_back({st(k), SHAKER, k % 2 ? 0.5 : 0.9});
        s.bar.push_back({st(7), RIM, 0.7});
        s.bar.push_back({st(10), KICK, 0.7});
        v.push_back(s);
    }
    {   // seben / ndombolo (rapide, charleston serré)
        Style s{"seben", 0, 120, 160, {}};
        for (int k = 0; k < 16; k += 4) s.bar.push_back({st(k), KICK, 1});
        for (int k : {4, 12}) s.bar.push_back({st(k), SNARE, 1});
        for (int k = 0; k < 16; ++k) s.bar.push_back({st(k), HAT, k % 2 ? 0.5 : 0.8});
        for (int k : {2, 6, 10, 14}) s.bar.push_back({st(k), CONGA, 0.6});
        v.push_back(s);
    }
    {   // highlife : cloche + basse
        Style s{"highlife", 0, 100, 135, {}};
        for (int k : {0, 2, 4, 7, 9, 12, 14}) s.bar.push_back({st(k), BELL, 0.8});
        for (int k : {0, 8}) s.bar.push_back({st(k), KICK, 1});
        for (int k : {6, 14}) s.bar.push_back({st(k), CONGA, 0.7});
        for (int k : {4, 12}) s.bar.push_back({st(k), SNARE, 0.6});
        s.bar.push_back({0, BASS, 1});
        v.push_back(s);
    }
    {   // amapiano : log drum en contretemps
        Style s{"amapiano", 0, 108, 116, {}};
        for (int k = 0; k < 16; k += 4) s.bar.push_back({st(k), KICK, 0.9});
        for (int k : {3, 6, 11, 14}) s.bar.push_back({st(k), LOG, 1});
        for (int k = 0; k < 16; ++k) s.bar.push_back({st(k), SHAKER, k % 2 ? 0.5 : 0.8});
        for (int k : {4, 12}) s.bar.push_back({st(k), CLAP, 0.7});
        v.push_back(s);
    }
    {   // percussions seules (pas de grosse caisse)
        Style s{"percussions", 0, 85, 130, {}};
        for (int k : {0, 6, 8, 14}) s.bar.push_back({st(k), CONGALO, 1});
        for (int k : {2, 3, 10, 11}) s.bar.push_back({st(k), CONGA, 0.8});
        for (int k = 0; k < 16; k += 2) s.bar.push_back({st(k), SHAKER, 0.8});
        for (int k : {0, 3, 6, 10, 12}) s.bar.push_back({st(k), BELL, 0.6});
        v.push_back(s);
    }
    {   // shuffle / swing (croches ternaires)
        Style s{"shuffle", 0, 70, 110, {}};
        for (int b = 0; b < 4; ++b) {
            s.bar.push_back({b + 0.0, HAT, 1});
            s.bar.push_back({b + 2.0 / 3, HAT, 0.6});
        }
        for (double k : {0.0, 2.0, 2.666}) s.bar.push_back({k, KICK, 1});
        for (double k : {1.0, 3.0}) s.bar.push_back({k, SNARE, 1});
        s.bar.push_back({0, BASS, 1});
        v.push_back(s);
    }
    {   // one drop (grosse caisse sur le 3)
        Style s{"one drop", 0, 70, 90, {}};
        s.bar.push_back({2, KICK, 1});
        s.bar.push_back({2, RIM, 0.9});
        for (int k = 0; k < 16; k += 2) s.bar.push_back({st(k), HAT, k % 4 ? 0.5 : 0.8});
        s.bar.push_back({st(6), SHAKER, 0.5});
        v.push_back(s);
    }
    {   // 6/8 : cloche standard (12/8) + grosse caisse
        Style s{"6/8 cloche", 2, 90, 140, {}};
        const double e = 0.5;  // croche
        for (int k : {0, 2, 4, 5, 7, 9, 11}) s.bar.push_back({k * e / 2 * 1.0, BELL, 0.8});  // (12 doubles = 6 croches)
        s.bar.push_back({0, KICK, 1});
        s.bar.push_back({1.5, KICK, 0.8});
        for (int k = 0; k < 6; ++k) s.bar.push_back({k * e, SHAKER, k % 3 ? 0.5 : 0.9});
        s.bar.push_back({1.5, SNARE, 0.8});
        v.push_back(s);
    }
    {   // 6/8 gospel (louange ternaire)
        Style s{"6/8 louange", 2, 100, 150, {}};
        s.bar.push_back({0, KICK, 1});
        s.bar.push_back({1.0, KICK, 0.6});
        s.bar.push_back({1.5, SNARE, 1});
        for (int k = 0; k < 6; ++k) s.bar.push_back({k * 0.5, HAT, k % 3 ? 0.5 : 0.9});
        s.bar.push_back({0, BASS, 1});
        v.push_back(s);
    }
    return v;
}

struct Case {
    std::string style, lead, name;
    Audio a;
    double start = 0, bpm = 0;  // vérité : premier temps (s), tempo en noires
    int bars = 0, meter = 0;
    double barSec = 0;
    Buf groove;  // la boucle seule (N mesures, la queue repliée), pour comparer la lecture
    double tail = 0;
    bool verb = false;
};

Case make(Rng& r, const std::vector<Style>& all, int idx) {
    Case c;
    const Style& s = all[(size_t)r.i(0, (int)all.size() - 1)];
    c.style = s.name;
    c.meter = s.meter;
    double bpm = r.u(s.lo, s.hi);
    if (r.p(0.6)) bpm = std::round(bpm);
    c.bpm = bpm;
    const double beat = 60 / bpm, barBeats = s.meter == 2 ? 3.0 : 4.0;
    c.barSec = barBeats * beat;
    int bars = std::vector<int>{1, 2, 2, 4, 4, 4, 8}[(size_t)r.i(0, 6)];
    if (bars * c.barSec < 2.5) bars *= 2;
    if (bars * c.barSec < 2.5) bars *= 2;
    c.bars = bars;
    Kit kit = makeKit(r);
    const double loopSec = bars * c.barSec;
    const double human = r.u(0, 0.006);
    const double swing = s.meter == 0 && r.p(0.2) ? r.u(0.02, 0.1) : 0;  // doubles croches en retard
    Buf g((size_t)std::llround(loopSec * kRate) + (size_t)(2.0 * kRate), 0.f);
    for (int b = 0; b < bars; ++b) {
        for (const auto& h : s.bar) {
            double pos = b * barBeats + h.pos;
            const double frac = std::fmod(h.pos * 4, 2.0);
            if (swing > 0 && std::abs(frac - 1) < 0.01) pos += swing;
            const double t = pos * beat + r.u(-human, human);
            const double vel = h.vel * r.u(0.75, 1.0);
            switch (h.inst) {
                case KICK: put(g, t, kit.kick, vel); break;
                case SNARE: put(g, t, kit.snare, vel); break;
                case HAT: put(g, t, kit.hat, vel); break;
                case SHAKER: put(g, t, kit.shaker, vel); break;
                case CONGA: put(g, t, kit.conga, vel); break;
                case CONGALO: put(g, t, kit.congaLo, vel); break;
                case BELL: put(g, t, kit.bell, vel); break;
                case CLAP: put(g, t, kit.clap, vel); break;
                case LOG: put(g, t, kit.logdrum, vel); break;
                case RIM: put(g, t, kit.rim, vel); break;
                case BASS: {
                    const double f = kit.bassBase * std::pow(2.0, r.i(0, 7) / 12.0), len = c.barSec * r.u(0.4, 0.9);
                    put(g, t, toneS(f, len / 3, 0.35), vel);
                    break;
                }
            }
        }
    }
    if (r.p(0.3)) { reverb(g, r.u(0.3, 1.2), r.u(0.1, 0.35)); c.verb = true; }
    // la boucle seule : ce qui dépasse est replié sur le début
    const size_t L = (size_t)std::llround(loopSec * kRate);
    c.groove.assign(g.begin(), g.begin() + (long)L);
    for (size_t k = L; k < g.size() && k - L < L; ++k) c.groove[k - L] += g[k];
    // queue : rien / réverb qui dépasse / silence d'encodeur / un peu trop courte
    const double tailKind = r.u();
    double tail = 0;
    if (tailKind < 0.45) tail = 0;
    else if (tailKind < 0.75) tail = r.u(0.2, 1.5);
    else tail = r.u(0.005, 0.05);
    c.tail = tail;
    Buf groove(g.begin(), g.begin() + (long)std::min(g.size(), L + (size_t)(tail * kRate)));
    if (tail == 0)  // vraie boucle : la queue revient sur le début
        groove = c.groove;
    // début : rien / silence / baguettes / levée…
    Buf lead;
    const double lk = r.u();
    int stickKind = 0;
    auto stickLead = [&](int n, double every, double level, bool verb, double gap) {
        Buf st = sticks(r, stickKind);
        lead.assign((size_t)std::llround((n * every + gap) * kRate), 0.f);
        for (int k = 0; k < n; ++k) put(lead, k * every, st, level * r.u(0.85, 1.0));
        if (verb) reverb(lead, r.u(0.2, 0.8), r.u(0.2, 0.5));
    };
    const double lvl = r.u(0.25, 1.3);
    const bool verb = r.p(0.35);
    const double pulse = s.meter == 2 ? 1.5 * beat : beat;  // en 6/8, on compte les temps pointés
    if (lk < 0.22) {
        c.lead = "aucun";
    } else if (lk < 0.34) {
        c.lead = "silence";
        lead.assign((size_t)(r.u(0.02, 0.9) * kRate), 0.f);
    } else if (lk < 0.62) {
        const int n = s.meter == 2 ? (r.p(0.5) ? 2 : 4) : 4;
        c.lead = "baguettes x" + std::to_string(n);
        stickLead(n, pulse, lvl, verb, 0);
    } else if (lk < 0.68) {
        c.lead = "baguettes x8 (2 mesures)";
        stickLead(s.meter == 2 ? 4 : 8, pulse, lvl, verb, 0);
    } else if (lk < 0.73) {
        c.lead = "baguettes 1 . 2 . 1 2 3 4";
        Buf st = sticks(r, stickKind);
        lead.assign((size_t)std::llround(8 * pulse * kRate), 0.f);
        for (int k : {0, 2, 4, 5, 6, 7}) put(lead, k * pulse, st, lvl);
        if (verb) reverb(lead, 0.5, 0.3);
    } else if (lk < 0.78) {
        c.lead = "baguettes x2 (lentes)";
        stickLead(2, 2 * pulse, lvl, verb, 0);
    } else if (lk < 0.86) {
        c.lead = "silence + baguettes";
        const double sil = r.u(0.05, 0.7);
        stickLead(4, pulse, lvl, verb, 0);
        lead.insert(lead.begin(), (size_t)(sil * kRate), 0.f);
    } else if (lk < 0.94) {
        c.lead = "levée";
        const double up = (s.meter == 2 ? 0.5 : (r.p(0.5) ? 0.25 : 0.5)) * beat;
        lead.assign((size_t)std::llround(up * kRate), 0.f);
        put(lead, 0, r.p(0.5) ? kit.snare : kit.conga, r.u(0.3, 0.7));
    } else {
        c.lead = "baguettes + levée";
        stickLead(4, pulse, lvl, verb, 0);
        // la dernière croche avant le temps : un petit coup de caisse
        put(lead, (double)lead.size() / kRate - 0.5 * beat, kit.snare, 0.4);
    }
    c.start = (double)lead.size() / kRate;
    Buf all(lead);
    // ce qui sonne encore à la fin du décompte se mêle au début du groove
    all.resize(lead.size() + groove.size(), 0.f);
    for (size_t k = 0; k < groove.size(); ++k) all[lead.size() + k] += groove[k];
    // bruit de fond léger
    const double nz = r.p(0.4) ? r.u(0.0005, 0.004) : 0;
    float peak = 0;
    for (auto& v : all) {
        v += (float)(nz * r.u(-1, 1));
        peak = std::max(peak, std::abs(v));
    }
    const float norm = peak > 0 ? 0.9f / peak : 1.f;
    for (auto& v : all) v *= norm;
    for (auto& v : c.groove) v *= norm;
    c.a.rate = kRate;
    c.a.L = all;
    c.a.R = all;
    // noms sans chiffres trompeurs ; un sur quatre porte le vrai tempo (« 104 bpm »), comme souvent dans les packs
    char buf[96];
    if (idx % 4 == 1) std::snprintf(buf, sizeof buf, "%s %d bpm.wav", s.name, (int)std::lround(bpm));
    else std::snprintf(buf, sizeof buf, "Loop %c%c.wav", 'A' + idx % 26, 'a' + (idx / 26) % 26);
    c.name = buf;
    return c;
}

// enveloppe (pas de 1 ms) pour comparer la boucle jouée à la vraie boucle
std::vector<float> env(const Buf& b, size_t from, size_t n) {
    const int hop = kRate / 1000;
    std::vector<float> e(n, 0.f);
    for (size_t k = 0; k < n; ++k)
        for (int j = 0; j < hop; ++j) {
            const size_t i = from + k * hop + (size_t)j;
            if (i < b.size()) e[k] += std::abs(b[i]);
        }
    return e;
}
// décalage (ms) de la boucle jouée par rapport à la vraie : corrélation normalisée des attaques (±150 ms)
int lagMs(const Buf& played, const Buf& truth) {
    const int n = 2000;
    auto rise = [](std::vector<float> e) {
        std::vector<float> r(e.size(), 0.f);
        for (size_t k = 1; k < e.size(); ++k) r[k] = std::max(0.f, e[k] - e[k - 1]);
        return r;
    };
    auto t = rise(env(truth, 0, n));
    auto p = rise(env(played, 0, n + 200));
    int best = 0;
    double bv = -1;
    for (int lag = -150; lag <= 150; ++lag) {
        double s = 0, pp = 0;
        for (int k = 0; k < n; ++k) {
            const int j = k + lag;
            const float v = j >= 0 && j < (int)p.size() ? p[(size_t)j] : 0.f;
            s += v * t[(size_t)k];
            pp += v * v;
        }
        const double c = pp > 0 ? s / std::sqrt(pp) : 0;
        if (c > bv) { bv = c; best = lag; }
    }
    return best;
}
}  // namespace

int main(int argc, char** argv) {
    const int N = argc > 1 ? std::atoi(argv[1]) : 300;
    const unsigned seed = argc > 2 ? (unsigned)std::atoi(argv[2]) : 7;
    const bool verbose = argc > 3;
    const int only = argc > 3 && argv[3][0] != 'v' ? std::atoi(argv[3]) : -1;
    Rng r(seed);
    const auto all = styles();
    setTrimCountIn(true);
    struct Stat { int n = 0, edit = 0, play = 0, count = 0; };
    std::map<std::string, Stat> byLead, byStyle;
    Stat tot;
    for (int i = 0; i < N; ++i) {
        Case c = make(r, all, i);
        if (only >= 0 && i != only) continue;
        const auto g = fitGrid(c.a, c.name, true);
        // éditeur : en 6/8, il compte en noires (3 par mesure)
        const double bpmErr = std::abs(g.bpm / c.bpm - 1);
        const bool sOk = std::abs(g.start - c.start) < 0.012;
        const bool tOk = bpmErr < 0.003;
        const int wantBars = c.meter == 2 ? c.bars : c.bars;
        const bool bOk = g.bars == wantBars && g.barQuarters == (c.meter == 2 ? 3 : 4);
        bool edit = sOk && tOk && bOk;
        // 6/8 lu en 12/8 (pulsation pointée) : même boucle, même premier temps — c'est juste
        if (c.meter == 2 && sOk && !edit) {
            const double len = g.bars * g.barQuarters * 60.0 / g.bpm, r = g.bpm / c.bpm;
            edit = std::abs(len / (c.bars * c.barSec) - 1) < 0.003 && (std::abs(r - 2.0 / 3) < 0.003 || std::abs(r - 2) < 0.006);
        }
        // décompte : coupé pile au premier temps s'il y en a un, sinon rien n'est coupé
        const bool hasSticks = c.lead.find("baguettes") != std::string::npos;
        const double cut = (double)countInLength(c.a) / kRate;
        const bool count = hasSticks ? std::abs(cut - c.start) < 0.02 : cut == 0;
        // lecture
        Audio p = c.a;
        prepareLoop(p, false);
        const double want = c.bars * c.barSec;
        // la boucle jouée : longueur musicale trouvée à l'analyse (le Looper s'y tient)
        const auto info = analyse(p, c.name);
        const double played = info.tempo.beats > 0 && info.tempo.bpm > 0 ? info.tempo.beats * 60.0 / info.tempo.bpm : p.seconds();
        const bool lenOk = std::abs(played - want) < 0.015;
        const int lag = lagMs(p.L, c.groove);
        const bool play = lenOk && std::abs(lag) <= 12;
        auto add = [&](Stat& s) { ++s.n; s.edit += edit; s.play += play; s.count += count; };
        add(byLead[c.lead]);
        add(byStyle[c.style]);
        add(tot);
        if (verbose && (!edit || !play))
            std::printf("#%d %-12s %-26s %6.2f BPM %d mes. | décompte %.3f %s | éditeur : début %.3f/%.3f %.2f BPM %d mes. %s | lecture : %.3f/%.3f s décalage %d ms %s | fin %.3f s%s\n",
                        i, c.style.c_str(), c.lead.c_str(), c.bpm, c.bars, cut, count ? "ok" : "RATÉ", g.start, c.start, g.bpm, g.bars, edit ? "ok" : "RATÉ",
                        played, want, lag, play ? "ok" : "RATÉ", c.tail, c.verb ? " réverb" : "");
    }
    auto line = [](const std::string& k, const Stat& s) {
        std::printf("  %-28s %4d   décompte %5.1f %%   éditeur %5.1f %%   lecture %5.1f %%\n", k.c_str(), s.n, 100.0 * s.count / s.n, 100.0 * s.edit / s.n, 100.0 * s.play / s.n);
    };
    std::printf("Par début :\n");
    for (auto& [k, s] : byLead) line(k, s);
    std::printf("Par style :\n");
    for (auto& [k, s] : byStyle) line(k, s);
    line("TOTAL", tot);
    // seuils : au moins 95 % des décomptes, et 85 % des loops bien calées (éditeur et lecture)
    const bool ok = tot.count * 100 >= 95 * tot.n && tot.edit * 100 >= 85 * tot.n && tot.play * 100 >= 85 * tot.n;
    std::printf(ok ? "Calage : OK\n" : "Calage : EN DESSOUS DES SEUILS\n");
    return ok ? 0 : 1;
}
