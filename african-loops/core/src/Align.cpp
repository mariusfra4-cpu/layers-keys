// Calage d'une loop sur le temps (éditeur « Modifier une loop ») :
// le logiciel trouve lui-même le vrai premier temps, le tempo exact et la longueur.
//
// 1. Le décompte aux baguettes et le silence du début sont écartés, puis la loop est analysée une seule fois
//    (coups, grosse caisse, tempo).
// 2. Plusieurs débuts possibles sont essayés (les coups francs du début, surtout la grosse caisse), avec le tempo
//    trouvé et ceux que donne la longueur du fichier (une loop bien coupée dure un nombre entier de mesures).
// 3. Pour chaque essai, la grille (doubles croches) est ajustée sur les coups par moindres carrés : début et tempo
//    au dixième de milliseconde près. On garde l'essai où les coups tombent le mieux sur la grille, la grosse caisse
//    sur les temps, et le début sur un coup fort.
#include "AfricanLoops/AfricanLoops.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace africanloops {

namespace {

struct Onset {
    double t;     // secondes (depuis le début du fichier)
    double w;     // force (0..1)
    bool kick;
};

double gauss(double d, double sigma) { return std::exp(-0.5 * (d / sigma) * (d / sigma)); }

// part des coups qui tombent sur la grille (pas = « step » secondes) à partir de s, dans [s - 0.03, s + len]
double onGrid(const std::vector<Onset>& on, double s, double step, double len, bool kicksOnly, double sigma = 0.012) {
    double sum = 0, tot = 0;
    for (const auto& o : on) {
        if (kicksOnly && !o.kick) continue;
        if (o.t < s - 0.03 || o.t > s + len) continue;
        const double k = std::round((o.t - s) / step), d = o.t - (s + k * step);
        sum += o.w * gauss(d, sigma);
        tot += o.w;
    }
    return tot > 0 ? sum / tot : 0;
}

// grille ajustée sur les coups (moindres carrés pondérés) : t ≈ s + k·d
void refine(const std::vector<Onset>& on, double& s, double& d, double len) {
    for (int it = 0; it < 3; ++it) {
        double sw = 0, sk = 0, st = 0, skk = 0, skt = 0;
        for (const auto& o : on) {
            if (o.w < 0.12 || o.t < s - 0.03 || o.t > s + len) continue;
            const double k = std::round((o.t - s) / d), r = o.t - (s + k * d);
            if (std::abs(r) > 0.3 * d) continue;
            const double w = o.w * (o.kick ? 2.0 : 1.0);
            sw += w; sk += w * k; st += w * o.t; skk += w * k * k; skt += w * k * o.t;
        }
        const double den = sw * skk - sk * sk;
        if (sw <= 0 || std::abs(den) < 1e-9) return;
        const double nd = (sw * skt - sk * st) / den, ns = (st - nd * sk) / sw;
        if (std::abs(nd / d - 1) > 0.03 || std::abs(ns - s) > 0.03) return;  // pas de saut : seulement un réglage fin
        d = nd;
        s = ns;
    }
}

// Début exact de l'attaque autour de s (± 12 ms) : là où le son monte vraiment, juste avant le coup.
double attack(const Audio& a, double s) {
    const long long n = a.frames(), c = (long long)std::llround(s * a.rate), w = a.rate * 12 / 1000;
    const long long lo = std::max(0LL, c - w), hi = std::min(n - 1, c + w + a.rate * 30 / 1000);
    if (hi <= lo) return s;
    auto v = [&](long long i) { return 0.5f * std::abs(a.L[(size_t)i] + a.R[(size_t)i]); };
    float m = 0;
    for (long long i = lo; i <= hi; ++i) m = std::max(m, v(i));
    if (m <= 0) return s;
    long long i = lo;
    while (i < hi && v(i) < 0.2f * m) ++i;           // le coup
    const long long stop = std::max(lo, i - a.rate * 3 / 1000);
    while (i > stop && v(i - 1) > 0.02f * m) --i;    // le tout début de sa montée
    const double t = (double)i / a.rate;
    return std::abs(t - s) <= 0.012 ? t : s;
}

}  // namespace

