// LowRoll bassline engine, v2: chord-aware.
//
// 1. Rhythm: each bar comes from the style's templates (16 steps), kept clear of the kick
//    (unless the template is written to play with it), thinned or filled by Density,
//    with ghost notes and phrase-end fills.
// 2. Roles: every note gets a job - root, fifth, octave, third, seventh, ninth, approach,
//    passing or walk - from the template, the style's habits, the Complexity knob, and the
//    chords (the first note under a new chord states its root; the note before a change can
//    lead into it).
// 3. Pitch: roles become notes from the chord playing at that moment (or the key's tonic when
//    there are no chords), in a register that moves smoothly from chord to chord.
// Every random choice comes from a stream seeded by (Roll, aspect, bar motif, step), so the same
// settings always give the same bassline, repeated motif bars keep their shape over new chords,
// and moving one knob doesn't reroll the rest.

#include "Engine.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <utility>

namespace lowroll
{
namespace
{
    //==========================================================================
    struct Rng
    {
        uint64_t state;
        explicit Rng (const std::string& key)
        {
            uint32_t h = 2166136261u;
            for (char ch : key) h = (h ^ (uint32_t) (unsigned char) ch) * 16777619u;
            state = (uint64_t) h * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull;
        }
        uint64_t nextU64()
        {
            uint64_t z = (state += 0x9E3779B97F4A7C15ull);
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            return z ^ (z >> 31);
        }
        double next() { return (double) (nextU64() >> 11) * (1.0 / 9007199254740992.0); }
        int index (int n) { return (int) (next() * n) % std::max (1, n); }
    };
    Rng rngFor (int seed, const std::string& a, const std::string& b = {}) { return Rng (std::to_string (seed) + "|" + a + "|" + b); }

    //==========================================================================
    struct Tone { char role; double weight; };
    enum FillType { FillScale = 0, FillChromatic, FillOctave, FillLogDrum };

    struct Style
    {
        std::vector<std::string> templates; // x = auto note, r/f/o/t/s/n/a/p = note with that role, - = held, . = rest; '!' prefix = plays with the kick
        std::vector<int> kick;
        std::vector<Tone> tones;
        double maxLen, ghost, slide;
        int motifBars;
        double kickSpace;
        double anticipate; int antWindow; // chance (and window in 16ths) that a note just before a chord change already plays the next chord
        double approach;                  // chance the last note before a chord change leads into it
        bool flat7;                       // "seventh" on a plain triad becomes the minor 7th
        int fillType;
        int pitchVariety;                 // max different pitches per motif (0 = any)
        float swing, complexity;
        float vBeat, vEighth, vSixteenth; // velocity profile
    };

