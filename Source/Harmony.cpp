#include "Harmony.h"
#include <algorithm>
#include <cmath>

namespace lowroll
{
int thirdOf (int q)
{
    switch (q)
    {
        case QMin: case QMin7: case QMin9: case QDim: case QHalfDim: case QMin6: return 3;
        case QSus4: return 5;
        case QSus2: return 2;
        default: return 4;
    }
}
int fifthOf (int q) { return (q == QDim || q == QHalfDim) ? 6 : 7; }
int seventhOf (int q)
{
    switch (q)
    {
        case Q7: case QMin7: case QMin9: case QHalfDim: case Q9: return 10;
        case QMaj7: case QMaj9: return 11;
        default: return -1;
    }
}
int ninthOf (int q) { return (q == QMin9 || q == QMaj9 || q == Q9) ? 2 : -1; }
bool isMinorish (int q) { return thirdOf (q) == 3; }

std::vector<int> intervalsOf (int q)
{
    std::vector<int> v { 0, thirdOf (q), fifthOf (q) };
    if (q == Q6 || q == QMin6) v.push_back (9);
    if (seventhOf (q) >= 0) v.push_back (seventhOf (q));
    if (ninthOf (q) >= 0) v.push_back (14);
    return v;
}

std::string qualitySuffix (int q)
{
    static const char* s[] = { "", "m", "7", "maj7", "m7", "m9", "maj9", "sus4", "sus2", "dim", "m7b5", "6", "m6", "9" };
    return s[std::clamp (q, 0, NumQualities - 1)];
}

const char* pcName (int pc, bool flats)
{
    static const char* sharp[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* flat[]  = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    return (flats ? flat : sharp)[((pc % 12) + 12) % 12];
}

bool keyUsesFlats (int keyRoot, bool minor)
{
    const int majorRoot = minor ? (keyRoot + 3) % 12 : keyRoot;   // relative major
    return majorRoot == 5 || majorRoot == 10 || majorRoot == 3 || majorRoot == 8 || majorRoot == 1 || majorRoot == 6;
}

std::string chordName (const Chord& c, bool flats)
{
    if (! c.valid()) return "N.C.";
    std::string s = std::string (pcName (c.root, flats)) + qualitySuffix (c.quality);
    if (c.bass >= 0 && c.bass != c.root) s += std::string ("/") + pcName (c.bass, flats);
    return s;
}

const ChordSpan* chordAt (const ChordTrack& t, double beat, double loopBeats)
{
    if (t.empty()) return nullptr;
    if (loopBeats > 0) beat = beat - std::floor (beat / loopBeats) * loopBeats;
    const ChordSpan* best = &t.front();
    for (auto& s : t)
        if (s.start <= beat + 1e-9) best = &s;
    return best;
}

//==============================================================================
// Detection: weighted chord templates scored against the pitch-class energy.
namespace
{
    struct Tmpl { int quality; float w[12]; float prior; };

    const std::vector<Tmpl>& templates()
    {
        static const std::vector<Tmpl> t = []
        {
            std::vector<Tmpl> v;
            auto add = [&] (int q, std::initializer_list<std::pair<int, float>> tones, float prior)
            {
                Tmpl x {}; x.quality = q; x.prior = prior;
                for (auto& p : tones) x.w[p.first % 12] = p.second;
                v.push_back (x);
            };
            add (QMaj,    { { 0, 1.0f }, { 4, 0.85f }, { 7, 0.8f } }, 0.0f);
            add (QMin,    { { 0, 1.0f }, { 3, 0.85f }, { 7, 0.8f } }, 0.0f);
            add (Q7,      { { 0, 1.0f }, { 4, 0.8f }, { 7, 0.7f }, { 10, 0.7f } }, -0.03f);
            add (QMaj7,   { { 0, 1.0f }, { 4, 0.8f }, { 7, 0.7f }, { 11, 0.7f } }, -0.03f);
            add (QMin7,   { { 0, 1.0f }, { 3, 0.8f }, { 7, 0.7f }, { 10, 0.7f } }, -0.02f);
            add (QMin9,   { { 0, 1.0f }, { 3, 0.75f }, { 7, 0.6f }, { 10, 0.65f }, { 2, 0.6f } }, -0.06f);
            add (QMaj9,   { { 0, 1.0f }, { 4, 0.75f }, { 7, 0.6f }, { 11, 0.65f }, { 2, 0.6f } }, -0.06f);
            add (QSus4,   { { 0, 1.0f }, { 5, 0.85f }, { 7, 0.8f } }, -0.05f);
            add (QSus2,   { { 0, 1.0f }, { 2, 0.85f }, { 7, 0.8f } }, -0.06f);
            add (QDim,    { { 0, 1.0f }, { 3, 0.85f }, { 6, 0.8f } }, -0.08f);
            add (QHalfDim,{ { 0, 1.0f }, { 3, 0.8f }, { 6, 0.7f }, { 10, 0.7f } }, -0.07f);
            add (Q9,      { { 0, 1.0f }, { 4, 0.75f }, { 7, 0.6f }, { 10, 0.65f }, { 2, 0.6f } }, -0.07f);
            return v;
        }();
        return t;
    }

    float cosine (const float* a, const float* b)
    {
        float ab = 0, aa = 0, bb = 0;
        for (int i = 0; i < 12; ++i) { ab += a[i] * b[i]; aa += a[i] * a[i]; bb += b[i] * b[i]; }
        return (aa > 0 && bb > 0) ? ab / std::sqrt (aa * bb) : 0.0f;
    }
}

int detectChord (const float weights[12], int bassPc, ChordGuess* out, int maxOut)
{
    float total = 0; for (int i = 0; i < 12; ++i) total += weights[i];
    if (total <= 1e-9f || maxOut <= 0) return 0;
    float norm[12];
    for (int i = 0; i < 12; ++i) norm[i] = weights[i] / total;

    constexpr int maxCand = 12 * 12 * 2;
    ChordGuess cand[maxCand];
    int n = 0;
    for (auto& t : templates())
        for (int r = 0; r < 12; ++r)
        {
            float rot[12];
            for (int i = 0; i < 12; ++i) rot[(i + r) % 12] = t.w[i];
            float s = cosine (norm, rot) + t.prior;
            // energy that the chord can't explain
            float outside = 0; for (int i = 0; i < 12; ++i) if (rot[i] == 0.0f) outside += norm[i];
            s -= outside * 0.35f;
            if (bassPc >= 0)
            {
                if (bassPc == r) s += 0.12f;
                else if (rot[bassPc] > 0) s += 0.02f;   // inversion: bass is a chord tone
                else s -= 0.05f;
            }
            Chord c; c.root = r; c.quality = t.quality;
            if (bassPc >= 0 && bassPc != r && rot[bassPc] > 0) c.bass = bassPc;
            if (n < maxCand) cand[n++] = { c, s };
        }
    std::partial_sort (cand, cand + std::min (n, maxOut * 3), cand + n, [] (const ChordGuess& a, const ChordGuess& b) { return a.score > b.score; });
    // keep distinct roots/qualities for the alternatives
    int k = 0;
    for (int i = 0; i < n && k < maxOut; ++i)
    {
        bool dup = false;
        for (int j = 0; j < k; ++j)
            if (out[j].chord.root == cand[i].chord.root && isMinorish (out[j].chord.quality) == isMinorish (cand[i].chord.quality)
                && (seventhOf (out[j].chord.quality) >= 0) == (seventhOf (cand[i].chord.quality) >= 0))
                dup = true;
        if (! dup) out[k++] = cand[i];
    }
    return k;
}

Chord chordFromNotes (const bool held[128])
{
    float w[12] {};
    int lowest = -1, count = 0;
    for (int n = 0; n < 128; ++n)
        if (held[n])
        {
            w[n % 12] += 1.0f;
            if (lowest < 0) lowest = n;
            ++count;
        }
    Chord c;
    if (count == 0) return c;
    if (count == 1) { c.root = lowest % 12; c.quality = QMaj; return c; }  // single note: treat as root (power chord)
    if (count == 2)
    {   // two notes: root + interval
        int hi = -1; for (int n = 127; n >= 0; --n) if (held[n]) { hi = n; break; }
        const int iv = (hi - lowest) % 12;
        c.root = lowest % 12;
        c.quality = iv == 3 ? QMin : iv == 4 ? QMaj : iv == 10 ? QMin7 : iv == 11 ? QMaj7 : iv == 9 ? QMin : QMaj;
        if (iv == 9 || iv == 8) { c.root = hi % 12; c.quality = iv == 9 ? QMaj : QMin; c.bass = lowest % 12; } // 6th = inversion
        return c;
    }
    ChordGuess g[1];
    if (detectChord (w, lowest % 12, g, 1) > 0) c = g[0].chord;
    return c;
}

//==============================================================================
KeyGuess detectKey (const float weights[12])
{
    // Krumhansl-Kessler key profiles
    static const float maj[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    static const float min[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
    auto corr = [] (const float* x, const float* p, int r)
    {
        float mx = 0, mp = 0;
        for (int i = 0; i < 12; ++i) { mx += x[i]; mp += p[i]; }
        mx /= 12; mp /= 12;
        float sxy = 0, sxx = 0, syy = 0;
        for (int i = 0; i < 12; ++i)
        {
            const float a = x[(i + r) % 12] - mx, b = p[i] - mp;
            sxy += a * b; sxx += a * a; syy += b * b;
        }
        return (sxx > 0 && syy > 0) ? sxy / std::sqrt (sxx * syy) : 0.0f;
    };
    float best = -2, second = -2; KeyGuess k;
    for (int r = 0; r < 12; ++r)
        for (int m = 0; m < 2; ++m)
        {
            const float c = corr (weights, m ? min : maj, r);
            if (c > best) { second = best; best = c; k.root = r; k.minor = m == 1; }
            else if (c > second) second = c;
        }
    k.confidence = std::clamp ((best - second) * 6.0f + std::max (0.0f, best) * 0.5f, 0.0f, 1.0f);
    return k;
}

int simplifyQuality (const Chord& c, const float w[12])
{
    if (! c.valid()) return c.quality;
    const float root = std::max (1e-9f, w[c.root]);
    auto rel = [&] (int iv) { return w[(c.root + iv) % 12] / root; };
    int q = c.quality;
    if (ninthOf (q) >= 0 && rel (2) < 0.5f)
        q = q == QMin9 ? QMin7 : q == QMaj9 ? QMaj7 : Q7;
    if (seventhOf (q) >= 0 && ninthOf (q) < 0 && q != QHalfDim && rel (seventhOf (q)) < 0.4f)
        q = isMinorish (q) ? QMin : QMaj;
    return q;
}

KeyGuess keyFromChords (const ChordTrack& t, const float weights[12])
{
    static const int maj[] = { 0, 2, 4, 5, 7, 9, 11 }, minr[] = { 0, 2, 3, 5, 7, 8, 10 };
    KeyGuess chroma = detectKey (weights);
    double total = 0; for (auto& sp : t) if (sp.chord.valid()) total += sp.length;
    if (total <= 0) return chroma;
    double best = -1e9, second = -1e9; KeyGuess k = chroma;
    for (int r = 0; r < 12; ++r)
        for (int m = 0; m < 2; ++m)
        {
            const int* sc = m ? minr : maj;
            auto inScale = [&] (int pc) { const int rel = ((pc - r) % 12 + 12) % 12; for (int i = 0; i < 7; ++i) if (sc[i] == rel) return true; return false; };
            double score = 0;
            bool first = true;
            for (auto& sp : t)
            {
                if (! sp.chord.valid()) continue;
                int in = 0, cnt = 0;
                for (int iv : intervalsOf (sp.chord.quality)) { ++cnt; if (inScale (sp.chord.root + iv)) ++in; }
                const double w = sp.length / total;
                score += w * (double) in / cnt;
                const bool tonic = sp.chord.root == r && isMinorish (sp.chord.quality) == (m == 1);
                if (tonic) score += 0.35 * w + (first ? 0.15 : 0.0);
                first = false;
            }
            if (m == (chroma.minor ? 1 : 0) && r == chroma.root) score += 0.08;
            if (score > best) { second = best; best = score; k.root = r; k.minor = m == 1; }
            else if (score > second) second = score;
        }
    k.confidence = (float) std::clamp ((best - second) * 4.0 + 0.4, 0.0, 1.0);
    return k;
}

//==============================================================================
// Style bits, same order as styleNames()
enum : unsigned { bTech = 1u << 0, bLatin = 1u << 1, bMinDeep = 1u << 2, bMinBass = 1u << 3, bDisco = 1u << 4,
                  bUKG = 1u << 5, bPiano = 1u << 6, bAfro = 1u << 7, bMiami = 1u << 8, bProg = 1u << 9, bAll = 0x3ff };

const std::vector<Progression>& progressions()
{
    static const std::vector<Progression> p =
    {
        { "Key only (no chords)", "the old LowRoll way: stay on the key's tonic", true, {}, bAll },
        { "i  vamp", "one minor chord all the way: classic tech and afro groove", true, { { 0, QMin7 } }, bTech | bMinDeep | bMinBass | bAfro | bMiami | bLatin },
        { "i7 - iv7", "two minor 7ths, deep and rolling", true, { { 0, QMin7 }, { 5, QMin7 } }, bTech | bMinDeep | bUKG | bAfro },
        { "i7 - v7", "Kerri Chandler style minor 7th pair", true, { { 0, QMin7 }, { 7, QMin7 } }, bTech | bMinDeep | bUKG | bDisco },
        { "i7 - v7 - iv7", "deep house three-chord loop", true, { { 0, QMin7 }, { 7, QMin7 }, { 5, QMin7 }, { 5, QMin7 } }, bMinDeep | bUKG | bTech },
        { "i - VII", "minor to the flat seven, tense and simple", true, { { 0, QMin }, { 10, QMaj } }, bTech | bAfro | bMiami | bLatin | bMinBass },
        { "i - VI - III - VII", "the big minor loop for progressive and afro", true, { { 0, QMin }, { 8, QMaj }, { 3, QMaj }, { 10, QMaj } }, bProg | bAfro | bTech | bLatin },
        { "i - VII - VI - VII", "rolling minor, latin and progressive", true, { { 0, QMin }, { 10, QMaj }, { 8, QMaj }, { 10, QMaj } }, bLatin | bProg | bAfro },
        { "i9 - VImaj7", "deep minor 9 to major 7", true, { { 0, QMin9 }, { 8, QMaj7 } }, bMinDeep | bUKG | bAfro | bPiano },
        { "i7 - iv7 - v7 - i7", "garage minor 7th walk", true, { { 0, QMin7 }, { 5, QMin7 }, { 7, QMin7 }, { 0, QMin7 } }, bUKG | bDisco },
        { "i7 - VImaj7 - IIImaj7 - ii7", "amapiano jazz loop (as in the NI amapiano guide)", true, { { 0, QMin7 }, { 8, QMaj7 }, { 3, QMaj7 }, { 2, QMin7 } }, bPiano | bAfro },
        { "ii7 - V7 - Imaj7 - vi7", "jazzy major turnaround", false, { { 2, QMin7 }, { 7, Q7 }, { 0, QMaj7 }, { 9, QMin7 } }, bUKG | bPiano | bDisco },
        { "Imaj7 - vi7 - ii7 - V7", "soulful disco / garage cycle", false, { { 0, QMaj7 }, { 9, QMin7 }, { 2, QMin7 }, { 7, Q7 } }, bDisco | bUKG | bPiano },
        { "Imaj7 - IVmaj7", "two major 7ths, sunny disco", false, { { 0, QMaj7 }, { 5, QMaj7 } }, bDisco | bPiano | bProg },
        { "I - V - vi - IV", "the anthem loop", false, { { 0, QMaj }, { 7, QMaj }, { 9, QMin }, { 5, QMaj } }, bProg | bDisco },
        { "vi - IV - I - V", "emotional major loop for progressive", false, { { 9, QMin }, { 5, QMaj }, { 0, QMaj }, { 7, QMaj } }, bProg | bAfro },
        { "Imaj7 - iii7 - vi7 - IVmaj7", "amapiano / deep major", false, { { 0, QMaj7 }, { 4, QMin7 }, { 9, QMin7 }, { 5, QMaj7 } }, bPiano | bAfro },
        { "i7 (dorian) - IV7", "funky dorian vamp", true, { { 0, QMin7 }, { 5, Q7 } }, bDisco | bLatin | bTech },
    };
    return p;
}

ChordTrack progressionTrack (int progIndex, int keyRoot, int bars)
{
    ChordTrack t;
    const auto& list = progressions();
    if (progIndex <= 0 || progIndex >= (int) list.size()) return t;
    const auto& pr = list[(size_t) progIndex];
    const int n = (int) pr.steps.size();
    if (n == 0) return t;
    const double loop = bars * 4.0;
    // one chord per bar; squeeze to two beats each if the loop is shorter than the progression
    double per = std::max (2.0, std::min (4.0 * std::max (1, bars / n), loop / n));
    if (n * per > loop) per = std::max (2.0, loop / n);
    double at = 0.0;
    int i = 0;
    while (at < loop - 1e-6)
    {
        const auto& st = pr.steps[(size_t) (i % n)];
        ChordSpan s;
        s.start = at;
        s.length = std::min (per, loop - at);
        s.chord.root = (keyRoot + st.degree) % 12;
        s.chord.quality = st.quality;
        t.push_back (s);
        at += per; ++i;
    }
    return t;
}
}
