#include "Internal.h"

#include <algorithm>
#include <cmath>
#include <regex>

namespace africanloops {

namespace {
constexpr double kMinBPM = 60, kMaxBPM = 200;

std::string baseName(const std::string& path) {
    auto s = path.find_last_of("/\\");
    std::string b = s == std::string::npos ? path : path.substr(s + 1);
    auto d = b.find_last_of('.');
    return d == std::string::npos ? b : b.substr(0, d);
}

double parseBPM(std::string s) {
    std::replace(s.begin(), s.end(), ',', '.');
    char* end = nullptr;
    double v = std::strtod(s.c_str(), &end);
    return (v >= 40 && v <= 300) ? v : 0;
}
}  // namespace

double tempoFromFilename(const std::string& name, bool& strong) {
    static const std::regex strongRe(R"((?:^|[^0-9])(\d{2,3}(?:[.,]\d{1,2})?)\s*[-_ ]?\s*bpm)", std::regex::icase);
    static const std::regex firstRe(R"(bpm\s*[-_ ]?\s*(\d{2,3}(?:[.,]\d{1,2})?)(?:[^0-9]|$))", std::regex::icase);
    static const std::regex numRe(R"((?:^|[^0-9a-zA-Z])(\d{2,3})(?=[^0-9a-zA-Z]|$))");
    const std::string base = baseName(name);
    std::smatch m;
    strong = false;
    if (std::regex_search(base, m, strongRe))
        if (double v = parseBPM(m[1].str()); v > 0) return strong = true, v;
    if (std::regex_search(base, m, firstRe))
        if (double v = parseBPM(m[1].str()); v > 0) return strong = true, v;
    // un nombre seul, par ex. « Worship_96_Am.wav » : à confirmer par la durée
    for (auto it = std::sregex_iterator(base.begin(), base.end(), numRe); it != std::sregex_iterator(); ++it)
        if (double v = parseBPM((*it)[1].str()); v >= kMinBPM && v <= kMaxBPM) return v;
    return 0;
}

namespace detail {

namespace {

// Mesure à quel point les coups se répètent à un tempo donné.
struct TempoScorer {
    std::vector<double> ac;  // autocorrélation circulaire (une loop se répète)
    double fr;

    TempoScorer(const std::vector<double>& flux, int rate) : fr((double)rate / kHop) {
        const int T = (int)flux.size();
        if (T < 8) return;
        double mean = 0;
        for (double v : flux) mean += v;
        mean /= T;
        std::vector<double> x(T);
        for (int i = 0; i < T; ++i) x[i] = flux[i] - mean;
        int maxLag = std::min(T - 1, (int)(4 * 60 * fr / kMinBPM) + 2);
        ac.assign(maxLag + 1, 0.0);
        for (int l = 0; l <= maxLag; ++l) {
            double s = 0;
            for (int i = 0; i < T; ++i) s += x[i] * x[(i + l) % T];
            ac[l] = s;
        }
        if (ac[0] > 0)
            for (auto& v : ac) v /= ac[0];
    }

    double at(double lag) const {
        if (lag < 0 || (size_t)lag + 1 >= ac.size()) return 0;
        size_t i = (size_t)lag;
        double f = lag - (double)i;
        return ac[i] * (1 - f) + ac[i + 1] * f;
    }