    // Templates and settings come from docs/GENRES.md (sources listed there).
    const std::vector<Style>& styles()
    {
        static const std::vector<Style> s =
        {
            // Tech House: offbeat 16ths, the rolling root/5th/octave figure, chromatic walk fills
            { { "..r...x...r...x.", "..r..xx...r..xx.", "..x.x.r...x.x..a", "...r..x...r..xx.",
                ".rx...x..rx...x.", "..r...rx..r...xa", "!r...frorr...fror", "!r...frorr..xfro.", "..r-..x-..r-..xa" },
              { 0, 4, 8, 12 },
              { { 'r', 8 }, { 'o', 3 }, { 'f', 3 }, { 't', 1.5 }, { 's', 1.5 }, { 'p', 1 }, { 'n', 0.3 } },
              2.0, 0.25, 0.5, 1, 0.9, 0.15, 1, 0.55, true, FillChromatic, 0, 0.28f, 0.35f, 0.87f, 0.74f, 0.62f },
            // Latin Tech House: tumbao (2& and 4) and clave-locked figures, anticipating the next chord
            { { "!......r-----r---", "...r..r.....r..a", "!r..x..x...x.x...", "..r..r..r...r.r.",
                "...x..r...x.r...", "..r..r....r.rr..", "!x..x..r-..x.r-.." },
              { 0, 4, 8, 12 },
              { { 'r', 9 }, { 'f', 4 }, { 'o', 2 }, { 't', 2 }, { 's', 1.2 }, { 'p', 1 } },
              4.0, 0.3, 0.4, 2, 0.8, 0.55, 2, 0.4, true, FillScale, 0, 0.32f, 0.4f, 0.85f, 0.78f, 0.66f },
            // Minimal Deep Tech: few long sliding notes, or the 3-note rolling figure
            { { "..r-------x--...", "..r----..x--x---", "...r---...x---..", "..r---x---..x---",
                "..r-----..o-x---", "!r...frorr...fror", "...r----..x--x--" },
              { 0, 4, 8, 12 },
              { { 'r', 12 }, { 'f', 3 }, { 'o', 1.5 }, { 's', 1.5 }, { 't', 1 }, { 'p', 0.6 } },
              8.0, 0.1, 0.8, 2, 0.95, 0.1, 1, 0.35, true, FillScale, 0, 0.24f, 0.3f, 0.82f, 0.76f, 0.65f },
            // Minimal Bass: short bouncy sub notes, lots of space
            { { "..r.......x.....", "...r......x..x..", "..r....x..x.....", "......r...x..x..",
                "..r...x.......x.", "...r.....x...x.." },
              { 0, 4, 8, 12 },
              { { 'r', 14 }, { 'o', 3 }, { 'f', 2 }, { 't', 0.5 }, { 's', 0.5 } },
              1.0, 0.15, 0.25, 1, 1.0, 0.0, 1, 0.2, true, FillOctave, 0, 0.2f, 0.2f, 0.85f, 0.8f, 0.7f },
            // Funk / Disco House: plays with the kick, octave jumps, b7, 16th push into chord changes
            { { "!r.o.r.o.r.o.r.o.", "!r.rr..o.r.rr..o.", "!r..o.ro.r..o.r.a", "!r.o..r.r.o..r.x.",
                "!rr.o.r.r..o.r.o.", "!r..r.o.r..r.o.r.", "!r.x.o.x.r.x.o.x.", "!r.o.r.or.o.r.o.p" },
              { 0, 4, 8, 12 },
              { { 'r', 8 }, { 'o', 7 }, { 'f', 3 }, { 's', 2.5 }, { 't', 2 }, { 'p', 1.5 } },
              1.0, 0.3, 0.25, 2, 0.15, 0.65, 1, 0.45, true, FillScale, 0, 0.16f, 0.5f, 0.86f, 0.72f, 0.66f },
            // UK Garage: long subby notes with slides over a 2-step kick, phrases from very few notes
            { { "!x---..x-..x---x.", "!x--x..x---..x-x.", "..x--x....x--x..", "!x-----x-..x-x---",
                "!x--..x-x..x---..", "..x---x-..x--.x-" },
              { 0, 10 },
              { { 'r', 9 }, { 'f', 3 }, { 't', 2.5 }, { 's', 2.5 }, { 'o', 2 }, { 'n', 1 }, { 'p', 1 } },
              6.0, 0.15, 0.9, 4, 0.7, 0.3, 1, 0.3, true, FillScale, 3, 0.52f, 0.45f, 0.85f, 0.75f, 0.68f },
            // Amapiano: log drum talking around the beat, 3rds/5ths/octave leaps, glide
            { { "x..x...x..x..x..", "...x..x...x..x.x", "x..x..x...xx..x.", "..x..x.x..x...x.",
                "x...x..x..x.x...", "...x...x.xx..x..", "x..x...x.x...x.x", "x..x...x..x..xx." },
              { 0, 4, 8, 12 },
              { { 'r', 9 }, { 't', 4 }, { 'f', 4 }, { 'o', 4 }, { 's', 2 }, { 'n', 1 }, { 'p', 1 } },
              2.0, 0.3, 0.95, 2, 0.35, 0.3, 1, 0.35, false, FillLogDrum, 0, 0.36f, 0.5f, 0.84f, 0.78f, 0.7f },
            // Afro House: rolling syncopated motif with 3-against-4 groupings and passing notes
            { { "..x..x..x..x..x.", "x..x..x...x..x..", "..x..x....x..x..", ".x..x..x..x..x..",
                "..x...x..x..x...", "...x..x...x..x.x", "x-.x..x-..x..x..", "..x..x..x...x-..", "!r..x..x..x..x..." },
              { 0, 4, 8, 12 },
              { { 'r', 10 }, { 'f', 3.5 }, { 'o', 2 }, { 't', 2 }, { 'p', 2 }, { 's', 1.5 } },
              2.5, 0.25, 0.5, 2, 0.7, 0.25, 1, 0.4, true, FillScale, 0, 0.24f, 0.4f, 0.82f, 0.76f, 0.68f },
            // Miami Bass: the bass IS the 808 kick - long booming notes on the electro kick
            { { "x-----x---x-----", "x-----x---x---x-", "x--x--x---x-----", "x-----x-x-x-----",
                "x-----x---x--x--", "x---------x-x---", "x-----x---x-x-x-", "x--x------x--x--" },
              { 0, 6, 10 },
              { { 'r', 14 }, { 'o', 3 }, { 'f', 2 }, { 's', 0.8 }, { 't', 0.5 } },
              8.0, 0.05, 0.4, 1, 0.0, 0.0, 1, 0.15, true, FillOctave, 0, 0.04f, 0.15f, 0.9f, 0.85f, 0.8f },
            // Progressive House: offbeat 8ths, rolling 16ths, 3+3+2 syncopation
            { { ".xxx.xxx.xxx.xxx", "..x...x...x...x.", "..xx..xx..xx..xx", "x..x..x.x..x..x.",
                ".xx..xx..xx..xx.", "..x..x.x..x..x.x", ".xxx.xxx.xxx.x.x", "..x.x.x...x.x.x." },
              { 0, 4, 8, 12 },
              { { 'r', 14 }, { 'o', 4 }, { 'f', 2 }, { 't', 1 }, { 's', 0.8 }, { 'p', 0.5 } },
              1.0, 0.05, 0.15, 2, 0.95, 0.1, 1, 0.3, false, FillScale, 0, 0.04f, 0.25f, 0.82f, 0.74f, 0.7f },
        };
        return s;
    }