GridFit fitGrid(const Audio& a, const std::string& filename, bool trimCount) {
    GridFit g;
    if (a.frames() == 0 || a.rate <= 0) return g;
    const double dur = a.seconds();
    // 1. décompte aux baguettes, puis silence du début (au-dessous de -40 dB du plus fort)
    const int c = trimCount ? countInLength(a) : 0;
    g.countIn = (double)c / a.rate;
    float peak = 0;
    for (size_t i = 0; i < a.L.size(); ++i) peak = std::max(peak, 0.5f * std::abs(a.L[i] + a.R[i]));
    size_t first = (size_t)c;
    while (first < a.L.size() && 0.5f * std::abs(a.L[first] + a.R[first]) < peak * 0.01f) ++first;
    const size_t from = (size_t)std::max<long long>((long long)c, (long long)first - a.rate / 200);  // 5 ms avant le son
    const double off = (double)from / a.rate;
    Audio rest;
    rest.rate = a.rate;
    rest.metaBPM = a.metaBPM;
    rest.metaBeats = a.metaBeats;
    rest.L.assign(a.L.begin() + (long)std::min(from, a.L.size()), a.L.end());
    rest.R.assign(a.R.begin() + (long)std::min(from, a.R.size()), a.R.end());
    if (rest.frames() < a.rate / 10) return g;
    const LoopInfo info = analyse(rest, filename);
    // 2. les coups (force relative), et la grosse caisse
    std::vector<Onset> on;
    double maxF = 1e-9;
    for (const auto& h : info.hits) maxF = std::max(maxF, h.force);
    for (const auto& h : info.hits) {
        Onset o{h.time + off, h.force / maxF, false};
        for (const auto& k : h.kinds)
            if (k == perc::Kick) o.kick = true;
        on.push_back(o);
        g.hits.push_back(o.t);
    }
    // mesure reconnue : 4/4, 3/4 ou 6/8. Tout est compté en noires (3 par mesure en 3/4 et en 6/8).
    const bool odd = info.meter != 0;
    const int QB = odd ? 3 : 4;
    const double toQ = !odd ? 1.0 : info.beatsPerBar == 2 ? 1.5 : info.beatsPerBar == 6 ? 0.5 : 1.0;
    const double pulseQ = info.meter == 2 ? 1.5 : 1.0;  // temps de la grosse caisse, en noires (6/8 : noire pointée)
    g.meter = info.meter;
    g.barQuarters = QB;
    double bpm0 = info.tempo.bpm * toQ;
    const bool sure = info.tempo.source == tempo_source::File || info.tempo.source == tempo_source::Name;
    if (on.empty()) {
        g.start = off;
        g.bpm = bpm0 > 0 ? bpm0 : 120;
        g.bars = 1;
        return g;
    }
    // enveloppe (10 ms) : pour reconnaître une queue de réverbération après les N mesures
    const int ehop = std::max(1, a.rate / 100);
    std::vector<float> envl((size_t)(a.frames() / ehop + 1), 0.f);
    for (int i = 0; i < a.frames(); ++i) {
        auto& e = envl[(size_t)(i / ehop)];
        e = std::max(e, 0.5f * std::abs(a.L[(size_t)i] + a.R[(size_t)i]));
    }
    float envPeak = 0;
    for (float v : envl) envPeak = std::max(envPeak, v);
    // ce qui suit la fin (secondes) n'est qu'une queue : plus faible, et qui s'éteint
    auto tailLike = [&](double from) {
        const size_t f0 = (size_t)std::max(3.0, (from + 0.03) * 100), f1 = envl.size();
        for (size_t f = f0; f < f1; ++f) {
            const float before = std::min({envl[f - 1], envl[f - 2], envl[f - 3]});
            if (envl[f] > 0.15f * envPeak && envl[f] > 1.8f * before) return false;  // un nouveau coup
        }
        return true;
    };
    // 3. débuts possibles : le début du son, et les coups francs juste après (au plus un temps plus loin :
    //    une levée ne dure pas plus longtemps)
    const double q0 = bpm0 > 0 ? 60.0 / bpm0 : 0.6;
    const double window = std::min(std::max(0.3, (dur - off) * 0.4), pulseQ * q0 + 0.06);
    std::vector<double> starts{off};
    {
        std::vector<Onset> early;
        for (const auto& o : on)
            if (o.t >= off - 0.005 && o.t <= off + window) early.push_back(o);
        std::sort(early.begin(), early.end(), [](const Onset& x, const Onset& y) {
            return x.w * (x.kick ? 1.6 : 1.0) > y.w * (y.kick ? 1.6 : 1.0);
        });
        for (size_t i = 0; i < early.size() && i < 8; ++i) starts.push_back(early[i].t);
        for (const auto& o : on)  // le premier coup franc
            if (o.t >= off - 0.005 && o.w > 0.25) {
                if (o.t <= off + window) starts.push_back(o.t);
                break;
            }
    }
    // 4. tempos possibles : celui de l'analyse, et ceux que donne la longueur (proches de celui-là)
    auto tempos = [&](double s) {
        std::vector<double> t;
        if (bpm0 > 0) t.push_back(bpm0);
        for (int bars : {1, 2, 4, 8, 16, 32}) {
            const double b = bars * QB * 60.0 / (dur - s);
            if (b < 50 || b > 220) continue;
            if (bpm0 <= 0 || (!sure && std::abs(b / bpm0 - 1) < 0.06)) t.push_back(b);
        }
        if (t.empty()) t.push_back(120);
        return t;
    };
    // 5. chaque essai est ajusté puis noté
    double maxKick = 0;
    for (const auto& o : on)
        if (o.kick) maxKick = std::max(maxKick, o.w);
    double best = -1e9;
    for (double s0 : starts) {
        for (double b0 : tempos(s0)) {
            double s = s0, d = 60.0 / b0 / 4;  // doubles croches
            const double len = std::min(dur - s0, 8 * 16 * d);
            if (!sure) {
                refine(on, s, d, len);
                // swing / ternaire : la grille en triolets s'ajuste mieux (sinon le tempo glisse)
                const double d3 = 4 * d / 3;
                if (onGrid(on, s, d3, len, false) > onGrid(on, s, d, len, false) + 0.05) {
                    double s3 = s0, t3 = 4 * (60.0 / b0 / 4) / 3;
                    refine(on, s3, t3, len);
                    s = s3;
                    d = t3 * 3 / 4;
                }
            }
            const double bpm = 60.0 / (d * 4), quarter = 4 * d, beat = pulseQ * quarter, bar = QB * quarter;
            // coups sur la grille (droite ou ternaire : le meilleur des deux)
            const double grid = std::max(onGrid(on, s, d, len, false), onGrid(on, s, quarter / 3, len, false));
            // grosse caisse sur les temps, et sur le premier temps des mesures
            const double kickBeat = onGrid(on, s, beat, len, true, 0.018);
            const double kickBar = onGrid(on, s, bar, len, true, 0.02);
            // le début tombe sur un coup fort (de préférence la grosse caisse)
            double startHit = 0;
            for (const auto& o : on)
                if (std::abs(o.t - s) < 0.02) startHit = std::max(startHit, o.w * (o.kick ? 1.0 : 0.6));
            // une loop bien coupée finit pile sur une mesure (ou ne dépasse que de sa réverbération)
            const double nb = (dur - s) / bar;
            double lenFit = 0;
            for (int n : {1, 2, 4, 8, 16, 32}) {
                lenFit = std::max(lenFit, gauss((dur - s) - n * bar, 0.02));  // pile N mesures (à 20 ms près)
                if (lenFit < 0.7 && nb > n && nb - n < 0.75 && tailLike(s + n * bar)) lenFit = 0.7;
            }
            // accord avec le tempo trouvé par l'analyse (et préférence pour les tempos entiers)
            const double agree = bpm0 > 0 ? gauss(bpm / bpm0 - 1, 0.01) : 0.5;
            const double shift = std::max(0.0, s - off - 0.02) / std::max(0.2, quarter);
            const double score = grid + 0.35 * kickBeat + (maxKick > 0 ? 0.2 * kickBar : 0) + 0.3 * startHit + 0.3 * lenFit +
                                 0.15 * agree - 0.5 * shift;
            if (score > best) {
                best = score;
                g.start = s;
                g.bpm = bpm;
                g.onGrid = grid;
            }
        }
    }
    g.start = attack(a, std::max(0.0, g.start));
    // fichier coupé pile sur N mesures à partir du premier temps : c'est la longueur qui donne le tempo exact
    // (seulement si le son va jusqu'au bout : pas de silence ni de queue qui s'éteint à la fin)
    bool fullEnd = false;
    {
        double all = 0, end = 0;
        const int nEnd = std::min(a.frames(), a.rate * 3 / 100);
        for (int i = 0; i < a.frames(); ++i) {
            const double v = 0.5 * (a.L[(size_t)i] + a.R[(size_t)i]);
            all += v * v;
            if (i >= a.frames() - nEnd) end += v * v;
        }
        fullEnd = nEnd > 0 && std::sqrt(end / nEnd) > 0.15 * std::sqrt(all / a.frames());
    }
    if (!sure && fullEnd)
        for (int n : {1, 2, 4, 8, 16, 32}) {
            const double b = n * QB * 60.0 / (dur - g.start);
            if (std::abs(b / g.bpm - 1) < 0.004) {
                // seulement si les coups tombent au moins aussi bien sur cette grille-là, jusqu'au bout
                const double span = dur - g.start;
                if (onGrid(on, g.start, 15.0 / b, span, false) >= onGrid(on, g.start, 15.0 / g.bpm, span, false) - 0.005) g.bpm = b;
                break;
            }
        }
    // tempos de studio : nombres entiers, sinon demis (si la grille n'en souffre pas)
    bool rounded = false;
    {
        const double d = 60.0 / g.bpm / 4;
        g.onGrid = onGrid(on, g.start, d, std::min(dur - g.start, 8 * 16 * d), false);
    }
    for (double r : {std::round(g.bpm), std::round(g.bpm * 2) / 2}) {
        if (rounded || std::abs(g.bpm - r) >= (r == std::round(g.bpm) ? 0.15 : 0.06)) continue;
        // l'arrondi ne doit jamais décaler la boucle de plus de 8 ms par tour (sinon elle ne boucle plus sur le temps)
        {
            const double barR = QB * 60.0 / r, span = dur - g.start;
            int nBars = 1;
            for (int n : {16, 8, 4, 2, 1})
                if (n * barR <= span + std::max(0.03, 0.02 * barR)) { nBars = n; break; }
            if (nBars * QB * std::abs(60.0 / r - 60.0 / g.bpm) > 0.008) continue;
        }
        const double d = 60.0 / r / 4;
        if (onGrid(on, g.start, d, std::min(dur - g.start, 8 * 16 * d), false) >= g.onGrid - 0.02) {
            g.bpm = r;
            rounded = true;
        }
    }
    if (!rounded) g.bpm = std::round(g.bpm * 100) / 100;
    // 6. longueur : le plus grand nombre de mesures (1, 2, 4, 8, 16) qui tient dans le son
    const double bar = QB * 60.0 / g.bpm, avail = dur - g.start;
    g.bars = 1;
    for (int n : {16, 8, 4, 2, 1})
        if (n * bar <= avail + std::max(0.03, 0.02 * bar)) {
            g.bars = n;
            break;
        }
    g.confidence = std::clamp(g.onGrid, 0.0, 1.0);
    return g;
}

