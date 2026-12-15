// Mesure d'origine d'une loop : 4/4, 3/4 ou 6/8 (12/8 compté comme 6/8).
// Le logiciel la reconnaît tout seul et règle la signature dessus.
//
// Trois façons de compter un 6/8 existent dans les loops :
//   - au temps « pointé » (2 pulsations par mesure, chacune partagée en 3 croches) ;
//   - à la noire (comme Ableton : 3 noires par mesure, accents sur 1 et 2½) ;
//   - à la croche (6 temps rapides par mesure).
// On regarde donc comment les coups partagent le temps (en 2 ou en 3) et comment les
// coups forts (grosse caisse) regroupent les temps (par 3 ou par 4).
#include "Internal.h"

#include <algorithm>
#include <cmath>
#include <regex>

namespace africanloops::detail {

namespace {

// « 6/8 », « 6-8 », « 6_8 », « 12-8 », « 3-4 », « valse »… dans le nom ou le dossier (style)
int meterFromName(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    static const std::regex six(R"((^|[^0-9])(6|12) ?[/_\-. ] ?8([^0-9]|$))");
    static const std::regex three(R"((^|[^0-9])3 ?[/_\-. ] ?4([^0-9]|$))");
    if (std::regex_search(s, six) || s.find("ternaire") != std::string::npos || s.find("compound") != std::string::npos) return 2;
    if (std::regex_search(s, three) || s.find("valse") != std::string::npos || s.find("waltz") != std::string::npos) return 1;
    return 0;
}

bool isStrong(const Hit& h) {  // grosse caisse ou caisse claire (les coups qui marquent la mesure)
    for (const auto& k : h.kinds)
        if (k == perc::Kick || k == perc::Snare) return true;
    return false;
}

bool isLow(const Hit& h) {
    for (const auto& k : h.kinds)
        if (k == perc::Kick) return true;
    return false;
}

double near(double frac, double target, double tol) {
    double d = std::abs(frac - target);
    d = std::min(d, 1 - d);
    return d <= tol ? 1 : 0;
}

}  // namespace

void detectMeter(const std::vector<Hit>& all, const Tempo& t, const std::string& name, int& meter, int& beatsPerBar) {
    meter = 0;
    beatsPerBar = 4;
    const int named = meterFromName(name);
    const double bpm = t.bpm;
    const int B = t.beats;
    if (bpm <= 0 || all.size() < 4) {
        if (named == 1) meter = 1, beatsPerBar = 3;
        if (named == 2) meter = 2, beatsPerBar = (B > 0 && B % 3 == 0) ? 3 : 2;
        return;
    }
    // position de chaque coup, en temps ; décalage de la grille (la loop ne commence pas toujours pile)
    std::vector<Hit> kept;  // coups reconnus (les mêmes que ceux gardés dans la bibliothèque)
    for (const auto& h : all)
        if (!h.kinds.empty()) kept.push_back(h);
    const auto& hits = kept;
    std::vector<double> u;
    std::vector<double> w;
    double total = 0;
    for (const auto& h : hits) {
        u.push_back(h.time * bpm / 60);
        w.push_back(1.0);  // chaque coup compte pareil (la bibliothèque ne garde pas la force)
        total += w.back();
    }
    // (les coups forts comptent plus : la grosse caisse marque le temps, pas le charleston ;
    //  les loops sont calées sur leur premier temps : un décalage doit être nettement meilleur)
    double phase = 0, bestOn = -1;
    for (int i = 0; i < 48; ++i) {
        const double ph = i / 48.0;
        double on = 0;
        for (size_t k = 0; k < u.size(); ++k) {
            double f = u[k] - ph;
            const double strength = isLow(hits[k]) ? 3 : isStrong(hits[k]) ? 2 : 1;
            on += strength * near(f - std::floor(f), 0, 0.06);
        }
        on *= 1 - 0.3 * std::min(ph, 1 - ph);
        if (on > bestOn) bestOn = on, phase = ph;
    }
    if (phase > 0.5) phase -= 1;
    // partage du temps : en 2 (croches, doubles-croches) ou en 3 (triolets)
    double on = 0, half = 0, quarter = 0, t1 = 0, t2 = 0;
    for (size_t k = 0; k < u.size(); ++k) {
        double f = u[k] - phase;
        f -= std::floor(f);
        on += w[k] * near(f, 0, 0.05);
        half += w[k] * near(f, 0.5, 0.05);
        quarter += w[k] * (near(f, 0.25, 0.04) + near(f, 0.75, 0.04));
        t1 += w[k] * near(f, 1.0 / 3, 0.05);
        t2 += w[k] * near(f, 2.0 / 3, 0.05);
    }
    const double duple = half + 0.5 * quarter;
    const bool ternary = t1 > 0.25 * on && t2 > 0.25 * on && (t1 + t2) > 1.6 * duple + 0.05 * total;

    // regroupement des temps forts (grosse caisse ; sinon tous les coups) : par 3 ou par 4
    auto groupScore = [&](int g, bool lowOnly) {
        // (sans tenir compte du nombre de temps du fichier : une queue de réverbération le fausse souvent)
        double first = 0, all = 0;
        for (size_t k = 0; k < u.size(); ++k) {
            if (lowOnly && !isLow(hits[k])) continue;
            const double x = u[k] - phase;
            const double r = std::round(x);
            if (std::abs(x - r) > 0.08) continue;
            const long long beat = ((long long)r % g + g) % g;
            all += w[k];
            if (beat == 0) first += w[k];
        }
        return all > 0 ? first / all * g : 0.0;  // 1 = pas d'accent ; g = tous les coups forts sur le 1
    };
    bool lowOnly = false;
    for (const auto& h : hits)
        if (isLow(h)) lowOnly = true;
    const double g3 = groupScore(3, lowOnly), g4 = std::max(groupScore(4, lowOnly), groupScore(2, lowOnly));

    if (ternary) {
        meter = 2;  // temps pointés partagés en 3 : 6/8 (ou 12/8)
        beatsPerBar = (B > 0 && B % 2 != 0 && B % 3 == 0) ? 3 : 2;  // 2 pulsations par mesure
        return;
    }
    const bool byThree = B > 0 && B % 3 == 0 && ((g3 > 1.25 * g4 && g3 > 1.4) || (named != 0 && g3 >= g4 * 0.9) || (B % 4 != 0 && B % 2 != 0 && g3 >= 0.95 * g4 && g3 > 1.1));
    if (byThree) {
        // 3 noires par mesure : 3/4 (accents 1-2-3) ou 6/8 compté à la noire (accents 1 et 2½)
        double atHalf = 0, atBeats = 0;
        for (size_t k = 0; k < u.size(); ++k) {
            if (!isStrong(hits[k])) continue;
            double x = std::fmod(u[k] - phase, 3.0);
            if (x < 0) x += 3;
            if (std::abs(x - 1.5) < 0.08) atHalf += w[k];
            if (std::abs(x - 1) < 0.08 || std::abs(x - 2) < 0.08) atBeats += w[k];
        }
        if (named == 2 || (atHalf > 0 && atHalf >= atBeats)) {
            meter = 2;
            beatsPerBar = 3;
        } else if (bpm >= 150 && named != 1) {
            meter = 2;  // temps = croche : 6 croches par mesure
            beatsPerBar = B % 6 == 0 ? 6 : 3;
        } else {
            meter = 1;
            beatsPerBar = 3;
        }
        return;
    }
    // le nom dit 6/8 ou 3/4 mais le son n'a rien montré de clair : on suit le nom
    if (named == 1 && B > 0 && B % 3 == 0) meter = 1, beatsPerBar = 3;
    if (named == 2) meter = 2, beatsPerBar = (B > 0 && B % 3 == 0) ? 3 : 2;
}

}  // namespace africanloops::detail