    const std::vector<std::vector<int>>& scales()
    {
        static const std::vector<std::vector<int>> s =
        {
            { 0, 2, 3, 5, 7, 8, 10 },  // Minor
            { 0, 2, 3, 5, 7, 9, 10 },  // Dorian
            { 0, 1, 3, 5, 7, 8, 10 },  // Phrygian
            { 0, 2, 4, 5, 7, 9, 11 },  // Major
            { 0, 2, 4, 5, 7, 9, 10 },  // Mixolydian
            { 0, 2, 3, 5, 7, 8, 11 },  // Harmonic minor
            { 0, 3, 5, 7, 10 },        // Minor pentatonic
            { 0, 2, 4, 7, 9 },         // Major pentatonic
        };
        return s;
    }

    constexpr int lowRoot = 31; // MIDI G1: roots sit around G1 - G2

    //==========================================================================
    struct Ev { int step; int hold; bool ghost; char role; bool withKick; };

    bool contains (const std::vector<int>& v, int x) { return std::find (v.begin(), v.end(), x) != v.end(); }

    double stepWeight (int step, const std::vector<int>& kick, double kickSpace)
    {
        static const double w[] = { 0.35, 0.45, 1.0, 0.6 };
        double v = w[step % 4];
        if (contains (kick, step)) v *= (1.0 - 0.95 * kickSpace);
        return v;
    }

    void sortEvents (std::vector<Ev>& e) { std::stable_sort (e.begin(), e.end(), [] (const Ev& a, const Ev& b) { return a.step < b.step; }); }

    void trimHolds (std::vector<Ev>& events, int barSteps)
    {
        for (size_t i = 0; i < events.size(); ++i)
        {
            const int next = i + 1 < events.size() ? events[i + 1].step : barSteps;
            events[i].hold = std::max (1, std::min (events[i].hold, next - events[i].step));
        }
    }

    std::vector<Ev> parseTemplate (std::string t, int barSteps)
    {
        bool withKick = false;
        if (! t.empty() && t[0] == '!') { withKick = true; t = t.substr (1); }
        std::vector<Ev> base;
        for (int i = 0; i < (int) t.size(); ++i)
        {
            const char c = t[(size_t) i];
            if (c == '.' || c == '-') continue;
            int hold = 1;
            for (int j = i + 1; j < (int) t.size() && t[(size_t) j] == '-'; ++j) ++hold;
            base.push_back ({ i, hold, false, (char) (c == 'x' ? 0 : c), withKick });
        }
        // fit a 16-step template to bars of other lengths (3/4 = 12 steps, 5/4 = 20 ...)
        std::vector<Ev> out;
        for (auto e : base) if (e.step < barSteps) out.push_back (e);
        for (int extra = 16; extra < barSteps; extra += 16)
            for (auto e : base) if (e.step + extra < barSteps) { e.step += extra; out.push_back (e); }
        trimHolds (out, barSteps);
        return out;
    }