namespace {
thread_local bool tHint = false;
thread_local int tHintShift = 0, tHintLen = 0;

bool rotate(Audio& a, int s, int len, bool wrap = true) {
    const int n = a.frames();
    if (s < 0 || s + len > n + a.rate / 40 || len < a.rate / 4) return false;  // (quelques ms de moins : la fin du fichier)
    len = std::min(len, n - s);
    Audio out = a;
    out.L.assign(a.L.begin() + s, a.L.begin() + s + len);
    out.R.assign(a.R.begin() + s, a.R.begin() + s + len);
    // la levée (ou le silence) avant le temps 1 : à la fin de la boucle, juste avant le retour au temps 1
    for (int j = 0; wrap && j < s; ++j) {
        out.L[(size_t)(len - s + j)] += a.L[(size_t)j];
        out.R[(size_t)(len - s + j)] += a.R[(size_t)j];
    }
    // ce qui dépasse après les N mesures (queue de réverb) : repart sur le début
    for (int j = s + len; wrap && j < n && j - s - len < len; ++j) {
        out.L[(size_t)(j - s - len)] += a.L[(size_t)j];
        out.R[(size_t)(j - s - len)] += a.R[(size_t)j];
    }
    out.alignShift = s;
    out.alignLen = len;
    a = std::move(out);
    return true;
}
}  // namespace

