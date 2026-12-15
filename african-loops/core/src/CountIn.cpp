// Décompte avant le beat (« tac, tac, tac, tac » des baguettes, clave, clic, voix qui compte) : trouvé pour être coupé.
//
// Un décompte, c'est :
//  - au début du fichier, une suite de 2 à 12 coups du MÊME son (même empreinte de fréquences, même force à peu près),
//  - réguliers (espacés d'un temps, parfois de deux : « 1 . 2 . 1 2 3 4 »),
//  - seuls (rien d'autre ne joue entre eux, seulement leur réverbération),
//  - et le groove qui arrive pile un intervalle après le dernier coup, avec un son différent : grosse caisse, basse,
//    plusieurs instruments, plus de coups, plus fort (une petite levée juste avant le premier temps est permise).
// Le fichier est coupé juste avant l'attaque du premier temps du groove.
#include "Internal.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

namespace africanloops {

using namespace detail;

namespace {
constexpr int kFp = 24;  // bandes de l'empreinte (60 Hz – 16 kHz, en échelle logarithmique)
using Fp = std::array<double, kFp>;

struct On {
    double t = 0;   // secondes
    int sample = 0;  // début exact de l'attaque
    double e = 0;    // énergie du coup
    double low = 0;  // part des graves (< 500 Hz)
    Fp fp{};         // empreinte (spectre en dB, centré)
};

// ressemblance de deux empreintes (corrélation : 1 = même son)
double same(const Fp& a, const Fp& b) {
    double ab = 0, aa = 0, bb = 0;
    for (int i = 0; i < kFp; ++i) {
        ab += a[(size_t)i] * b[(size_t)i];
        aa += a[(size_t)i] * a[(size_t)i];
        bb += b[(size_t)i] * b[(size_t)i];
    }
    return aa > 0 && bb > 0 ? ab / std::sqrt(aa * bb) : 0;
}

void fft1024(std::vector<std::complex<double>>& x) {
    const size_t N = x.size();
    for (size_t i = 1, j = 0; i < N; ++i) {
        size_t bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(x[i], x[j]);
    }
    for (size_t len = 2; len <= N; len <<= 1) {
        const double ang = -2 * 3.14159265358979323846 / (double)len;
        const std::complex<double> wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < N; i += len) {
            std::complex<double> w(1);
            for (size_t j = 0; j < len / 2; ++j) {
                const auto u = x[i + j], v = x[i + j + len / 2] * w;
                x[i + j] = u + v;
                x[i + j + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

// Coups du début du fichier, trouvés sur l'enveloppe fine (pas de 2,5 ms) : un clic de baguette très court
// est vu comme un coup de grosse caisse. Pour chacun : l'énergie, la part des graves et l'empreinte (spectre).
std::vector<On> onsetsOf(const std::vector<float>& x, int rate) {
    std::vector<On> out;
    const int n = (int)x.size(), hop = std::max(1, rate / 400);
    const int F = n / hop;
    if (F < 10) return out;
    std::vector<double> db((size_t)F);
    double top = -1e9;
    for (int f = 0; f < F; ++f) {
        double e = 0;
        // fenêtre de 20 ms : une note grave (50 Hz) ne fait pas de faux coups à chaque période
        for (int i = f * hop; i < std::min(n, f * hop + 8 * hop); ++i) e += (double)x[(size_t)i] * x[(size_t)i];
        db[(size_t)f] = 10 * std::log10(e / (8 * hop) + 1e-14);
        top = std::max(top, db[(size_t)f]);
    }
    const double floor = top - 48;
    const int back = std::max(2, (int)(0.02 * rate / hop)), gap = (int)(0.05 * rate / hop);
    // fenêtre et bandes de l'empreinte (FFT de 1024 points)
    constexpr int W = 1024;
    std::vector<double> win(W);
    for (int i = 0; i < W; ++i) win[(size_t)i] = 0.5 - 0.5 * std::cos(2 * 3.14159265358979 * i / (W - 1));
    std::vector<int> band(W / 2, -1);
    std::array<int, kFp> cnt{};
    for (int k = 1; k < W / 2; ++k) {
        const double hz = (double)k * rate / W;
        if (hz < 60 || hz > 16000) continue;
        band[(size_t)k] = std::clamp((int)(std::log(hz / 60) / std::log(16000.0 / 60) * kFp), 0, kFp - 1);
        cnt[(size_t)band[(size_t)k]]++;
    }
    int last = -gap;
    for (int f = 0; f < F; ++f) {
        if (db[(size_t)f] < floor || f - last < gap) continue;
        double lo = f < back ? -140.0 : 1e9;  // avant le fichier : le silence
        for (int j = std::max(0, f - back); j < f; ++j) lo = std::min(lo, db[(size_t)j]);
        if (db[(size_t)f] - lo < 9) continue;
        // le haut de la montée (dans les 15 ms) : c'est un coup
        int pk = f;
        for (int j = f; j < std::min(F, f + (int)(0.015 * rate / hop)); ++j)
            if (db[(size_t)j] > db[(size_t)pk]) pk = j;
        last = pk;
        // début exact : là où le son dépasse 10 % de son maximum (dans la montée)
        const int s0 = std::max(0, f * hop - 2 * hop), s1 = std::min(n, pk * hop + 8 * hop);
        float mx = 0;
        for (int i = s0; i < s1; ++i) mx = std::max(mx, std::abs(x[(size_t)i]));
        int st = s0;
        while (st < s1 && std::abs(x[(size_t)st]) < 0.1f * mx) ++st;
        On o;
        o.sample = st;
        o.t = (double)st / rate;
        for (int i = st; i < std::min(n, st + rate * 3 / 100); ++i) o.e += (double)x[(size_t)i] * x[(size_t)i];
        // empreinte : spectre des 23 premières ms du coup
        Fp fpv{};
        double lowE = 0, totE = 0;
        std::vector<std::complex<double>> buf(W);
        for (int i = 0; i < W; ++i) {
            const int j = st + i;
            buf[(size_t)i] = {j < n ? x[(size_t)j] * win[(size_t)i] : 0.0, 0.0};
        }
        fft1024(buf);
        for (int k = 1; k < W / 2; ++k) {
            const double p = std::norm(buf[(size_t)k]);
            totE += p;
            if ((double)k * rate / W < 500) lowE += p;
            if (band[(size_t)k] >= 0) fpv[(size_t)band[(size_t)k]] += p;
        }
        o.low = totE > 0 ? lowE / totE : 0;
        double t2 = -1e9;
        for (int b = 0; b < kFp; ++b) {
            fpv[(size_t)b] = 10 * std::log10(fpv[(size_t)b] / std::max(1, cnt[(size_t)b]) + 1e-14);
            t2 = std::max(t2, fpv[(size_t)b]);
        }
        double mean = 0;
        for (auto& v : fpv) {
            v = std::max(v, t2 - 50);
            mean += v;
        }
        mean /= kFp;
        for (auto& v : fpv) v -= mean;
        o.fp = fpv;
        out.push_back(o);
    }
    return out;
}
}  // namespace

int countInLength(const Audio& a) {
    const int n = a.frames(), sr = a.rate;
    if (sr <= 0 || n < sr * 2) return 0;
    // le début suffit (un décompte dure rarement plus de 8 s)
    const int m = std::min(n, sr * 16), m_ = m;
    std::vector<float> x((size_t)m);
    for (int i = 0; i < m; ++i) x[(size_t)i] = 0.5f * (a.L[(size_t)i] + a.R[(size_t)i]);
    const std::vector<On> all = onsetsOf(x, sr);
    if (all.size() < 3) return 0;
    double maxE = 0;
    for (const auto& o : all) maxE = std::max(maxE, o.e);
    if (maxE <= 0) return 0;
    // coups francs (les petits restes de réverbération ne comptent pas)
    std::vector<On> on;
    for (const auto& o : all)
        if (o.e >= maxE * 1e-3) on.push_back(o);
    if (on.size() < 3) return 0;
    // le premier coup franc : la suite de coups pareils qui part de lui, la plus longue d'abord
    const int N = (int)on.size();
    for (int k = std::min(N - 1, 12); k >= 2; --k) {
        double step = 1e9;
        for (int j = 1; j < k; ++j) step = std::min(step, on[(size_t)j].t - on[(size_t)j - 1].t);
        if (step < 0.18 || step > 1.8) continue;
        // réguliers : chaque écart vaut un ou deux intervalles
        bool ok = true;
        for (int j = 1; j < k && ok; ++j) {
            const double r = (on[(size_t)j].t - on[(size_t)j - 1].t) / step;
            ok = std::abs(r - 1) < 0.1 || std::abs(r - 2) < 0.15;
        }
        if (!ok) continue;
        // le même son, à peu près la même force
        double eMin = 1e300, eMax = 0, eMean = 0, lowMean = 0;
        for (int j = 0; j < k && ok; ++j) {
            const auto& o = on[(size_t)j];
            ok = j == 0 || same(o.fp, on[0].fp) > 0.9;
            eMin = std::min(eMin, o.e);
            eMax = std::max(eMax, o.e);
            eMean += o.e / k;
            lowMean += o.low / k;
        }
        if (!ok || eMax > 6 * eMin) continue;
        // seuls : rien d'autre de net entre eux
        const double first = on[0].t, last = on[(size_t)k - 1].t;
        for (const auto& o : all)
            if (o.t > first + 0.03 && o.t < last - 0.03 && o.e > 0.3 * eMean) {
                bool member = false;
                for (int j = 0; j < k; ++j) member = member || std::abs(o.t - on[(size_t)j].t) < 0.03;
                if (!member) ok = false;
            }
        if (!ok) continue;
        // le groove : un intervalle après le dernier coup
        const double gap = on[(size_t)k - 1].t - on[(size_t)k - 2].t, expect = last + gap;
        int g = -1;
        for (int j = k; j < N; ++j)
            if (std::abs(on[(size_t)j].t - expect) < 0.12 * gap && (g < 0 || std::abs(on[(size_t)j].t - expect) < std::abs(on[(size_t)g].t - expect)))
                g = j;
        if (g < 0) continue;
        const On& G = on[(size_t)g];
        // un coup de plus du même son, aussi fort : le décompte continue, ce n'est pas encore le groove
        if (same(G.fp, on[0].fp) > 0.9 && G.e < 2.5 * eMean && G.e > eMean / 2.5) continue;
        // entre le dernier coup et le premier temps : seulement une levée (dans la seconde moitié)
        for (const auto& o : all)
            if (o.t > last + 0.03 && o.t < G.t - 0.03 && o.t < last + 0.3 * gap && o.e > 0.3 * eMean) ok = false;
        if (!ok) continue;
        if (n - G.sample < sr) continue;  // il faut un groove derrière
        // le groove ne ressemble pas au décompte : plus de coups, d'autres sons, plus fort, ou des graves
        int dense = 0;
        double sim = 0;
        int simN = 0;
        for (const auto& o : all)
            if (o.t >= G.t - 0.01 && o.t < G.t + 2 * gap) {
                if (o.e > 0.01 * eMean) {
                    ++dense;
                    sim += same(o.fp, on[0].fp);
                    ++simN;
                }
            }
        sim = simN > 0 ? sim / simN : 1;
        const bool differs = dense >= 4 || sim < 0.7 || G.e > 3 * eMean || G.low > lowMean + 0.25;
        if (!differs) continue;
        // les mêmes coups reviennent plus loin, à la même place dans la mesure : ils font partie de la loop
        // (charleston, grosse caisse en noires…), ce n'est pas un décompte
        {
            // écarts possibles : ceux qui ramènent le premier coup sur un coup pareil, dans le groove
            std::vector<double> Ds;
            for (int j = 0; j < k; ++j)
                for (const auto& p : all)
                    if (p.t > G.t - 0.03 && p.t - on[(size_t)j].t > 0.9 && same(p.fp, on[(size_t)j].fp) > 0.85 &&
                        p.e < 2.5 * on[(size_t)j].e && p.e > on[(size_t)j].e / 2.5)
                        Ds.push_back(p.t - on[(size_t)j].t);
            for (double D : Ds) {
                int back = 0;
                for (int j = 0; j < k; ++j) {
                    const auto& o = on[(size_t)j];
                    for (const auto& p : all)
                        if (p.t > G.t - 0.03 && std::abs(p.t - (o.t + D)) < 0.03 && same(p.fp, o.fp) > 0.85 && p.e < 2.5 * o.e &&
                            p.e > o.e / 2.5) {
                            ++back;
                            break;
                        }
                }
                if (back >= 2 && back * 4 >= k * 3) { ok = false; break; }
            }
        }
        if (!ok) continue;
        // le même son continue après le premier temps, au même pas (charleston d'un groove sans grosse caisse sur
        // le 1) : il fait partie du beat, ce n'est pas un décompte (des baguettes s'arrêtent au premier temps)
        {
            int checked = 0, found = 0;
            for (int m = 1; m <= std::max(2, k); ++m) {
                const double at = G.t + m * step;
                if (at > (double)m_ / sr - 0.05) break;
                ++checked;
                for (const auto& p : all)
                    if (std::abs(p.t - at) < 0.1 * step && same(p.fp, on[0].fp) > 0.85 && p.e > eMin / 4 && p.e < eMax * 4) {
                        ++found;
                        break;
                    }
            }
            if (found >= 2 && found * 2 >= checked) continue;
        }
        // beaucoup de petits coups rapides (charleston en croches) : c'est une intro, pas un décompte, si l'écart
        // n'est qu'une fraction du temps du groove
        if (k >= 5 && gap < 0.45) {
            Audio rest;
            rest.rate = sr;
            rest.L.assign(a.L.begin() + G.sample, a.L.end());
            rest.R.assign(a.R.begin() + G.sample, a.R.end());
            const auto info = analyse(rest, "");
            if (info.tempo.bpm > 0) {
                const double r = gap / (60.0 / info.tempo.bpm);
                if (std::abs(r - 0.5) < 0.06 || std::abs(r - 0.25) < 0.04) continue;
            }
        }
        return std::max(0, G.sample - sr * 2 / 1000);
    }
    return 0;
}

}  // namespace africanloops
