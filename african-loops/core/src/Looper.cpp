#include "AfricanLoops/AfricanLoops.h"

#include <algorithm>
#include <cmath>

#include "signalsmith-stretch.h"

namespace africanloops {

namespace {
constexpr float kHalfPi = 1.5707963f;
constexpr float kSqrt2 = 1.4142136f;
float clampPan(float p) { return std::clamp(p, -1.f, 1.f); }

// Met une piste à la longueur exacte de la boucle : ce qui dépasse à la fin
// (réverbération, résonance) est replacé au début, pour une jonction sans trou.
std::shared_ptr<Audio> fitToLoop(const std::shared_ptr<Audio>& a, int len) {
    if (!a || len <= 0 || a->frames() == len) return a;
    auto out = std::make_shared<Audio>();
    out->rate = a->rate;
    out->L.assign((size_t)len, 0.f);
    out->R.assign((size_t)len, 0.f);
    for (int i = 0; i < a->frames(); ++i) {
        out->L[(size_t)(i % len)] += a->L[(size_t)i];
        out->R[(size_t)(i % len)] += a->R[(size_t)i];
    }
    return out;
}

// Réorganisation des temps d'une mesure de 4 temps de la loop.
struct MeterMap {
    double outBar;              // longueur d'une mesure jouée, en temps (noires)
    double seg;                 // taille d'un morceau, en temps
    std::vector<int> seq;       // morceaux de la mesure d'origine joués, dans l'ordre
};
const MeterMap& meterMap(Meter m) {
    static const MeterMap m44{4, 1, {0, 1, 2, 3}};
    static const MeterMap m34{3, 1, {0, 1, 2}};               // temps 1, 2, 3
    static const MeterMap m68{3, 0.5, {0, 1, 2, 4, 5, 6}};    // croches 1-2-3 et 5-6-7
    return m == Meter::M34 ? m34 : m == Meter::M68 ? m68 : m44;
}
constexpr double kSrcBar = 4;  // les loops sont écrites en 4/4
}  // namespace

Looper::Looper(int outputRate) : rate(outputRate > 0 ? outputRate : 44100) {}

Looper::Loop Looper::prepare(const LoopInfo& info, const std::vector<Stem>& stems, int outRate) {
    Loop l;
    int longest = 0;
    l.srcRate = outRate;
    for (const auto& s : stems)
        if (s.audio) { l.srcRate = s.audio->rate; longest = std::max(longest, s.audio->frames()); }
    l.origBPM = info.tempo.bpm;
    l.nativeMeter = info.meter;
    l.nativeBar = info.beatsPerBar > 0 ? info.beatsPerBar : 4;
    int musical = 0;  // longueur musicale exacte : nombre entier de temps
    if (info.tempo.beats > 0 && l.origBPM > 0) musical = (int)std::lround(info.tempo.beats * 60.0 / l.origBPM * l.srcRate);
    for (size_t i = 0; i < stems.size() && i < (size_t)kNumTracks; ++i) {
        l.tracks[i].name = stems[i].kind;
        l.tracks[i].audio = musical > 0 ? fitToLoop(stems[i].audio, musical) : stems[i].audio;
    }
    l.srcFrames = musical > 0 ? musical : longest;
    static std::atomic<uint64_t> serial{0};
    l.id = ++serial;
    return l;
}

bool Looper::needsStretch(const Loop& l, double sp) {
    if (l.srcFrames <= 0 || l.origBPM <= 0 || !(sp > 0.05 && sp < 20)) return false;
    const double have = l.stFrames > 0 ? l.stSpeed : 1.0;
    return std::abs(sp / have - 1) > 0.002;  // moins de 0,2 % : inaudible (3 cents), on garde la version actuelle
}

int Looper::stretchTracks(const Loop& l, double sp, std::array<std::shared_ptr<Audio>, kNumTracks>& out) {
    out = {};
    if (std::abs(sp - 1) < 1e-4 || l.srcFrames <= 0) return 0;  // tempo d'origine : le son tel quel
    std::vector<int> used;
    for (int i = 0; i < kNumTracks; ++i)
        if (l.tracks[(size_t)i].audio) used.push_back(i);
    if (used.empty()) return 0;
    const int L = l.srcFrames;
    const int P = std::max(l.srcRate, 4096);  // marge de chaque côté, prise dans la boucle elle-même : jonction sans couture
    const int inLen = L + 2 * P;
    const int outTotal = (int)std::lround(inLen / sp);
    const int N = std::max(1, (int)std::lround(L / sp));
    const int start = (int)std::lround(P / sp);
    const int ch = (int)used.size() * 2;
    std::vector<std::vector<float>> in((size_t)ch, std::vector<float>((size_t)inLen)), res((size_t)ch, std::vector<float>((size_t)outTotal));
    for (size_t u = 0; u < used.size(); ++u) {
        const Audio& a = *l.tracks[(size_t)used[u]].audio;
        for (int k = 0; k < inLen; ++k) {
            const size_t j = (size_t)(((k - P) % L + L) % L);
            in[u * 2][(size_t)k] = j < a.L.size() ? a.L[j] : 0.f;
            in[u * 2 + 1][(size_t)k] = j < a.R.size() ? a.R[j] : 0.f;
        }
    }
    // toutes les pistes dans le même étireur : les coups restent ensemble, la somme garde l'harmonie de la loop
    signalsmith::stretch::SignalsmithStretch<float> st;
    st.presetDefault(ch, (float)l.srcRate, false);
    st.exact(in, inLen, res, outTotal);
    for (size_t u = 0; u < used.size(); ++u) {
        auto a = std::make_shared<Audio>();
        a->rate = l.srcRate;
        a->L.assign(res[u * 2].begin() + start, res[u * 2].begin() + std::min(outTotal, start + N));
        a->R.assign(res[u * 2 + 1].begin() + start, res[u * 2 + 1].begin() + std::min(outTotal, start + N));
        a->L.resize((size_t)N, 0.f);
        a->R.resize((size_t)N, 0.f);
        out[(size_t)used[u]] = std::move(a);
    }
    return N;
}

void Looper::installStretch(Loop& l, double sp, std::array<std::shared_ptr<Audio>, kNumTracks>&& st, int frames, int fadeLen,
                            std::shared_ptr<const StretchFill> fill) {
    l.stOldFill = std::move(l.stFill);
    l.grainsOld = l.grains;  // l'ancienne version continue exactement comme elle jouait, le temps du fondu
    l.grains = {};
    l.stOldShift = l.stShift;
    l.stShift = 0;
    l.stAlign = fadeLen > 0 && frames > 0;
    l.stFill = std::move(fill);
    l.stOld = std::move(l.st);
    l.stOldSpeed = l.stSpeed;
    l.stOldFrames = l.stFrames;
    l.st = std::move(st);
    l.stSpeed = frames > 0 ? sp : 1.0;
    l.stFrames = frames;
    l.stFadeLen = std::max(1, fadeLen);
    l.stFade = fadeLen > 0 ? l.stFadeLen : 0;  // fondu de l'ancienne version vers la nouvelle
}

namespace {
float sampleAt(const std::vector<float>& v, int len, double pos) {
    pos = std::fmod(pos, (double)len);
    if (pos < 0) pos += len;
    size_t j = (size_t)pos;
    if (j >= v.size()) return 0.f;
    const float f = (float)(pos - (double)j);
    // fin de la boucle : on enchaîne sur son début (jamais de trou)
    const size_t j1 = j + 1 < (size_t)len && j + 1 < v.size() ? j + 1 : 0;
    return v[j] + (v[j1] - v[j]) * f;
}
// ressemblance du son à deux endroits (gauche + droite), pour raccorder deux morceaux sans couture
double likeness(const Audio& a, int len, double p, double q, int m, int stride) {
    double s = 0;
    for (int i = 0; i < m; i += stride) {
        s += sampleAt(a.L, len, p + i) * sampleAt(a.L, len, q + i);
        s += sampleAt(a.R, len, p + i) * sampleAt(a.R, len, q + i);
    }
    return s;
}
}  // namespace

// Au moment du fondu vers une nouvelle version au tempo joué : on la décale de quelques échantillons (±3 ms) pour
// qu'elle soit en phase avec ce que joue l'ancienne. Sinon, sur une note tenue (basse, piano, accord), les deux
// versions s'annuleraient en partie pendant le fondu : un petit creux de volume, comme un « wah ».
void Looper::alignStretch(Loop& l, double grid, double gstep, double natural, long long tick) {
    l.stAlign = false;
    int k = -1;
    for (int i = 0; i < kNumTracks && k < 0; ++i)
        if (l.st[(size_t)i] && l.tracks[(size_t)i].audio) k = i;
    if (k < 0 || l.stFrames <= 0 || l.srcFrames <= 0) return;
    const Audio& nw = *l.st[(size_t)k];
    const bool oldSt = l.stOldFrames > 0 && l.stOld[(size_t)k];
    const Audio& od = oldSt ? *l.stOld[(size_t)k] : *l.tracks[(size_t)k].audio;
    const int lenN = l.stFrames, lenO = oldSt ? l.stOldFrames : l.srcFrames;
    const double scN = (double)lenN / l.srcFrames, scO = (double)lenO / l.srcFrames;
    // ce que l'ancienne va jouer : son morceau en cours (lecture par morceaux) ou la lecture directe
    double o0, ostep;
    const auto& g = l.grainsOld[(size_t)k];
    const int gi = g.ts[0] == LLONG_MIN ? 1 : g.ts[1] == LLONG_MIN ? 0 : (g.ts[0] > g.ts[1] ? 0 : 1);
    if (g.src == &od && g.ts[gi] != LLONG_MIN) { o0 = g.start[gi] + (double)(tick - g.ts[gi]) * natural; ostep = natural; }
    else { o0 = grid * scO + l.stOldShift; ostep = gstep * scO; }
    const double n0 = grid * scN, nstep = gstep * scN;
    const int M = std::max(32, l.srcRate / 100), S = std::max(8, l.srcRate * 3 / 1000);
    auto score = [&](int o, int stride) {
        double s = 0;
        for (int i = 0; i < M; i += stride) {
            const double a = sampleAt(od.L, lenO, o0 + i * ostep) + sampleAt(od.R, lenO, o0 + i * ostep);
            const double b = sampleAt(nw.L, lenN, n0 + o + i * nstep) + sampleAt(nw.R, lenN, n0 + o + i * nstep);
            s += a * b;
        }
        return s;
    };
    int best = 0;
    double bestS = score(0, 2);
    for (int o = -S; o <= S; o += 3)
        if (const double v = score(o, 2); v > bestS) { bestS = v; best = o; }
    const int coarse = best;
    for (int o = coarse - 2; o <= coarse + 2; ++o)
        if (const double v = score(o, 1); v > bestS) { bestS = v; best = o; }
    l.stShift = best;
}

float Looper::readTrack(Loop& l, int k, double grid, int c, double gstep, double natural, long long tick, int grain) {
    auto read = [&](const std::array<std::shared_ptr<Audio>, kNumTracks>& set, int frames, const StretchFill* fill,
                    Loop::Grains& gs) -> float {
        // partie pas encore prête (rare : la préparation est toujours en avance) : le son d'origine
        if (frames > 0 && fill && !fill->has(grid * frames / l.srcFrames)) frames = 0;
        const Audio* a = frames > 0 ? set[(size_t)k].get() : l.tracks[(size_t)k].audio.get();
        if (!a) return 0.f;
        const int len = frames > 0 ? frames : l.srcFrames;
        const auto& v = c == 0 ? a->L : a->R;
        if (len <= 0 || v.empty()) return 0.f;
        const double scale = frames > 0 ? (double)frames / l.srcFrames : 1.0;
        const double pos = std::max(0.0, grid * scale + (frames > 0 ? (&gs == &l.grains[(size_t)k] ? l.stShift : l.stOldShift) : 0.0));
        // vitesse de lecture qu'il faudrait pour suivre le tempo, comparée à la vitesse naturelle du son
        const double follow = gstep * scale;
        if (grain <= 1 || natural <= 0 || std::abs(follow / natural - 1) < 0.002) {
            gs.ts[0] = gs.ts[1] = LLONG_MIN;
            return sampleAt(v, len, pos);
        }
        // Cette version n'est pas (encore) au tempo joué : lue par petits morceaux qui se fondent l'un dans
        // l'autre, chacun à la vitesse naturelle du son → la hauteur ne bouge jamais. Chaque morceau est centré
        // sur le temps (les coups restent calés) et raccordé au précédent là où le son se ressemble le plus
        // (aucune couture). La version exacte au nouveau tempo prend le relais dès qu'elle est prête.
        const int hop = grain / 2;
        const long long t0 = tick - (((tick % hop) + hop) % hop);
        const int slot = (int)(((t0 / hop) % 2 + 2) % 2);
        if (gs.src != a || gs.len != len) { gs.src = a; gs.len = len; gs.ts[0] = gs.ts[1] = LLONG_MIN; }
        if (gs.ts[0] == LLONG_MIN && gs.ts[1] == LLONG_MIN) {
            // on passe à la lecture par morceaux : le son lu jusqu'ici devient le morceau précédent (il s'efface
            // pendant que le premier morceau, raccordé sur lui, monte) → ni creux ni saut
            const int other = 1 - slot;
            gs.ts[other] = t0 - hop;
            gs.start[other] = pos - (double)(tick - (t0 - hop)) * natural;
        }
        if (gs.ts[slot] != t0) {  // un nouveau morceau commence
            double want = pos + hop * (follow - natural);
            const int other = 1 - slot;
            if (gs.ts[other] == t0 - hop) {
                const double cont = gs.start[other] + hop * natural;  // là où en est le morceau précédent
                double d = std::fmod(cont - want, (double)len);
                if (d > len / 2.0) d -= len;
                if (d < -len / 2.0) d += len;
                const int D = std::max(8, (int)(0.008 * l.srcRate)), M = std::max(16, (int)(0.01 * l.srcRate));
                if (std::abs(d) < 3.0 * grain) {
                    int best = 0;
                    double bestS = -1e300;
                    for (int o = -D; o <= D; o += 4) {
                        const double sc = likeness(*a, len, want + o, cont, M, 2);
                        if (sc > bestS) { bestS = sc; best = o; }
                    }
                    const int coarse = best;
                    for (int o = coarse - 3; o <= coarse + 3; ++o) {
                        const double sc = likeness(*a, len, want + o, cont, M, 1);
                        if (sc > bestS) { bestS = sc; best = o; }
                    }
                    want += best;
                }
            }
            gs.ts[slot] = t0;
            gs.start[slot] = want;
        }
        float out = 0.f;
        for (int g = 0; g < 2; ++g) {
            if (gs.ts[g] == LLONG_MIN || tick - gs.ts[g] >= grain) continue;
            const double into = (double)(tick - gs.ts[g]);
            const float w = std::sin((float)(into / grain) * 3.14159265f);
            out += w * w * sampleAt(v, len, gs.start[g] + into * natural);
        }
        return out;
    };
    const float x = read(l.st, l.stFrames, l.stFill.get(), l.grains[(size_t)k]);
    if (l.stFade <= 0) return x;
    const float w = (float)l.stFade / (float)l.stFadeLen;  // 1 → 0
    // les deux versions sont en phase (alignStretch) : fondu à gain constant, ni creux ni bosse
    const float s = w * w * (3 - 2 * w);
    return x * (1 - s) + read(l.stOld, l.stOldFrames, l.stOldFill.get(), l.grainsOld[(size_t)k]) * s;
}

bool Looper::stretchPending() const {
    std::lock_guard<std::mutex> lk(mu);
    return (cur.srcFrames > 0 && needsStretch(cur, speed(cur))) || (hasNext && needsStretch(next, speed(next)));
}

bool Looper::StretchFill::has(double pos) const {
    const int r = ready.load(std::memory_order_acquire);
    if (r >= frames) return true;
    long long j = (long long)std::floor(pos) % frames;
    if (j < 0) j += frames;
    const long long d = ((j - start) % frames + frames) % frames;
    return d + 1 < r;
}

namespace {
using Stretcher = signalsmith::stretch::SignalsmithStretch<float>;
}

// Préparation au tempo joué, en continu : l'étireur avance dans la loop (en boucle, sans fin) à partir de l'endroit
// où la lecture se trouve, et chaque morceau calculé est aussitôt jouable. Au bout d'un tour complet, la jonction
// est fondue (30 ms) : la version finale tourne sans couture.
struct Looper::FillJob {
    uint64_t id = 0;
    double sp = 1, spx = 1;  // vitesse demandée, vitesse exacte (L / N : le tour retombe pile)
    int L = 0, N = 0, F = 0, seekLen = 0, done = 0, chunk = 44100;
    long long s0 = 0;        // début dans la loop d'origine
    std::vector<int> used;
    std::array<std::shared_ptr<Audio>, kNumTracks> src{}, out{};
    std::shared_ptr<StretchFill> fill;
    Stretcher st;
    std::vector<std::vector<float>> buf;