AlignHint::AlignHint(int shift, int len) { tHint = true; tHintShift = shift; tHintLen = len; }
AlignHint::~AlignHint() { tHint = false; }

bool alignToDownbeat(Audio& a) {
    if (tHint) {
        tHint = false;  // une seule fois : pour ce fichier-là
        return tHintShift > 0 && rotate(a, tHintShift, tHintLen, a.seconds() <= 40);
    }
    const int n = a.frames();
    if (n < a.rate || a.rate <= 0) return false;
    // morceau long (plus de 40 s, souvent un beat entier de plusieurs minutes) : le début suffit pour le calage
    const bool longTrack = a.seconds() > 40;
    GridFit g;
    if (longTrack) {
        Audio head;
        head.rate = a.rate;
        head.metaBPM = a.metaBPM;
        head.L.assign(a.L.begin(), a.L.begin() + std::min(n, a.rate * 30));
        head.R.assign(a.R.begin(), a.R.begin() + std::min(n, a.rate * 30));
        g = fitGrid(head, "", false);
        // tempo d'un morceau : rond (104,16 → 104) sinon le décalage grandit sur les minutes
        if (a.metaBPM > 0 && std::abs(a.metaBPM - g.bpm) < 1) g.bpm = a.metaBPM;
        else if (const double r = std::round(g.bpm * 2) / 2; std::abs(r - g.bpm) < 0.3) g.bpm = r;
    } else {
        g = fitGrid(a, "", false);
    }
    if (g.bpm <= 0 || g.bars <= 0 || g.onGrid < (longTrack ? 0.5 : 0.6)) return false;
    const double bar = g.barQuarters * 60.0 / g.bpm;
    if (g.start > (longTrack ? 1.0 : 0.5) * bar) return false;
    const double rest = a.seconds() - g.start;
    if (longTrack) {
        if (g.start < 0.008) return false;
        // on garde un nombre entier de mesures : le retour au début tombe aussi sur le temps
        const double want = std::floor(rest / bar + 0.02) * bar;
        if (want < 8 * bar) return false;
        // (la suite du morceau n'est pas une queue de réverb : rien n'est replié)
        return rotate(a, (int)std::lround(g.start * a.rate), (int)std::lround(want * a.rate), false);
    }
    // loop : N mesures pile à partir du premier temps. Ce qui dépasse doit n'être qu'une queue de réverbération
    // (plus faible, qui s'éteint) : elle est repliée sur le début. Sinon le silence fait partie du rythme.
    const double want = g.bars * bar, extra = rest - want;
    const double tol = std::max(0.012, 0.01 * bar);
    if (extra < -tol) return false;
    // quelques ms de trop sans décalage : repliées seulement si le tempo trouvé est un tempo de studio (entier ou
    // demi) — alors la longueur exacte est sûre ; sinon c'est la longueur du fichier qui fait foi
    const bool studio = std::abs(g.bpm * 2 - std::round(g.bpm * 2)) < 1e-6;
    if (extra <= tol) return (g.start >= 0.008 || (studio && extra > 0.004)) && rotate(a, (int)std::lround(g.start * a.rate), (int)std::lround(want * a.rate));
    if (extra > std::max(0.95 * bar, 1.6)) return false;
    // une queue : aucun nouveau coup après les N mesures (le son ne fait que s'éteindre)
    const int hop = std::max(1, a.rate / 100);
    std::vector<float> env((size_t)(n / hop + 1), 0.f);
    float peak = 0;
    for (int i = 0; i < n; ++i) {
        const float v = 0.5f * std::abs(a.L[(size_t)i] + a.R[(size_t)i]);
        env[(size_t)(i / hop)] = std::max(env[(size_t)(i / hop)], v);
        peak = std::max(peak, v);
    }
    const size_t from = (size_t)std::lround((g.start + want) * 100) + 3;
    for (size_t f = from; f < env.size(); ++f) {
        const float before = std::min({env[f - 1], env[f - 2], env[f - 3]});
        if (env[f] > 0.15f * peak && env[f] > 1.8f * before) {  // un vrai coup : pas une simple queue
            return false;
        }
    }
    return rotate(a, (int)std::lround(g.start * a.rate), (int)std::lround(want * a.rate));
}

}  // namespace africanloops