    //==========================================================================
    std::vector<Ev> buildBarRhythm (const Style& style, int seed, const std::string& tag, double density,
                                    const std::vector<int>& kick, double kickSpace, int barSteps)
    {
        auto rng = rngFor (seed, "rhythm", tag);
        auto events = parseTemplate (style.templates[(size_t) rng.index ((int) style.templates.size())], barSteps);

        // Keep notes off the kick (unless the template plays with it): move them a 16th or two later, or drop them
        std::vector<Ev> kept;
        std::set<int> taken;
        for (auto ev : events)
        {
            const int s = ev.step;
            if (! ev.withKick && contains (kick, s) && (kickSpace > 0.95 || rng.next() < kickSpace))
            {
                bool moved = false;
                for (int cand : { s + 2, s + 1, s + 3 })
                    if (cand < barSteps && ! contains (kick, cand) && taken.count (cand) == 0)
                    { ev.step = cand; moved = true; break; }
                if (! moved) continue;
            }
            if (taken.count (ev.step)) continue;
            taken.insert (ev.step);
            kept.push_back (ev);
        }
        events = kept;
        sortEvents (events);
        trimHolds (events, barSteps);

        // Density: below 0.5 thin out the weakest notes, above 0.5 add notes on good steps
        auto drng = rngFor (seed, "density", tag);
        std::vector<std::pair<double, Ev>> keyed;
        for (auto& e : events)
            keyed.push_back ({ stepWeight (e.step, kick, kickSpace) + drng.next() * 0.5 + (e.role ? 0.4 : 0.0), e });

        if (density < 0.5 && events.size() > 1)
        {
            const double keepFrac = 0.35 + density * 1.3;
            const size_t keepN = (size_t) std::max (1, (int) std::lround ((double) events.size() * keepFrac));
            std::stable_sort (keyed.begin(), keyed.end(), [] (auto& a, auto& b) { return a.first > b.first; });
            events.clear();
            for (size_t i = 0; i < keepN && i < keyed.size(); ++i) events.push_back (keyed[i].second);
            sortEvents (events);
        }
        else if (density > 0.5)
        {
            std::set<int> occupied;
            for (auto& e : events) for (int k = 0; k < e.hold; ++k) occupied.insert (e.step + k);
            std::vector<std::pair<double, int>> scored;
            for (int s = 0; s < barSteps; ++s)
                if (! occupied.count (s)) scored.push_back ({ stepWeight (s, kick, kickSpace) + drng.next() * 0.6, s });
            std::stable_sort (scored.begin(), scored.end(), [] (auto& a, auto& b) { return a.first > b.first; });
            const int addN = (int) std::lround ((density - 0.5) * 2.0 * std::min (6, (int) scored.size()));
            for (int i = 0; i < addN && i < (int) scored.size(); ++i)
            {
                const int s = scored[(size_t) i].second;
                if (stepWeight (s, kick, kickSpace) < 0.15) continue;
                events.push_back ({ s, 1, false, 0, false });
            }
            sortEvents (events);
            trimHolds (events, barSteps);
        }

        // Ghost notes: quiet 16ths right before a main note
        auto grng = rngFor (seed, "ghost", tag);
        std::set<int> starts;
        for (auto& e : events) starts.insert (e.step);
        std::vector<Ev> ghosts;
        for (auto& e : events)
        {
            const int g = e.step - 1;
            if (g >= 0 && ! starts.count (g) && ! contains (kick, g) && grng.next() < style.ghost * (0.5 + density))
            {
                int prevEnd = 0;
                for (auto& x : events) if (x.step < g) prevEnd = std::max (prevEnd, x.step + x.hold);
                if (prevEnd <= g) { ghosts.push_back ({ g, 1, true, RGhost, false }); starts.insert (g); }
            }
        }
        events.insert (events.end(), ghosts.begin(), ghosts.end());
        sortEvents (events);
        if (events.empty()) events.push_back ({ 2, 1, false, RRoot, false });
        return events;
    }

    std::vector<Ev> addFill (std::vector<Ev> events, const Style& style, int seed, const std::string& tag,
                             const std::vector<int>& kick, double kickSpace, int barSteps)
    {
        auto rng = rngFor (seed, "fill", tag);
        const int from = barSteps - 4;
        std::vector<Ev> kept;
        for (auto& e : events) if (e.step < from) kept.push_back (e);
        events = kept;

        std::vector<std::pair<int, char>> fill;
        switch (style.fillType)
        {
            case FillChromatic: fill = { { from, RWalk }, { from + 1, RWalk }, { from + 2, RWalk }, { from + 3, RWalk } }; break; // 4-note chromatic walk into the next root
            case FillOctave:    fill = rng.next() < 0.5 ? std::vector<std::pair<int, char>> { { from + 1, ROctave }, { from + 3, RRoot } }
                                                        : std::vector<std::pair<int, char>> { { from + 2, ROctave }, { from + 3, ROctave } }; break;
            case FillLogDrum:   fill = { { from + 2, ROctave }, { from + 3, RFifth } }; break; // extra hits on the "and of 4"
            default:
            {
                static const std::vector<std::vector<int>> opts = { { 1, 3 }, { 0, 2, 3 }, { 2, 3 }, { 1, 2, 3 } };
                for (int o : opts[(size_t) rng.index ((int) opts.size())]) fill.push_back ({ from + o, RWalk });
            }
        }
        std::set<int> starts;
        for (auto& e : events) starts.insert (e.step);
        for (auto& f : fill)
            if (f.first >= 0 && f.first < barSteps && ! starts.count (f.first) && ! (contains (kick, f.first) && kickSpace > 0.8 && style.fillType != FillChromatic))
                events.push_back ({ f.first, 1, false, f.second, false });
        sortEvents (events);
        trimHolds (events, barSteps);
        return events;
    }