    // les coups reviennent-ils tous les 1, 2, 3, 4 temps (et à la croche) ?
    double score(double bpm) const {
        if (ac.empty()) return 0;
        const double p = 60 * fr / bpm;
        double s = 0, n = 0;
        for (int k = 1; k <= 4; ++k) {
            if (double lag = p * k; (size_t)lag + 1 < ac.size()) { s += at(lag); n += 1; }
            if (k == 1) { s += 0.5 * at(p / 2); n += 0.5; }
        }
        return n > 0 ? s / n : 0;
    }
};

// préférence douce pour les tempos courants (autour de 105 BPM)
double prior(double bpm) {
    double d = std::log2(bpm / 105) / 0.8;
    return std::exp(-0.5 * d * d);
}

// La caisse claire tombe presque toujours sur les temps 2 et 4 (tous les 2 temps).
// Si, au tempo trouvé, elle revient tous les 4 temps, on a compté deux fois trop vite.
bool backbeatTooFast(double bpm, const std::vector<Hit>& hits) {
    if (bpm / 2 < 50) return false;
    std::vector<double> times;
    for (const auto& h : hits)
        for (const auto& k : h.kinds)
            if (k == perc::Snare) times.push_back(h.time);
    if (times.size() < 3) return false;
    int four = 0;
    for (size_t i = 1; i < times.size(); ++i) {
        double g = (times[i] - times[i - 1]) * bpm / 60;  // écart en temps
        if (g < 0.1 * bpm / 60) continue;
        if (g < 3.5) return false;  // la caisse claire revient avant 4 temps : le tempo est bon
        if (std::abs(g / 4 - std::round(g / 4)) < 0.1) four++;  // 4, 8, 12… temps
    }
    return four >= 2;
}

}  // namespace

// La partie du fichier après l'échantillon « from » est-elle (presque) muette ?
// (silence d'encodeur, fin de réverbération coupée) — sinon c'est de la musique.
static bool silentAfter(const Audio& a, long long from) {
    const long long n = a.frames();
    if (from >= n) return true;
    if (from < 0) from = 0;
    double all = 0, end = 0;
    for (long long i = 0; i < n; ++i) {
        const double v = 0.5 * ((double)a.L[(size_t)i] + a.R[(size_t)i]);
        all += v * v;
        if (i >= from) end += v * v;
    }
    const double rmsAll = std::sqrt(all / (double)n), rmsEnd = std::sqrt(end / (double)(n - from));
    return rmsEnd < 0.1 * rmsAll;
}

// Queue à la fin du fichier (réverbération, cymbale qui sonne) : le temps à partir duquel le son ne fait plus que
// s'éteindre, sans nouveau coup. -1 : pas de queue. Une loop bien faite = des mesures entières ; ce qui dépasse
// après la dernière mesure ne doit jamais entrer dans la boucle (sinon elle repart au milieu d'une mesure).
static double tailStartBeat(const Audio& a, const std::vector<Hit>& hits, double bpm) {
    const double beatSec = 60.0 / bpm, dur = a.seconds();
    const int nb = (int)std::floor(dur / beatSec + 1e-6);
    if (nb < 8 || a.rate <= 0) return -1;
    const double span = dur - std::max(4.5, 8 * beatSec);  // une queue dure au plus 2 mesures (ou 4,5 s)
    std::vector<double> rms((size_t)nb + 1, 0.0);
    for (int k = 0; k <= nb; ++k) {
        const long long i0 = (long long)std::llround(k * beatSec * a.rate);
        const long long i1 = std::min<long long>(a.frames(), (long long)std::llround((k + 1) * beatSec * a.rate));
        double e = 0;
        for (long long i = i0; i < i1; ++i) {
            const double v = 0.5 * ((double)a.L[(size_t)i] + a.R[(size_t)i]);
            e += v * v;
        }
        rms[(size_t)k] = i1 > i0 ? std::sqrt(e / (double)(i1 - i0)) : 0;
    }
    std::vector<double> body(rms.begin(), rms.begin() + nb);
    std::nth_element(body.begin(), body.begin() + nb / 2, body.end());
    const double med = body[(size_t)nb / 2];
    double maxF = 0;
    for (const auto& h : hits) maxF = std::max(maxF, h.force);
    if (med <= 0 || maxF <= 0) return -1;
    auto strongIn = [&](int k, double minForce) {
        for (const auto& h : hits)
            if (h.time >= k * beatSec - 0.03 && h.time < (k + 1) * beatSec - 0.03 && h.force >= minForce * maxF) return true;
        return false;
    };
    // le dernier temps (même incomplet) doit déjà être presque éteint
    const int last = rms[(size_t)nb] > 0 && dur - nb * beatSec > 0.25 * beatSec ? nb : nb - 1;
    if (rms[(size_t)last] > 0.25 * med) return -1;
    int T = last + 1;
    for (int k = last; k >= 0 && k * beatSec >= span; --k) {
        const bool quiet = rms[(size_t)k] < 0.6 * med && !strongIn(k, 0.35);
        const bool fading = k == last || rms[(size_t)k] >= 0.8 * rms[(size_t)k + 1];
        if (quiet && fading) T = k;
        else break;
    }
    if (T > last) return -1;
    // début de la queue sur la barre de mesure juste avant, si entre les deux le son ne fait que s'éteindre
    // (aucun vrai coup) ; sinon la mesure commencée est jouée jusqu'au bout
    const int down = T / 4 * 4;
    bool onlyFading = down >= 4;
    auto finalHit = [&](int k) {  // le coup final, pile sur le « 1 » qui suit la dernière mesure
        for (const auto& h : hits)
            if (h.time >= k * beatSec - 0.03 && h.time < (k + 1) * beatSec - 0.03 && h.force >= 0.35 * maxF &&
                std::abs(h.time - k * beatSec) > 0.04)
                return false;
        return true;
    };
    for (int k = down; k < T && onlyFading; ++k)
        onlyFading = (k == down ? finalHit(k) : !strongIn(k, 0.35)) && rms[(size_t)k] >= 0.8 * rms[(size_t)k + 1] &&
                     (k == down || rms[(size_t)k] <= 1.1 * rms[(size_t)k - 1]);
    if (onlyFading) T = down;
    // le coup final (cymbale sur le « 1 » après la dernière mesure) suivi de sa queue : il n'entre pas dans la boucle
    if (T >= 1 && (T - 1) * beatSec >= span && strongIn(T - 1, 0.2) && rms[(size_t)T - 1] >= rms[(size_t)T]) {
        bool onOne = false;
        for (const auto& h : hits)
            if (std::abs(h.time - (T - 1) * beatSec) < 0.04 && h.force >= 0.2 * maxF) onOne = true;
        if (onOne && (T - 1) % 4 == 0) T -= 1;
    }
    return T;
}

// La fin du fichier s'éteint (réverbération, cymbale qui sonne), sans plus aucun vrai coup : il y a une queue,
// quel que soit le tempo.
static bool endsWithTail(const Audio& a, const std::vector<Hit>& hits) {
    const int w = std::max(1, a.rate / 4), nw = a.frames() / w;
    if (nw < 16) return false;
    std::vector<double> rms((size_t)nw);
    for (int k = 0; k < nw; ++k) {
        double e = 0;
        for (int i = k * w; i < (k + 1) * w; ++i) {
            const double v = 0.5 * ((double)a.L[(size_t)i] + a.R[(size_t)i]);
            e += v * v;
        }
        rms[(size_t)k] = std::sqrt(e / w);
    }
    std::vector<double> m = rms;
    std::nth_element(m.begin(), m.begin() + nw / 2, m.end());
    const double med = m[(size_t)nw / 2];
    double maxF = 0;
    for (const auto& h : hits) maxF = std::max(maxF, h.force);
    const double end = a.seconds() - 0.25;
    for (const auto& h : hits)
        if (h.time >= end && h.force >= 0.35 * maxF) return false;
    return med > 0 && rms[(size_t)nw - 1] < 0.2 * med && rms[(size_t)nw - 1] <= rms[(size_t)nw - 2] * 1.1;
}

// Part des coups qui tombent sur une grille de doubles croches à ce tempo (le meilleur calage possible).
static double hitsFit(const std::vector<Hit>& hits, double bpm) {
    if (hits.size() < 4 || bpm <= 0) return 0;
    const double d = 15.0 / bpm;
    double best = 0;
    for (int p = 0; p < 48; ++p) {
        const double ph = hits.front().time + (p - 24) * d / 48;
        double sum = 0;
        for (const auto& h : hits) {
            const double x = (h.time - ph) / d, r = (x - std::round(x)) * d;
            sum += std::exp(-0.5 * (r / 0.008) * (r / 0.008));
        }
        best = std::max(best, sum / hits.size());
    }
    return best;
}

// Tempo « rond » le plus proche : entier, ou entier en noires quand la pulsation est une noire pointée (6/8 réglé
// à 127 dans le logiciel de l'auteur → pulsation 84,667, pas 85).
static double studioTempo(double bpm) {
    const double r1 = std::round(bpm), r2 = std::round(bpm * 1.5) / 1.5;
    return std::abs(r2 - bpm) < std::abs(r1 - bpm) - 1e-9 && std::abs(r2 - bpm) < 0.04 ? r2 : r1;
}

// Le son continue jusqu'à la dernière milliseconde (comme au milieu de la boucle) : le fichier est la boucle exacte.
static bool soundsToTheEnd(const Audio& a) {
    const int n = a.frames(), nEnd = std::min(n, a.rate * 3 / 100);
    if (nEnd <= 0) return false;
    double all = 0, end = 0;
    for (int i = 0; i < n; ++i) {
        const double v = 0.5 * (a.L[(size_t)i] + a.R[(size_t)i]);
        all += v * v;
        if (i >= n - nEnd) end += v * v;
    }
    return std::sqrt(end / nEnd) > 0.15 * std::sqrt(all / n);
}

Tempo detectTempo(const Audio& a, const Analysis& an, const std::vector<Hit>& hits, const std::string& filename) {
    const double dur = a.seconds();
    const bool hasTail = endsWithTail(a, hits);
    auto finish = [&](Tempo t) {
        // une queue à la fin fausse la mesure par la durée : le tempo rond voisin sur lequel les coups tombent le
        // mieux (la queue sera coupée ensuite)
        if (hasTail && t.bpm > 0 && (t.source == tempo_source::Length || t.source == tempo_source::Analysis)) {
            double best = t.bpm, bestFit = hitsFit(hits, t.bpm) - 0.005;
            for (double R = std::ceil(t.bpm * 0.97); R <= t.bpm * 1.03 + 1e-9; R += 1) {
                const double f = hitsFit(hits, R);
                if (f > bestFit + 1e-9) { bestFit = f; best = R; }
            }
            if (best != t.bpm) { t.bpm = best; t.beats = 0; }
        }
        if (t.source == tempo_source::Length || t.source == tempo_source::Analysis) {
            if (backbeatTooFast(t.bpm, hits)) {
                t.bpm /= 2;
                t.beats = (t.beats % 2 == 0) ? t.beats / 2 : 0;
            }
        }
        // Longueur musicale de la boucle (nombre entier de temps) : elle est
        // toujours fixée quand le tempo est connu, pour que la boucle tourne sans
        // trou ni décalage, même si le fichier dure un peu plus ou un peu moins.
        bool tail = false;
        if (dur > 0 && t.bpm > 0 && t.beats == 0) {
            const double b = dur * t.bpm / 60, rb = std::round(b);
            // une queue après des mesures entières : la boucle s'arrête sur la dernière mesure
            const double T = tailStartBeat(a, hits, t.bpm);
            const int Tb = T > 0 ? (int)std::ceil(T / 4 - 1e-9) * 4 : 0;
            // après des mesures entières, plus aucun vrai coup : ce qui dépasse n'est qu'une queue (réverbération
            // qui s'éteint) → la boucle fait ces mesures-là, pile
            auto onlyTailAfter = [&](double beatsEnd) {
                const double at = beatsEnd * 60.0 / t.bpm - 0.03;
                double maxF = 0, after = 0;
                for (const auto& h : hits) {
                    maxF = std::max(maxF, h.force);
                    if (h.time >= at) after = std::max(after, h.force);
                }
                return maxF > 0 && after < 0.3 * maxF;
            };
            if (Tb >= 4 && Tb < rb - 0.5) {
                t.beats = Tb;
                tail = true;
            } else if (rb >= 1 && std::abs(b - rb) < 0.08) {
                t.beats = (int)rb;  // fichier coupé pile (à moins d'un douzième de temps près)
                // … mais une queue de quelques temps pile après des mesures entières (longue loop + réverbération) :
                // la boucle s'arrête sur la dernière mesure, sinon elle repartirait au milieu d'une mesure
                const int whole = (int)rb / 4 * 4;
                if (rb >= 8 && (int)rb % 4 != 0 && (int)rb % 3 != 0 && whole >= 4 && onlyTailAfter(whole)) t.beats = whole;
            } else if (b >= 3.5) {
                const double bars = std::round(b / 4) * 4, whole = std::floor(b / 4) * 4;
                if (bars >= 4 && std::abs(b - bars) <= 1.0) t.beats = (int)bars;   // presque des mesures entières
                else if (whole >= 4 && b - whole <= 2.5) t.beats = (int)whole;      // + une fin qui dépasse
                else if (whole >= 4 && b - whole <= 8 && onlyTailAfter(whole)) t.beats = (int)whole;  // + une longue queue
                else t.beats = (int)std::max(1.0, rb);                              // sinon : temps entiers
            } else {
                t.beats = (int)std::max(1.0, rb);  // loop très courte
            }
        }
        // Précision : si la loop est une vraie boucle (de la musique jusqu'au bout
        // du fichier), c'est la longueur du fichier qui fait foi. On ajuste le tempo
        // (au plus 1,5 %) pour que la boucle tombe pile, sans rien couper ni ajouter :
        // pas de « dandinement » à chaque tour.
        if (t.source != tempo_source::File && !a.lengthUncertain && dur > 0 && t.bpm > 0 && t.beats > 0) {
            const double musical = t.beats * 60.0 / t.bpm;  // secondes
            const double exact = 60.0 * t.beats / dur;
            const double gap = dur - musical;
            const bool silence = gap > 0 && (tail || hasTail || silentAfter(a, (long long)std::llround(musical * a.rate)));
            // (un tempo écrit dans le nom : on ne le bouge que si les coups tombent mieux sur l'autre)
            // (et jamais quand les coups tombent nettement mieux sur le tempo trouvé : le fichier a une fin qui dépasse)
            const double fitExact = hitsFit(hits, exact), fitNow = hitsFit(hits, t.bpm);
            const bool ok = t.source != tempo_source::Name ? fitExact >= fitNow - 0.02 : fitExact >= fitNow - 0.01;
            if (std::abs(gap) * a.rate > 2 && !silence && ok && std::abs(exact - t.bpm) / t.bpm < 0.015)
                t.bpm = std::round(exact * 1000) / 1000;
        }
        if (t.beats > 0 && t.beats % 4 == 0) t.bars = t.beats / 4;
        for (double alt : {t.bpm / 2, t.bpm * 2})
            if (alt >= 45 && alt <= 230) t.alternatives.push_back(std::round(alt * 100) / 100);
        return t;
    };
    auto make = [](double bpm, int beats, const char* src, double conf) {
        Tempo t;
        t.bpm = bpm; t.beats = beats; t.source = src; t.confidence = conf;
        return t;
    };

    // 1. tempo écrit dans le fichier
    if (a.metaBPM > 0) return finish(make(a.metaBPM, a.metaBeats, tempo_source::File, 1));
    // 2. tempo écrit dans le nom (« Groove_96bpm.wav »)
    bool strong = false;
    const double nameBPM = tempoFromFilename(filename, strong);
    if (strong) return finish(make(nameBPM, 0, tempo_source::Name, 0.95));

    // il faut au moins 3 coups pour mesurer un tempo
    if (an.onsets.size() < 3) {
        if (nameBPM > 0) return finish(make(nameBPM, 0, tempo_source::Name, 0.6));
        return Tempo{};
    }
    const TempoScorer ts(an.flux, a.rate);
    // 3. meilleur tempo d'après les coups seuls
    double best = 0, bestS = -1;
    std::vector<double> all;
    for (double b = kMinBPM; b <= kMaxBPM + 1e-9; b += 0.05) {
        double s = ts.score(b) * prior(b);
        all.push_back(s);
        if (s > bestS) { best = b; bestS = s; }
    }
    double conf = 0;
    if (!all.empty() && bestS > 0) {
        std::vector<double> sorted = all;
        std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
        conf = clamp01((bestS - sorted[sorted.size() / 2]) / bestS);
    }

    // 4. la durée : une loop bien coupée dure un nombre entier de temps
    if (dur > 0.5) {
        double candBPM = 0, candS = -1;
        int candBeats = 0;
        for (int beats : {1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64, 96, 128, 192, 256, 384, 512}) {
            double b = 60.0 * beats / dur;
            if (b < kMinBPM || b > kMaxBPM) continue;
            double s = ts.score(b) * prior(b);
            if (s > candS) { candBPM = b; candS = s; candBeats = beats; }
        }
        // nombre seul dans le nom, qui tombe pile sur la durée
        if (nameBPM > 0) {
            double beats = dur * nameBPM / 60, rb = std::round(beats);
            if (rb >= 1 && std::abs(beats - rb) < 0.01 * rb)
                return finish(make(nameBPM, (int)rb, tempo_source::Name, 0.9));
        }
        if (candBPM > 0 && (bestS <= 0 || candS >= 0.7 * bestS)) {
            // presque toutes les loops sont faites à un tempo entier : quelques
            // millisecondes en trop dans le fichier ne doivent pas donner 87,82 au lieu de 88
            double bpm = candBPM, r = studioTempo(bpm);
            // … mais si le son va jusqu'au bout du fichier (vraie boucle, pas une queue qui s'éteint ni du silence),
            // c'est la longueur exacte qui compte : arrondi, la boucle tournerait trop tôt ou trop tard à chaque tour
            // L'arrondi ne doit jamais changer la boucle de plus de 30 ms (sinon elle reviendrait trop tôt ou trop tard
            // à chaque tour), et jamais quand le fichier a déjà été coupé pile sur ses mesures (calage) ou quand le
            // son va jusqu'au bout : la longueur est alors la boucle exacte.
            const double diffSec = std::abs(60.0 * candBeats / r - dur);
            const bool cut = a.alignLen > 0 && std::abs(a.frames() - a.alignLen) <= 1;
            // les coups tranchent aussi : à 81,85 coupé pile, ils tombent mieux sur 81,85 que sur 82 (l'écart
            // grandit à chaque mesure) ; avec quelques ms de trop dans un fichier à 82, c'est l'inverse
            const bool hitsSayExact = diffSec > 0.004 && hitsFit(hits, candBPM) > hitsFit(hits, r) + 0.03;
            // fichier plus long que des mesures entières, avec une queue qui s'éteint à la fin : le vrai tempo est un
            // peu plus rapide que celui de la durée (la queue sera coupée), jamais un tempo bizarre qui étalerait la
            // queue sur toute la boucle. Les coups tranchent entre les tempos ronds possibles.
            if (diffSec > 0.03 && !cut && tailStartBeat(a, hits, candBPM) > 0) {
                double bestR = 0, bestFit = hitsFit(hits, candBPM) + 0.03;
                for (double R = std::floor(candBPM); R <= candBPM * 1.05 + 1e-9; R += 1) {
                    if (R < candBPM - 0.5) continue;
                    const double f = hitsFit(hits, R);
                    if (f > bestFit && tailStartBeat(a, hits, R) > 0) { bestFit = f; bestR = R; }
                }
                if (bestR > 0) return finish(make(bestR, 0, tempo_source::Length, clamp01(0.6 + 0.4 * conf)));
            }
            const bool exact = diffSec > 0.004 && (cut || soundsToTheEnd(a) || diffSec > 0.03 || hitsSayExact);
            bpm = exact ? bpm : std::abs(bpm - r) / bpm < 0.006 ? r : std::round(bpm * 100) / 100;
            double c = 0.6 + 0.4 * conf;
            if (bestS > 0 && std::abs(candBPM - best) / best < 0.02) c = std::max(c, 0.9);  // d'accord
            return finish(make(bpm, candBeats, tempo_source::Length, clamp01(c)));
        }
    }
    if (bestS <= 0) return Tempo{};
    // 5. coups seuls (loop mal coupée)
    double bpm = std::round(best * 10) / 10, r = studioTempo(best);
    if (std::abs(bpm - r) <= std::max(0.3, 0.006 * bpm)) bpm = r;
    return finish(make(bpm, 0, tempo_source::Analysis, conf * 0.8));
}

}  // namespace detail
}  // namespace africanloops