    struct In {  // la loop d'origine, vue comme une suite sans fin (elle se répète)
        const FillJob* j;
        long long base;
        struct Ch {
            const std::vector<float>* v;
            long long L, base;
            float operator[](int i) const {
                long long p = (base + i) % L;
                if (p < 0) p += L;
                return (size_t)p < v->size() ? (*v)[(size_t)p] : 0.f;
            }
        };
        Ch operator[](int c) const {
            const Audio& a = *j->src[(size_t)j->used[(size_t)c / 2]];
            return {c % 2 ? &a.R : &a.L, j->L, base};
        }
    };
    long long inAt(long long k) const { return seekLen + (long long)std::llround((double)k * spx); }

    // calcule les n échantillons suivants ; vrai quand le tour complet (et la jonction) est fini
    bool step(int n) {
        const int total = N + F;
        n = std::min(n, total - done);
        if (n <= 0) return true;
        const long long i0 = inAt(done), i1 = inAt(done + n);
        for (auto& b : buf) b.assign((size_t)n, 0.f);
        st.process(In{this, s0 + i0}, (int)(i1 - i0), buf, n);
        for (size_t u = 0; u < used.size(); ++u) {
            Audio& o = *out[(size_t)used[u]];
            for (int k = 0; k < n; ++k) {
                const int kk = done + k;
                const float l = buf[u * 2][(size_t)k], r = buf[u * 2 + 1][(size_t)k];
                if (kk < N) {
                    const size_t j = (size_t)((start() + kk) % N);
                    o.L[j] = l;
                    o.R[j] = r;
                } else {  // le tour recommence : fondu avec le tout premier morceau, la boucle se referme sans couture
                    const int i = kk - N;
                    const size_t j = (size_t)((start() + i) % N);
                    const float t = ((float)i + 0.5f) / (float)F * 1.57079633f;
                    o.L[j] = l * std::cos(t) + o.L[j] * std::sin(t);
                    o.R[j] = r * std::cos(t) + o.R[j] * std::sin(t);
                }
            }
        }
        done += n;
        fill->ready.store(done >= total ? N : std::min(done, N - 1), std::memory_order_release);
        return done >= total;
    }
    long long start() const { return fill->start; }
};

bool Looper::updateStretch() {
    // 1. une version déjà en route : la suite (par morceaux d'une seconde, toujours en avance sur la lecture)
    if (job) {
        bool alive = false;
        {
            std::lock_guard<std::mutex> lk(mu);
            for (const Loop* l : {&cur, &next})
                if (l->id == job->id && l->stFill == job->fill && !needsStretch(*l, speed(*l))) alive = true;
        }
        if (alive) {
            if (job->step(job->chunk)) {
                job.reset();
                filling.store(false);
            }
            return true;
        }
        job.reset();  // tempo encore changé, ou loop partie : on recommence là où en est la lecture
        filling.store(false);
    }
    // 2. nouvelle version au tempo joué
    auto j = std::make_shared<FillJob>();
    int srcRate = 44100, fadeLen = 0;
    {
        std::lock_guard<std::mutex> lk(mu);
        Loop* l = (cur.srcFrames > 0 && needsStretch(cur, speed(cur))) ? &cur
                  : (hasNext && needsStretch(next, speed(next))) ? &next : nullptr;
        if (!l) return false;
        // tempo en train de bouger (bouton tourné, rampe du DAW) : une seule nouvelle version, quand il s'arrête
        // (60 ms sans changement), plutôt qu'un fondu toutes les 40 ms. Un seul changement : tout de suite.
        if (l == &cur && playing && tick - tempoTick < (long long)(0.06 * rate) &&
            tempoTick - prevTempoTick < (long long)(0.15 * rate))
            return false;
        j->id = l->id;
        j->sp = speed(*l);
        j->L = l->srcFrames;
        srcRate = l->srcRate;
        for (int i = 0; i < kNumTracks; ++i)
            if (l->tracks[(size_t)i].audio) { j->used.push_back(i); j->src[(size_t)i] = l->tracks[(size_t)i].audio; }
        // là où la lecture sera : en cours de lecture, un peu avant (le morceau est prêt quand elle y arrive)
        const bool audible = l == &cur && playing;
        double g = 0, gain = 1;
        if (!gridAt(*l, l == &cur ? clock - anchor : nextAt - nextAnchor, g, gain)) g = 0;
        j->N = std::max(1, (int)std::lround(j->L / j->sp));
        long long s = (long long)std::floor(g * j->N / j->L) - (audible ? (long long)(0.01 * srcRate) : 0);
        j->fill = std::make_shared<StretchFill>();
        j->fill->frames = j->N;
        j->fill->start = (int)(((s % j->N) + j->N) % j->N);
        fadeLen = audible ? (int)(0.03 * rate) : 0;
    }
    if (j->used.empty() || j->L <= 0) return false;
    if (std::abs(j->sp - 1) < 1e-4) {  // tempo d'origine : le son tel quel
        std::lock_guard<std::mutex> lk(mu);
        for (Loop* l : {&cur, &next})
            if (l->id == j->id) { installStretch(*l, j->sp, {}, 0, rate * 3 / 100); break; }
        return true;
    }
    j->spx = (double)j->L / j->N;
    j->chunk = std::max(4096, srcRate);  // une seconde par appel : les autres pistes passent entre deux
    j->F = std::clamp((int)(0.03 * srcRate), 1, std::max(1, j->N / 4));
    j->s0 = (long long)std::llround(j->fill->start * j->spx);
    for (int i : j->used) {
        auto a = std::make_shared<Audio>();
        a->rate = srcRate;
        a->L.assign((size_t)j->N, 0.f);
        a->R.assign((size_t)j->N, 0.f);
        j->out[(size_t)i] = std::move(a);
    }
    const int ch = (int)j->used.size() * 2;
    j->buf.assign((size_t)ch, {});
    j->st.presetDefault(ch, (float)srcRate, false);
    j->seekLen = j->st.outputSeekLength((float)j->spx);
    j->st.outputSeek(FillJob::In{j.get(), j->s0}, j->seekLen);
    // premier morceau (une demi-seconde, quelques millisecondes de calcul) : la version part tout de suite
    const bool finished = j->step(std::max(2048, srcRate / 2));
    {
        std::lock_guard<std::mutex> lk(mu);
        for (Loop* l : {&cur, &next}) {
            if (l->id != j->id) continue;
            if (std::abs(speed(*l) / j->sp - 1) > 0.002) break;  // le tempo a encore bougé pendant ce temps
            auto st = j->out;
            installStretch(*l, j->sp, std::move(st), j->N, l == &next ? 0 : fadeLen, j->fill);
            if (!finished) { job = j; filling.store(true); }
            break;
        }
    }
    return true;
}

void Looper::commit(Loop&& l, double anchorBeat) {
    // les réglages du mixer (volume, pan, mute, solo) restent sur chaque piste
    for (int i = 0; i < kNumTracks; ++i) {
        auto& n = l.tracks[(size_t)i];
        const auto& o = cur.tracks[(size_t)i];
        n.gain = o.gain; n.pan = o.pan; n.mute = o.mute; n.solo = o.solo;
    }
    // en lecture, avec fondu enchaîné : l'ancienne loop s'efface pendant que la nouvelle monte
    // toujours un très court fondu (15 ms) : jamais de trou ni de clic au passage d'une loop à l'autre
    if (playing && cur.srcFrames > 0) {
        prev = std::move(cur);
        prevAnchor = anchor;
        xfadeLen = xfadeLeft = std::max(1LL, (long long)std::llround(std::max(crossfadeSec, 0.015) * rate));
    } else {
        xfadeLeft = 0;
        prev = Loop{};
    }
    cur = std::move(l);
    anchor = anchorBeat;
}

void Looper::load(const LoopInfo& info, const std::vector<Stem>& stems, bool stretchNow) {
    Loop l = prepare(info, stems, rate);  // préparation hors verrou : le son continue pendant ce temps
    if (stretchNow) prestretch(l);
    std::lock_guard<std::mutex> lk(mu);
    if (playing && cur.srcFrames > 0) {
        // en pleine lecture : la nouvelle loop entre à la prochaine mesure, au prochain temps ou à la
        // prochaine double-croche (au choix) ; au temps / en direct, elle reprend au même endroit de la
        // mesure : le groove continue sans à-coup
        const double bb = beatsPerBar();
        const double grid = switchQuant == 0 ? bb : switchQuant == 1 ? 1.0 : 0.25;
        const double into = clock - std::floor(clock / grid) * grid;
        const double at = into < 0.02 * grid ? std::floor(clock / grid) * grid : std::ceil(clock / grid) * grid;
        next = std::move(l);
        hasNext = true;
        nextAt = at;
        nextAnchor = std::floor(at / bb + 1e-9) * bb;  // début de la mesure : même position dans la mesure
    } else {
        commit(std::move(l), 0);
        hasNext = false;
    }
}

bool Looper::replaceStems(const LoopInfo& info, const std::vector<Stem>& stems, bool stretchNow) {
    Loop l = prepare(info, stems, rate);  // hors verrou : le son continue
    if (stretchNow) prestretch(l);
    Loop old;  // libérée après le verrou (jamais de mémoire rendue pendant que le son attend)
    std::lock_guard<std::mutex> lk(mu);
    auto keepMixer = [](Loop& n, const Loop& o) {
        for (int i = 0; i < kNumTracks; ++i) {
            auto& t = n.tracks[(size_t)i];
            const auto& s = o.tracks[(size_t)i];
            t.gain = s.gain; t.pan = s.pan; t.mute = s.mute; t.solo = s.solo;
        }
    };
    auto same = [&](const Loop& o) { return o.srcFrames == l.srcFrames && o.srcRate == l.srcRate && std::abs(o.origBPM - l.origBPM) < 1e-9; };
    if (hasNext && same(next)) {
        keepMixer(l, next);
        old = std::move(next);
        next = std::move(l);
        return true;
    }
    if (!hasNext && same(cur)) {
        keepMixer(l, cur);
        if (playing && cur.stFrames > 0 && xfadeLeft == 0) {
            // version étirée : les pistes séparées ne sont pas identiques à l'échantillon près au son complet
            // étiré → passage par un fondu de 30 ms, jamais de clic
            old = std::move(prev);
            prev = std::move(cur);
            prevAnchor = anchor;
            xfadeLen = xfadeLeft = std::max(1LL, (long long)std::llround(0.03 * rate));
        } else {
            old = std::move(cur);
        }
        cur = std::move(l);  // même ancre : la lecture continue exactement au même endroit
        return true;
    }
    return false;
}

void Looper::prestretch(Loop& l) {
    // la loop arrive déjà étirée au tempo joué : elle part tout de suite au bon tempo, avec le bon son
    double sp;
    {
        std::lock_guard<std::mutex> lk(mu);
        sp = speed(l);
    }
    if (!needsStretch(l, sp)) return;
    std::array<std::shared_ptr<Audio>, kNumTracks> st;
    const int frames = stretchTracks(l, sp, st);
    installStretch(l, sp, std::move(st), frames, 0);
}

void Looper::unload() {
    Loop old;  // libérée après le verrou
    std::lock_guard<std::mutex> lk(mu);
    if (hasNext) { old = std::move(next); hasNext = false; }
    if (cur.srcFrames == 0) return;
    if (playing) {  // court fondu : jamais de clic
        prev = std::move(cur);
        prevAnchor = anchor;
        xfadeLen = xfadeLeft = std::max(1LL, (long long)std::llround(0.03 * rate));
    } else {
        old = std::move(cur);
    }
    cur = Loop{};
}

bool Looper::hasPendingLoop() const { return hasNext.load(); }

double Looper::playBPM(const Loop& l) const {
    double base = (preset && l.origBPM > 0) ? l.origBPM : global;
    return base * feel;
}
double Looper::speed(const Loop& l) const { return l.origBPM > 0 ? playBPM(l) / l.origBPM : 1.0; }
double Looper::beatLen() const { return 60.0 / playBPM() * rate; }
double Looper::srcBeatFrames(const Loop& l) { return l.origBPM > 0 ? 60.0 / l.origBPM * l.srcRate : 0; }
// Loop en 3/4 ou en 6/8 d'origine : ses propres mesures. Loop en 4/4 : la mesure choisie (4/4, ou valse / 6/8 fabriqués).
double Looper::beatsPerBar() const {
    if (cur.srcFrames > 0 && cur.nativeMeter != 0) return cur.nativeBar;
    return meterMap(meter).outBar;
}

bool Looper::transformed(const Loop& l) const {
    if (meter == Meter::M44 || l.origBPM <= 0 || l.nativeMeter != 0) return false;  // déjà en 3/4 ou 6/8 : jouée telle quelle
    const double sb = l.srcFrames / srcBeatFrames(l);
    return sb >= kSrcBar - 1e-6 && std::abs(sb / kSrcBar - std::round(sb / kSrcBar)) < 1e-3;
}

double Looper::loopBeats(const Loop& l) const {
    if (l.srcFrames == 0) return 0;
    if (l.origBPM <= 0) {
        // tempo inconnu (un seul coup, son très court) : rejoué à chaque temps, en arrondissant au temps supérieur
        const double natural = (double)l.srcFrames / l.srcRate * playBPM(l) / 60;
        return std::max(1.0, std::ceil(natural - 1e-6));
    }
    const double sb = l.srcFrames / srcBeatFrames(l);
    if (transformed(l)) return std::round(sb / kSrcBar) * meterMap(meter).outBar;
    return sb;
}

double Looper::loopLen() const { return loopBeats() * beatLen(); }

// Temps joué depuis le début de la loop → position musicale dans la loop d'origine.
bool Looper::gridAt(const Loop& l, double tau, double& grid, double& gain) const {
    const double L = loopBeats(l);
    if (L <= 0) return false;
    double t = std::fmod(tau, L);
    if (t < 0) t += L;
    gain = 1;
    if (l.origBPM <= 0) {
        grid = t * (60.0 / playBPM(l) * rate) / rate * l.srcRate;
        return grid < l.srcFrames;  // au-delà du son : silence jusqu'au temps suivant
    }
    double srcBeat = t;
    if (transformed(l)) {
        const auto& m = meterMap(meter);
        const double bar = std::floor(t / m.outBar);
        const double w = t - bar * m.outBar;
        const int last = (int)m.seq.size() - 1;
        const int k = std::min(last, (int)(w / m.seg));
        const double frac = w - k * m.seg;
        srcBeat = bar * kSrcBar + m.seq[(size_t)k] * m.seg + frac;
        // petits fondus aux endroits où l'on saute un morceau : aucun clic
        const double fadeBeats = 0.004 * playBPM(l) / 60;
        const bool leftJump = k == 0 ? (m.seq[(size_t)last] + 1) * m.seg < kSrcBar - 1e-9 : m.seq[(size_t)k - 1] + 1 != m.seq[(size_t)k];
        const bool rightJump = k == last ? (m.seq[(size_t)last] + 1) * m.seg < kSrcBar - 1e-9 : m.seq[(size_t)k] + 1 != m.seq[(size_t)k + 1];
        if (leftJump && frac < fadeBeats) gain = frac / fadeBeats;
        if (rightJump && m.seg - frac < fadeBeats) gain = std::min(gain, (m.seg - frac) / fadeBeats);
    }
    grid = srcBeat * srcBeatFrames(l);
    return true;
}

void Looper::snapToOriginal() {
    // revenu au tempo d'origine : le son d'origine tout de suite (rien à calculer)
    for (Loop* l : {&cur, &next})
        if (l->stFrames > 0 && l->srcFrames > 0 && std::abs(speed(*l) - 1) < 1e-4)
            installStretch(*l, 1, {}, 0, playing ? (int)(0.03 * rate) : 0);
}

void Looper::setGlobalBPM(double bpm) {
    if (!(bpm >= 20 && bpm <= 400)) return;
    std::lock_guard<std::mutex> lk(mu);
    global = bpm;
    snapToOriginal();
}
void Looper::setPresetBPM(bool on) { std::lock_guard<std::mutex> lk(mu); preset = on; snapToOriginal(); }
void Looper::setFeel(double factor) {
    if (!(factor >= 0.25 && factor <= 4)) return;
    std::lock_guard<std::mutex> lk(mu);
    feel = factor;
    snapToOriginal();
}
void Looper::setMeter(Meter m) { std::lock_guard<std::mutex> lk(mu); meter = m; }
void Looper::setMetronome(bool on) { std::lock_guard<std::mutex> lk(mu); metronome = on; }

double Looper::globalBPM() const { std::lock_guard<std::mutex> lk(mu); return global; }
double Looper::playingBPM() const { std::lock_guard<std::mutex> lk(mu); return playBPM(); }
double Looper::loopLength() const { std::lock_guard<std::mutex> lk(mu); return loopLen(); }
bool Looper::hasLoop() const { std::lock_guard<std::mutex> lk(mu); return cur.srcFrames > 0; }

void Looper::play() {
    std::lock_guard<std::mutex> lk(mu);
    if (playing) return;
    playing = true;
    clock = 0;
    if (hasNext) { commit(std::move(next), 0); hasNext = false; }
    xfadeLeft = 0;
    anchor = 0;
    lastBeat = LLONG_MIN;
}
void Looper::stop() {
    std::lock_guard<std::mutex> lk(mu);
    playing = false;
    clock = 0;
    anchor = 0;
    if (hasNext) { commit(std::move(next), 0); hasNext = false; }
    xfadeLeft = 0;
    prev = Loop{};
    lastBeat = LLONG_MIN;
    clickPos = -1;
    publish();
}
bool Looper::isPlaying() const { std::lock_guard<std::mutex> lk(mu); return playing; }

double Looper::position() const { return posShown.load(std::memory_order_relaxed); }
float Looper::trackPeak(int i) const {
    return (i >= 0 && i < kNumTracks) ? trackPeakShown[(size_t)i].load(std::memory_order_relaxed) : 0.f;
}
void Looper::publish() {
    const double L = loopBeats();
    double t = L > 0 ? std::fmod(clock - anchor, L) : 0;
    if (t < 0) t += L;
    posShown.store(L > 0 && playing ? (float)(t / L) : 0.f, std::memory_order_relaxed);
    barShown.store(beatsPerBar(), std::memory_order_relaxed);
    peakShownL.store(peakL, std::memory_order_relaxed);
    peakShownR.store(peakR, std::memory_order_relaxed);
    for (size_t i = 0; i < (size_t)kNumTracks; ++i) trackPeakShown[i].store(cur.tracks[i].peak, std::memory_order_relaxed);
}

void Looper::withTrack(int i, const std::function<void(Track&)>& f) {
    if (i < 0 || i >= kNumTracks) return;
    std::lock_guard<std::mutex> lk(mu);
    f(cur.tracks[(size_t)i]);
}
Track Looper::track(int i) const {
    std::lock_guard<std::mutex> lk(mu);
    return (i >= 0 && i < kNumTracks) ? cur.tracks[(size_t)i] : Track{};
}
void Looper::setMaster(float gain, float pan, bool mute) {
    std::lock_guard<std::mutex> lk(mu);
    master = gain; masterPan = pan; masterMute = mute;
}
void Looper::peaks(float& l, float& r) const {
    l = peakShownL.load(std::memory_order_relaxed);
    r = peakShownR.load(std::memory_order_relaxed);
}

void Looper::render(float* outL, float* outR, int n) {
    // Le son n'attend jamais l'interface : si elle modifie un réglage à cet
    // instant précis, ce petit bloc est rendu en silence.
    std::unique_lock<std::mutex> lk(mu, std::try_to_lock);
    if (!lk.owns_lock()) {
        std::fill(outL, outL + n, 0.f);
        std::fill(outR, outR + n, 0.f);
        return;
    }
    renderLocked(outL, outR, n);
}

void Looper::apply(const MixSettings& s) {
    for (size_t i = 0; i < (size_t)kNumTracks; ++i) {
        for (Loop* l : {&cur, &prev}) {
            auto& t = l->tracks[i];
            const auto& m = s.tracks[i];
            t.gain = m.gain; t.pan = m.pan; t.mute = m.mute; t.solo = m.solo;
        }
    }
    master = s.master; masterPan = s.masterPan; masterMute = s.masterMute;
    metronome = s.metronome;
    clickGain = std::clamp(s.metronomeGain, 0.f, 2.f);
    meter = s.meter;
    crossfadeSec = std::clamp(s.crossfade, 0.0, 10.0);
    switchQuant = std::clamp(s.switchQuantize, 0, 2);
    if (s.globalBPM >= 20 && s.globalBPM <= 400) global = s.globalBPM;
    preset = s.presetBPM;
    if (s.feel >= 0.25 && s.feel <= 4) feel = s.feel;
    if (!playing) snapToOriginal();  // avant le départ : sans fondu
    if (s.playing && !playing) {
        startHold = holdStartEnabled && !s.hostClock && needsStretch(cur, speed(cur));
        startHoldLeft = (long long)(1.5 * rate);
        playing = true;
        clock = 0;
        if (hasNext) { commit(std::move(next), 0); hasNext = false; }
        xfadeLeft = 0;
        anchor = 0;
        lastBeat = LLONG_MIN;
    } else if (!s.playing && playing) {
        playing = false;
        clock = 0;
        anchor = 0;
        if (hasNext) { commit(std::move(next), 0); hasNext = false; }
        xfadeLeft = 0;
        clickPos = -1;
    }
    // horloge externe (Link, logiciel hôte) : nos temps suivent les siens (×2 en Double, ÷2 en Half)
    if (s.hostClock) clock = s.hostBeats * feel;
    hostClock = s.hostClock;
}

void Looper::process(const MixSettings& s, float* outL, float* outR, int n) {
    std::unique_lock<std::mutex> lk(mu, std::try_to_lock);
    if (!lk.owns_lock()) {
        std::fill(outL, outL + n, 0.f);
        std::fill(outR, outR + n, 0.f);
        return;
    }
    apply(s);
    renderLocked(outL, outR, n);
}

void Looper::processTracks(const MixSettings& s, const std::array<Bus, kNumTracks>& tracks, Bus click, int n) {
    std::unique_lock<std::mutex> lk(mu, std::try_to_lock);
    if (!lk.owns_lock()) {
        for (const auto& b : tracks)
            if (b.L) { std::fill(b.L, b.L + n, 0.f); std::fill(b.R, b.R + n, 0.f); }
        if (click.L) { std::fill(click.L, click.L + n, 0.f); std::fill(click.R, click.R + n, 0.f); }
        return;
    }
    apply(s);
    renderLocked(nullptr, nullptr, n, &tracks, click);
}

void Looper::renderLocked(float* outL, float* outR, int n, const std::array<Bus, kNumTracks>* trk, Bus click) {
    // deux façons de rendre : tout mélangé (outL/outR, avec le master), ou piste par piste
    const bool split = trk != nullptr;
    if (!split) {
        std::fill(outL, outL + n, 0.f);
        std::fill(outR, outR + n, 0.f);
    } else {
        for (const auto& b : *trk)
            if (b.L) { std::fill(b.L, b.L + n, 0.f); std::fill(b.R, b.R + n, 0.f); }
        if (click.L) { std::fill(click.L, click.L + n, 0.f); std::fill(click.R, click.R + n, 0.f); }
    }
    snapToOriginal();
    if (const double pb = playBPM(); pb != lastPlayBpm) { lastPlayBpm = pb; prevTempoTick = tempoTick; tempoTick = tick; }
    if (startHold) {  // départ : la loop au bon tempo arrive (quelques centaines de millisecondes)
        startHoldLeft -= n;
        if (!needsStretch(cur, speed(cur)) || startHoldLeft <= 0 || hostClock) startHold = false;
        else { publish(); return; }
    }
    // piste vide en lecture : son horloge avance quand même (et le métronome bat), pour qu'une loop posée
    // dessus parte sur le temps
    if (!playing) {
        peakL *= 0.9f; peakR *= 0.9f;
        for (auto& t : cur.tracks) t.peak *= 0.9f;
        publish();
        return;
    }
    const float mg = split ? 1.f : (masterMute ? 0.f : master), ma = split ? kHalfPi / 2 : (clampPan(masterPan) + 1) * kHalfPi / 2;
    const float mgl = mg * std::cos(ma) * kSqrt2, mgr = mg * std::sin(ma) * kSqrt2;
    const double bl = beatLen(), step = 1.0 / bl;
    const int bpb = (int)std::lround(beatsPerBar());
    const double clickLen = 0.03 * rate;
    const int grain = std::max(64, (int)(0.04 * rate)) & ~1;  // morceaux de 40 ms (pendant un changement de tempo)
    float pl = peakL * 0.9f, pr = peakR * 0.9f;

    struct Live { Track* t; int index; float gl, gr, peak; };
    Live live[kNumTracks], livePrev[kNumTracks];
    int nl = 0, np = 0;
    auto build = [&](Loop& l, Live* out, int& count) {
        bool anySolo = false;
        for (const auto& t : l.tracks) anySolo |= (t.audio && t.solo);
        count = 0;
        for (int i = 0; i < kNumTracks; ++i) {
            auto& t = l.tracks[(size_t)i];
            if (!t.audio) continue;
            float g = (!t.mute && (!anySolo || t.solo)) ? t.gain : 0.f;
            float a = (clampPan(t.pan) + 1) * kHalfPi / 2;  // panoramique à puissance constante
            out[count++] = {&t, i, g * std::cos(a) * kSqrt2, g * std::sin(a) * kSqrt2, 0.f};
        }
    };
    build(cur, live, nl);
    if (xfadeLeft > 0) build(prev, livePrev, np);

    // ajoute le son d'une loop à l'instant i, avec un gain
    auto mixLoop = [&](Loop& l, double tau, Live* lv, int count, float extra, int i) {
        double grid, g1;
        if (!gridAt(l, tau, grid, g1)) return;
        const float g = (float)g1 * extra;
        const double gstep = step * srcBeatFrames(l), natural = (double)l.srcRate / rate;
        if (l.stAlign) alignStretch(l, grid, gstep, natural, tick);
        for (int k = 0; k < count; ++k) {
            const float sl = readTrack(l, lv[k].index, grid, 0, gstep, natural, tick, grain),
                        sr = readTrack(l, lv[k].index, grid, 1, gstep, natural, tick, grain);
            const float vl = sl * g * lv[k].gl, vr = sr * g * lv[k].gr;
            lv[k].peak = std::max(lv[k].peak, std::max(std::abs(vl), std::abs(vr)));
            if (split) {
                const Bus& b = (*trk)[(size_t)lv[k].index];
                if (b.L) { b.L[i] += vl; b.R[i] += vr; }
            } else {
                outL[i] += vl * mgl;
                outR[i] += vr * mgr;
            }
        }
    };
    auto fadeStep = [](Loop& l) {
        if (l.stFade > 0 && --l.stFade == 0) l.stOldFrames = 0;  // l'ancienne version reste en mémoire jusqu'au prochain tempo
    };

    for (int i = 0; i < n; ++i) {
        // loop suivante : elle entre pile sur la barre de mesure
        if (hasNext && clock >= nextAt - 1e-9) {
            for (int k = 0; k < nl; ++k) live[k].t->peak = std::max(live[k].t->peak * 0.9f, live[k].peak);
            commit(std::move(next), nextAnchor);
            hasNext = false;
            build(cur, live, nl);
            if (xfadeLeft > 0) build(prev, livePrev, np);
        }
        const bool counting = hostClock && clock < 0;  // décompte de Link avant le départ
        if (!counting) {
            if (xfadeLeft > 0) {
                // fondu enchaîné à puissance constante
                const float x = (float)xfadeLeft / (float)xfadeLen;
                mixLoop(prev, clock - prevAnchor, livePrev, np, std::sin(x * kHalfPi), i);
                mixLoop(cur, clock - anchor, live, nl, std::cos(x * kHalfPi), i);
                fadeStep(prev);
                if (--xfadeLeft == 0) prev = Loop{};
            } else {
                mixLoop(cur, clock - anchor, live, nl, 1.f, i);
            }
        }
        fadeStep(cur);
        if (metronome) {
            const long long beat = (long long)std::floor(clock + 1e-9);
            if (beat != lastBeat) {
                if (lastBeat != LLONG_MIN || clock - (double)beat < step * 2) {  // pas de clic au milieu d'un temps
                    clickPos = 0;
                    clickAccent = ((beat % bpb) + bpb) % bpb == 0;
                }
                lastBeat = beat;
            }
            if (clickPos >= 0) {
                const double t = clickPos / rate;
                const float c = clickGain * (float)((clickAccent ? 0.35 : 0.22) *
                                        std::sin(2 * 3.14159265358979 * (clickAccent ? 1500 : 1000) * t) * std::exp(-t / 0.008));
                if (split) {
                    if (click.L) { click.L[i] += c; click.R[i] += c; }
                } else {
                    outL[i] += c;
                    outR[i] += c;
                }
                if (++clickPos > clickLen) clickPos = -1;
            }
        }
        if (!split) {
            pl = std::max(pl, std::abs(outL[i]));
            pr = std::max(pr, std::abs(outR[i]));
        }
        clock += step;
        ++tick;
    }
    for (int k = 0; k < nl; ++k) live[k].t->peak = std::max(live[k].t->peak * 0.9f, live[k].peak);
    if (!split) { peakL = pl; peakR = pr; }
    publish();
}

std::shared_ptr<Audio> Looper::bounce(int trackOnly, int passes, double& bpm, int frames) const {
    // copie rapide de l'état, puis rendu sans bloquer la lecture
    Looper tmp(rate);
    {
        std::lock_guard<std::mutex> lk(mu);
        tmp.cur = cur;
        tmp.global = global;
        tmp.feel = feel;
        tmp.preset = preset;
        tmp.meter = meter;
        tmp.master = master;
        tmp.masterPan = masterPan;
    }
    if (trackOnly >= 0 && trackOnly < kNumTracks) {
        for (int i = 0; i < kNumTracks; ++i) {
            tmp.cur.tracks[(size_t)i].solo = false;
            tmp.cur.tracks[(size_t)i].mute = i != trackOnly;
        }
    }
    bpm = tmp.playBPM();
    const bool partial = tmp.cur.stFill && tmp.cur.stFill->ready.load() < tmp.cur.stFill->frames;
    if (partial || needsStretch(tmp.cur, tmp.speed(tmp.cur))) {  // l'export a toujours la version étirée exacte
        std::array<std::shared_ptr<Audio>, kNumTracks> st;
        const int frames = stretchTracks(tmp.cur, tmp.speed(tmp.cur), st);
        installStretch(tmp.cur, tmp.speed(tmp.cur), std::move(st), frames, 0);
    }
    auto out = std::make_shared<Audio>();
    out->rate = rate;
    const double len = tmp.loopLen();
    if (len <= 0) return out;
    const int n = frames > 0 ? frames : (int)std::lround(len * std::max(1, passes));
    out->L.resize((size_t)n);
    out->R.resize((size_t)n);
    tmp.playing = true;
    tmp.clock = 0;
    tmp.anchor = 0;
    for (int i = 0; i < n; i += 4096) tmp.renderLocked(out->L.data() + i, out->R.data() + i, std::min(4096, n - i));
    return out;
}

}  // namespace africanloops