    //==========================================================================
    char weightedRole (Rng& rng, const Style& style, double complexity)
    {
        const double c = std::clamp (complexity, 0.0, 1.0);
        auto factor = [c] (char r)
        {
            switch (r)
            {
                case RRoot: case ROctave: return 1.3 - 0.6 * c;
                case RFifth: return std::min (1.0, c * 2.5);
                default: return 2.0 * c;   // thirds, sevenths, ninths, passing notes
            }
        };
        double total = 0;
        for (auto& t : style.tones) total += t.weight * factor (t.role);
        double x = rng.next() * total;
        for (auto& t : style.tones)
        {
            x -= t.weight * factor (t.role);
            if (x <= 0) return t.role;
        }
        return RRoot;
    }

    Chord tonicChord (int key, int scale)
    {
        const auto& sc = scales()[(size_t) std::clamp (scale, 0, (int) scales().size() - 1)];
        Chord c; c.root = key;
        const bool minor = std::find (sc.begin(), sc.end(), 3) != sc.end() && std::find (sc.begin(), sc.end(), 4) == sc.end();
        c.quality = minor ? QMin : QMaj;
        return c;
    }

    int nearestPitch (int pc, int near, int lo, int hi)
    {
        int best = -1;
        for (int p = lo; p <= hi; ++p)
            if (((p % 12) + 12) % 12 == pc && (best < 0 || std::abs (p - near) < std::abs (best - near)))
                best = p;
        return best < 0 ? lo + ((pc - lo) % 12 + 12) % 12 : best;
    }

    int scaleStep (int pitch, int dir, int key, const std::vector<int>& sc)
    {
        for (int k = 1; k <= 12; ++k)
        {
            const int p = pitch + dir * k;
            const int rel = ((p - key) % 12 + 12) % 12;
            if (std::find (sc.begin(), sc.end(), rel) != sc.end()) return p;
        }
        return pitch + dir * 2;
    }
}

//==============================================================================
int followPitch (const Note& n, const Chord& c, int octave, int& prevRootPitch)
{
    const int regLo = lowRoot + 12 * octave;
    if (prevRootPitch < 0) prevRootPitch = regLo + 5;
    const int rootP = nearestPitch (c.bassPc(), prevRootPitch, regLo - 2, regLo + 13);
    prevRootPitch = rootP;
    const int q = c.quality;
    int p;
    switch (n.role)
    {
        case RRoot:    p = rootP; break;
        case ROctave:  p = rootP + 12; break;
        case RFifth:   p = rootP + fifthOf (q); if (p > regLo + 16) p -= 12; break;
        case RThird:   p = rootP + thirdOf (q); break;
        case RSeventh: p = rootP + (seventhOf (q) >= 0 ? seventhOf (q) : (isMinorish (q) ? 10 : 12)); break;
        case RNinth:   p = rootP + 14; if (p > regLo + 20) p -= 12; break;
        default:       p = rootP + n.rel; break; // approach / passing / walk / ghost keep their offset
    }
    return std::clamp (p, 12, 96);
}

Pattern generate (const Settings& s)
{
    const auto& style = styles()[(size_t) std::clamp (s.style, 0, (int) styles().size() - 1)];
    const auto& scale = scales()[(size_t) std::clamp (s.scale, 0, (int) scales().size() - 1)];
    const int bars = std::max (1, s.bars);
    const int seed = s.roll;
    const int barSteps = std::clamp (s.stepsPerBar, 4, 32);
    constexpr double stepBeats = 0.25;
    const double loopBeats = bars * barSteps * stepBeats;

    std::vector<int> kick;
    switch (s.kickMode)
    {
        case 1:  kick = { 0, 4, 8, 12 }; break;
        case 2:  kick = { 0, 10 }; break;
        case 3:  kick = {}; break;
        case 4:  kick = { 0, 6, 10 }; break;
        default: kick = style.kick; break;
    }
    if (barSteps != 16)
    {   // fit the kick to the bar length (four-on-the-floor keeps one per beat)
        std::vector<int> k2;
        const bool fourFloor = kick == std::vector<int> { 0, 4, 8, 12 };
        if (fourFloor) for (int st = 0; st < barSteps; st += 4) k2.push_back (st);
        else for (int st : kick) if (st < barSteps) k2.push_back (st);
        kick = k2;
    }
    // The knob sets how much space you want; the style decides how strictly it applies
    const double kickSpace = s.kickSpace * std::sqrt (style.kickSpace);

    // ---- 1. rhythm ----
    struct Bar { std::vector<Ev> events; std::string tag; bool fill; };
    std::vector<Bar> phrase;
    const int motifBars = std::min (style.motifBars, bars);
    for (int b = 0; b < bars; ++b)
    {
        std::string tag = "m" + std::to_string (b % motifBars);
        auto events = buildBarRhythm (style, seed, tag, s.density, kick, kickSpace, barSteps);
        const bool isFill = s.fills && bars >= 2 && (b % 4 == 3 || (bars == 2 && b == 1));
        if (isFill)
        {
            const std::string fillTag = "f" + std::to_string (b / 4);
            events = addFill (events, style, seed, fillTag, kick, kickSpace, barSteps);
            tag += fillTag;
        }
        phrase.push_back ({ events, tag, isFill });
    }

    struct Flat { int absStep; int held; bool ghost; char role; std::string tag; int stepInBar; bool withKick; };
    std::vector<Flat> flat;
    for (int b = 0; b < bars; ++b)
        for (auto& e : phrase[(size_t) b].events)
            flat.push_back ({ b * barSteps + e.step, e.hold, e.ghost, e.role, phrase[(size_t) b].tag, e.step, e.withKick });

    // ---- chords: from the track, or the key's tonic ----
    const Chord keyChord = tonicChord (s.key, s.scale);
    auto chordAtBeat = [&] (double beat) -> Chord
    {
        if (auto* span = chordAt (s.chords, beat, loopBeats))
            if (span->chord.valid()) return span->chord;
        return keyChord;
    };
    // beat where the chord after `beat` starts (loopBeats if none)
    auto nextChangeAfter = [&] (double beat) -> double
    {
        double best = loopBeats;
        for (auto& sp : s.chords) if (sp.start > beat + 1e-6 && sp.start < best) best = sp.start;
        if (best >= loopBeats && ! s.chords.empty() && s.chords.size() > 1) best = loopBeats; // wraps to the first chord
        return best;
    };

    // ---- 2. roles ----
    std::vector<char> roles (flat.size());
    std::vector<bool> anticipated (flat.size(), false);
    {
        std::set<double> chordStartsSeen;
        // limit pitch variety per motif (garage writes long phrases from three notes)
        std::vector<char> allowed;
        if (style.pitchVariety > 0)
        {
            auto vr = rngFor (seed, "variety");
            allowed.push_back (RRoot);
            while ((int) allowed.size() < style.pitchVariety)
            {
                const char r = weightedRole (vr, style, std::max (0.5, (double) s.complexity));
                if (std::find (allowed.begin(), allowed.end(), r) == allowed.end()) allowed.push_back (r);
                if (allowed.size() > 6) break;
            }
        }
        for (size_t i = 0; i < flat.size(); ++i)
        {
            const auto& f = flat[i];
            auto rng = rngFor (seed, "role", f.tag + ":" + std::to_string (f.stepInBar));
            const double beat = f.absStep * stepBeats;
            const double change = nextChangeAfter (beat);
            const double stepsToChange = (change - beat) / stepBeats;
            const auto* span = chordAt (s.chords, beat, loopBeats);
            char role;
            if (f.ghost) role = RGhost;
            else if (f.role == RWalk) role = RWalk;
            else if (! s.chords.empty() && s.chords.size() > 1 && stepsToChange <= style.antWindow && stepsToChange > 0
                     && i + 1 < flat.size() && flat[i + 1].absStep * stepBeats >= change - 1e-6 && rng.next() < style.anticipate)
            {   // a push: this note already lands on the next chord's root
                role = RRoot;
                anticipated[i] = true;
            }
            else if (span != nullptr && chordStartsSeen.count (span->start) == 0 && f.role == 0)
            {   // first note under a new chord states its root
                role = rng.next() < 0.88 ? RRoot : ROctave;
            }
            else if (f.role != 0) role = f.role;
            else if (! s.chords.empty() && s.chords.size() > 1 && i + 1 < flat.size() && flat[i + 1].absStep * stepBeats >= change - 1e-6
                     && stepsToChange <= 4 && rng.next() < style.approach * (0.3 + s.complexity))
                role = RApproach;
            else
            {
                role = weightedRole (rng, style, s.complexity);
                if (! allowed.empty() && std::find (allowed.begin(), allowed.end(), role) == allowed.end())
                    role = allowed[(size_t) rng.index ((int) allowed.size())];
            }
            if (span != nullptr && role != RGhost) chordStartsSeen.insert (span->start);
            roles[i] = role;
        }
    }

    // ---- 3. pitches ----
    const int regLo = lowRoot + 12 * s.octave;
    int prevRootP = nearestPitch (keyChord.root, regLo + 5, regLo - 2, regLo + 13);
    int prevPitch = -1;
    std::vector<int> pitches (flat.size());
    std::vector<int> rels (flat.size());
    auto rootPitchFor = [&] (const Chord& c, int near) { return nearestPitch (c.bassPc(), near, regLo - 2, regLo + 13); };
    auto prng = rngFor (seed, "pitchx");
    for (size_t i = 0; i < flat.size(); ++i)
    {
        const auto& f = flat[i];
        const double beat = f.absStep * stepBeats;
        Chord c = chordAtBeat (anticipated[i] ? nextChangeAfter (beat) + 1e-4 : beat);
        const int rootP = rootPitchFor (c, prevRootP);
        const int q = c.quality;
        // where the line is heading: the next chord's root
        const double change = nextChangeAfter (beat);
        const int nextRootP = rootPitchFor (chordAtBeat (change >= loopBeats ? 0.0 : change + 1e-4), rootP);
        int p = rootP;
        switch (roles[i])
        {
            case RRoot:    p = rootP; break;
            case ROctave:  p = rootP + 12; break;
            case RFifth:   p = rootP + fifthOf (q); if (p > regLo + 16) p -= 12; break;
            case RThird:   p = rootP + thirdOf (q); break;
            case RSeventh: p = rootP + (seventhOf (q) >= 0 ? seventhOf (q) : (isMinorish (q) || style.flat7 ? 10 : 12)); break;
            case RNinth:   p = rootP + 14; if (p > regLo + 20) p -= 12; break;
            case RApproach:
            {
                const double x = prng.next();
                p = x < 0.6 ? nextRootP - 1 : x < 0.75 ? nextRootP + 1 : scaleStep (nextRootP, x < 0.9 ? -1 : 1, s.key, scale);
                break;
            }
            case RPassing:
            {
                const int from = prevPitch < 0 ? rootP : prevPitch;
                const int dir = nextRootP > from ? 1 : nextRootP < from ? -1 : (prng.next() < 0.5 ? 1 : -1);
                p = scaleStep (from, dir, s.key, scale);
                break;
            }
            case RWalk:
            {
                // count walk notes left until the bar ends, walk into the next bar's root
                int left = 0;
                for (size_t j = i; j < flat.size() && roles[j] == RWalk && flat[j].absStep / barSteps == f.absStep / barSteps; ++j) ++left;
                const double barEnd = (f.absStep / barSteps + 1) * barSteps * stepBeats;
                const int target = rootPitchFor (chordAtBeat (barEnd >= loopBeats ? 0.0 : barEnd), rootP);
                if (style.fillType == FillChromatic) p = target - left;
                else { p = target; for (int k = 0; k < left; ++k) p = scaleStep (p, -1, s.key, scale); }
                break;
            }
            case RGhost:
            {   // a dead note repeats the last pitch, unless the chord changed under it
                const bool sameChord = i > 0 && chordAtBeat (flat[i - 1].absStep * stepBeats) == c;
                p = (prevPitch < 0 || ! sameChord) ? rootP : prevPitch;
                break;
            }
            default:       p = rootP; break;
        }
        while (p < 20) p += 12;
        while (p > 84) p -= 12;
        pitches[i] = p;
        rels[i] = p - rootP;
        prevPitch = p;
        if (roles[i] == RRoot) prevRootP = rootP;
    }

    // ---- 4. notes: length, velocity, swing, slides, rolls ----
    Pattern pat;
    pat.bars = bars;
    pat.stepsPerBar = barSteps;
    pat.kickSteps = kick;
    pat.chords = s.chords;

    auto srng = rngFor (seed, "slide");
    auto vrng = rngFor (seed, "vel");
    auto rrng = rngFor (seed, "rolls");
    int lastPitch = -1;
    double prevEndStep = -99;
    const int totalSteps = bars * barSteps;
    for (size_t i = 0; i < flat.size(); ++i)
    {
        const auto& f = flat[i];
        const int nextStep = i + 1 < flat.size() ? flat[i + 1].absStep : totalSteps;
        const int gap = nextStep - f.absStep;
        double baseLen = f.held > 1 ? std::min (f.held, gap) : std::min ((double) gap, style.maxLen);
        if (f.withKick && f.held == 1 && gap <= 2)
        {   // rolling figure: short on the kick, long on the offbeats (Producer School grid)
            const int sib = f.stepInBar % 4;
            baseLen = std::min ((double) gap, sib == 0 ? 0.6 : (sib == 2 ? 1.0 : 0.78));
        }
        double lengthSteps = std::max (0.35, baseLen * (0.25 + 0.75 * s.length));
        if (f.ghost) lengthSteps = std::min (lengthSteps, 0.5);

        const int sib = f.stepInBar;
        const double swingOffset = (sib % 2 == 1) ? s.swing * 0.5 * stepBeats : 0.0;

        Note n;
        n.pitch = pitches[i];
        n.start = f.absStep * stepBeats + swingOffset;
        n.length = lengthSteps * stepBeats;
        n.ghost = f.ghost;
        n.role = roles[i];
        n.rel = rels[i];

        double vel = f.ghost ? 0.45 : (sib % 4 == 0 ? style.vBeat : sib % 2 == 0 ? style.vEighth : style.vSixteenth);
        if (roles[i] == RApproach || roles[i] == RPassing) vel *= 0.94;
        vel = vel * (0.6 + 0.4 * s.velocity) + (vrng.next() - 0.5) * 0.08 * s.velocity;
        n.velocity = (float) std::clamp (vel, 0.1, 1.0);

        if (lastPitch >= 0 && n.pitch != lastPitch && ! f.ghost && f.absStep - prevEndStep <= 2.5
            && srng.next() < std::min (1.0, s.slide * style.slide * 1.6))
        {
            n.slide = true;
            if (! pat.notes.empty())
            {
                auto& prev = pat.notes.back();
                prev.length = std::max (prev.length, n.start - prev.start + stepBeats * 0.25);
            }
        }

        // Rolls: split a note into a quick double hit
        if (! f.ghost && s.rolls > 0.001f && n.length >= stepBeats * 0.9 && rrng.next() < s.rolls * 0.45)
        {
            const bool thirtySecond = n.length < stepBeats * 1.9 || rrng.next() < 0.5;
            const double half = thirtySecond ? stepBeats * 0.5 : stepBeats;
            Note a = n, b = n;
            a.length = half * 0.85;
            b.start = n.start + half;
            b.length = std::max (half * 0.85, n.length - half);
            b.velocity = n.velocity * 0.82f;
            b.slide = false;
            pat.notes.push_back (a);
            pat.notes.push_back (b);
        }
        else
            pat.notes.push_back (n);

        lastPitch = n.pitch;
        prevEndStep = f.absStep + lengthSteps;
    }

    // Never run past the loop end, never overlap the next note of the same pitch
    for (size_t i = 0; i < pat.notes.size(); ++i)
    {
        auto& n = pat.notes[i];
        n.length = std::max (0.02, std::min (n.length, loopBeats - n.start));
        if (i + 1 < pat.notes.size() && ! pat.notes[i + 1].slide)
            n.length = std::max (0.02, std::min (n.length, pat.notes[i + 1].start - n.start - 0.005));
    }
    return pat;
}

int engineSelfCheck()
{
    int bad = 0;
    for (auto& st : styles())
        for (auto t : st.templates)
        {
            if (! t.empty() && t[0] == '!') t = t.substr (1);
            if (t.size() != 16 || t.find_first_not_of (".-xrfotsnap") != std::string::npos) ++bad;
        }
    return bad;
}

//==============================================================================
const std::vector<std::string>& styleNames()
{
    static const std::vector<std::string> v = { "Tech House", "Latin Tech House", "Minimal Deep Tech",
                                                "Minimal Bass", "Funk / Disco House", "UK Garage",
                                                "Amapiano", "Afro House", "Miami Bass", "Progressive House" };
    return v;
}

std::pair<int, int> styleTempoRange (int style)
{
    static const std::pair<int, int> r[] = { { 124, 132 }, { 125, 129 }, { 124, 132 }, { 124, 130 }, { 118, 128 },
                                             { 130, 138 }, { 110, 115 }, { 120, 125 }, { 120, 135 }, { 121, 127 } };
    return r[std::clamp (style, 0, 9)];
}

const std::vector<std::string>& styleTempos()
{
    static const std::vector<std::string> v = []
    {
        std::vector<std::string> out;
        for (int i = 0; i < 10; ++i)
        {
            auto r = styleTempoRange (i);
            out.push_back (std::to_string (r.first) + "-" + std::to_string (r.second) + " BPM");
        }
        return out;
    }();
    return v;
}

float styleSwing (int style)      { return styles()[(size_t) std::clamp (style, 0, 9)].swing; }
float styleComplexity (int style) { return styles()[(size_t) std::clamp (style, 0, 9)].complexity; }

const std::vector<std::string>& styleSounds()
{
    static const std::vector<std::string> v = { "Saw + Sub", "Saw + Sub", "Sine + Click", "Square", "Saw",
                                                "Saw + Sub", "Log Drum", "Saw + Sub", "808", "Saw" };
    return v;
}

const std::vector<std::string>& scaleNames()
{
    static const std::vector<std::string> v = { "Minor", "Dorian", "Phrygian", "Major", "Mixolydian",
                                                "Harmonic minor", "Minor pentatonic", "Major pentatonic" };
    return v;
}

const std::vector<int>& scaleIntervals (int scale) { return scales()[(size_t) std::clamp (scale, 0, (int) scales().size() - 1)]; }

const std::vector<std::string>& keyNames()
{
    static const std::vector<std::string> v = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return v;
}

const std::vector<std::string>& kickModeNames()
{
    static const std::vector<std::string> v = { "Style default", "Four on the floor", "2-step (garage)", "No kick", "Electro (808)" };
    return v;
}
}
