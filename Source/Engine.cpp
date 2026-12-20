// LowRoll bassline engine.
// Basslines are built from per-style rhythm templates, kept clear of the kick,
// thinned or filled by Density, and given pitches from each style's note rules.
// Every random choice comes from a stream seeded by (Roll, aspect), so the same
// settings always give the same bassline, and moving one knob doesn't reroll the rest.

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
            for (char ch : key)
                h = (h ^ (uint32_t) (unsigned char) ch) * 16777619u;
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

    Rng rngFor (int seed, const std::string& a, const std::string& b = {})
    {
        return Rng (std::to_string (seed) + "|" + a + "|" + b);
    }

    //==========================================================================
    struct Tone { char role; double weight; };

    struct Style
    {
        std::vector<std::string> templates;
        std::vector<int> kick;
        std::vector<Tone> tones;
        double leap, maxLen, ghost, octavePairs, slide, swing;
        int motifBars;
        double kickSpace;
    };

    // Rhythm templates: 16 steps per bar. x = note starts, - = held, . = rest
    const std::vector<Style>& styles()
    {
        static const std::vector<Style> s =
        {
            // Tech House
            { { "..x...x...x...x.", "..xx..x...xx..x.", "..x..xx...x..x.x", "...x..x...x..xx.",
                ".xx...x..xx...x.", "..x.x.x...x.x..x", "..x...xx..x...x.", "..x-..x...x-.xx." },
              { 0, 4, 8, 12 },
              { { 'r', 8 }, { 'o', 3 }, { 's', 3 }, { 'f', 2 }, { 't', 2 }, { '4', 1 } },
              0.35, 2.0, 0.25, 0.15, 0.6, 0.15, 1, 0.9 },
            // Latin Tech House
            { { "..x..x..x.x..x..", "...x..x...xx.x..", "..x..x.x..x..x.x", ".x.x..x..x.x..x.",
                "x..x..x...x..x..", "..x..x....x.xx.." },
              { 0, 4, 8, 12 },
              { { 'r', 9 }, { 'f', 3 }, { 's', 3 }, { 'o', 2 }, { 't', 2 }, { '4', 2 } },
              0.45, 1.5, 0.35, 0.1, 0.5, 0.25, 2, 0.8 },
            // Minimal Deep Tech
            { { "..x-------x--...", "..x----..x--x---", "...x---...x---..", "..x---x---..x---",
                "..x-----..x-x---", "...x----..x--x--" },
              { 0, 4, 8, 12 },
              { { 'r', 12 }, { 's', 3 }, { 'f', 2 }, { 't', 2 }, { '4', 1 }, { 'o', 1 } },
              0.2, 8.0, 0.1, 0.0, 0.8, 0.1, 2, 0.95 },
            // Minimal Bass
            { { "..x.......x.....", "...x......x..x..", "..x....x..x.....", "......x...x..x..",
                "..x...x.......x.", "...x.....x...x.." },
              { 0, 4, 8, 12 },
              { { 'r', 14 }, { 'o', 2 }, { 's', 2 }, { 'f', 1 } },
              0.15, 1.0, 0.15, 0.1, 0.3, 0.2, 1, 1.0 },
            // Funk / Disco House
            { { "x.x.x.x.x.x.x.x.", "x..x.xx.x.xx.x.x", "x.xx..x.x.xx..xx", "..xx.x.x..xx.x.x",
                "x..x..x.x.x..xxx", "x.x..xx.x.x..x.x" },
              { 0, 4, 8, 12 },
              { { 'r', 8 }, { 'o', 6 }, { 'f', 3 }, { 's', 3 }, { 't', 2 }, { '4', 2 } },
              0.6, 1.0, 0.3, 0.7, 0.25, 0.2, 2, 0.2 },
            // UK Garage
            { { "x---..x-..x---x.", "x--x..x---..x-x.", "..x--x....x--x..", "x-----x-..x-x---",
                "x--..x-x..x---..", "..x---x-..x--.x-" },
              { 0, 10 },
              { { 'r', 9 }, { 't', 3 }, { 'f', 3 }, { 's', 3 }, { '4', 2 }, { 'o', 2 } },
              0.45, 6.0, 0.15, 0.05, 0.9, 0.45, 2, 0.7 },
            // Amapiano: log drum syncopated between the beats (classic grid 0,3,7,10,13),
            // walking root / 3rd / 5th, octave jumps, glide between almost every note, heavy swing.
            // Soft four-on-the-floor kick that the log drum talks around rather than avoids.
            { { "x..x...x..x..x..", "...x..x...x..x.x", "x..x..x...xx..x.", "..x..x.x..x...x.",
                "x...x..x..x.x...", "...x...x.xx..x..", "x..x...x.x...x.x", "x..x...x..x..xx." },
              { 0, 4, 8, 12 },
              { { 'r', 9 }, { 't', 4 }, { 'f', 4 }, { 'o', 4 }, { 's', 2 }, { '4', 1 } },
              0.6, 2.0, 0.3, 0.35, 0.95, 0.35, 2, 0.35 },
            // Afro House: four-on-the-floor, syncopated repeating motif with a 3-against-4 pull
            // (dotted-eighth groupings), deep minor feel, glide into phrase starts, swung percussion.
            { { "..x..x..x..x..x.", "x..x..x...x..x..", "..x..x....x..x..", ".x..x..x..x..x..",
                "..x...x..x..x...", "...x..x...x..x.x", "x-.x..x-..x..x..", "..x..x..x...x-.." },
              { 0, 4, 8, 12 },
              { { 'r', 10 }, { 'f', 3 }, { 's', 3 }, { '4', 2 }, { 't', 2 }, { 'o', 2 } },
              0.35, 2.5, 0.25, 0.1, 0.5, 0.3, 2, 0.85 },
            // Miami Bass: the bass IS the 808 kick - long booming notes on a broken electro
            // kick pattern, simple and root-heavy with octave and pitch moves.
            { { "x-----x---x-----", "x-----x---x---x-", "x--x--x---x-----", "x-----x-x-x-----",
                "x-----x---x--x--", "x---------x-x---", "x-----x---x-x-x-", "x--x------x--x--" },
              { 0, 6, 10 },
              { { 'r', 14 }, { 'o', 3 }, { 's', 2 }, { 'f', 2 }, { '4', 1 } },
              0.3, 8.0, 0.05, 0.2, 0.4, 0.1, 1, 0.0 },
            // Progressive House: driving four-on-the-floor, staccato offbeat and rolling 16ths
            // between the kicks, the 3/16 + 3/16 + 2/16 syncopation, mostly one note with octaves.
            { { ".xxx.xxx.xxx.xxx", "..x...x...x...x.", "..xx..xx..xx..xx", "x..x..x.x..x..x.",
                ".xx..xx..xx..xx.", "..x..x.x..x..x.x", ".xxx.xxx.xxx.x.x", "..x.x.x...x.x.x." },
              { 0, 4, 8, 12 },
              { { 'r', 14 }, { 'o', 4 }, { 'f', 2 }, { 's', 1 }, { 't', 1 } },
              0.25, 1.0, 0.05, 0.3, 0.15, 0.0, 2, 0.95 },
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

    constexpr int lowRoot = 31; // MIDI G1: roots sit between G1 and F#2

    //==========================================================================
    struct Ev { int step; int hold; bool ghost; };

    bool contains (const std::vector<int>& v, int x) { return std::find (v.begin(), v.end(), x) != v.end(); }

    char weightedChoice (Rng& rng, const std::vector<Tone>& tones)
    {
        double total = 0;
        for (auto& t : tones) total += t.weight;
        double x = rng.next() * total;
        for (auto& t : tones)
        {
            x -= t.weight;
            if (x <= 0) return t.role;
        }
        return tones.back().role;
    }

    int degreeToSemitone (const std::vector<int>& scale, int degree)
    {
        const int n = (int) scale.size();
        int octave = (int) std::floor ((double) degree / n);
        int idx = degree - octave * n;
        return scale[(size_t) idx] + 12 * octave;
    }

    int roleToDegree (char role, const std::vector<int>& scale)
    {
        const int n = (int) scale.size();
        if (role == 'o') return n;
        if (role == 'r') return 0;
        if (n == 7)
        {
            switch (role) { case 't': return 2; case '4': return 3; case 'f': return 4; case 's': return 6; default: return 0; }
        }
        double target = role == 't' ? 3.5 : role == '4' ? 5.0 : role == 'f' ? 7.0 : 10.0;
        int best = 0;
        for (int d = 1; d < n; ++d)
            if (std::abs (scale[(size_t) d] - target) < std::abs (scale[(size_t) best] - target))
                best = d;
        return best;
    }

    double stepWeight (int step, const std::vector<int>& kick, double kickSpace)
    {
        static const double w[] = { 0.35, 0.45, 1.0, 0.6 };
        double v = w[step % 4];
        if (contains (kick, step))
            v *= (1.0 - 0.95 * kickSpace);
        return v;
    }

    void trimHolds (std::vector<Ev>& events)
    {
        for (size_t i = 0; i + 1 < events.size(); ++i)
            events[i].hold = std::max (1, std::min (events[i].hold, events[i + 1].step - events[i].step));
    }

    void sortEvents (std::vector<Ev>& e)
    {
        std::stable_sort (e.begin(), e.end(), [] (const Ev& a, const Ev& b) { return a.step < b.step; });
    }

    std::vector<Ev> parseTemplate (const std::string& t)
    {
        std::vector<Ev> out;
        for (int i = 0; i < (int) t.size(); ++i)
        {
            if (t[(size_t) i] != 'x') continue;
            int hold = 1;
            for (int j = i + 1; j < (int) t.size() && t[(size_t) j] == '-'; ++j) ++hold;
            out.push_back ({ i, hold, false });
        }
        return out;
    }

    //==========================================================================
    std::vector<Ev> buildBarRhythm (const Style& style, int seed, const std::string& tag,
                                    double density, const std::vector<int>& kick, double kickSpace)
    {
        auto rng = rngFor (seed, "rhythm", tag);
        auto events = parseTemplate (style.templates[(size_t) rng.index ((int) style.templates.size())]);

        // Keep notes off the kick: move them a 16th or two later, or drop them
        std::vector<Ev> kept;
        std::set<int> taken;
        for (auto ev : events)
        {
            const int s = ev.step;
            if (contains (kick, s) && (kickSpace > 0.95 || rng.next() < kickSpace))
            {
                bool moved = false;
                for (int cand : { s + 2, s + 1, s + 3 })
                {
                    if (cand < 16 && ! contains (kick, cand) && taken.count (cand) == 0)
                    {
                        ev.step = cand;
                        moved = true;
                        break;
                    }
                }
                if (! moved) continue;
            }
            if (taken.count (ev.step)) continue;
            taken.insert (ev.step);
            kept.push_back (ev);
        }
        events = kept;
        sortEvents (events);

        // Density: below 0.5 thin out the weakest notes, above 0.5 add notes on good steps
        auto drng = rngFor (seed, "density", tag);
        std::vector<std::pair<double, Ev>> keyed;
        for (auto& e : events)
            keyed.push_back ({ stepWeight (e.step, kick, kickSpace) + drng.next() * 0.5, e });

        if (density < 0.5 && events.size() > 1)
        {
            const double keepFrac = 0.35 + density * 1.3;
            const size_t keepN = (size_t) std::max (1, (int) std::lround ((double) events.size() * keepFrac));
            std::stable_sort (keyed.begin(), keyed.end(), [] (auto& a, auto& b) { return a.first > b.first; });
            events.clear();
            for (size_t i = 0; i < keepN && i < keyed.size(); ++i)
                events.push_back (keyed[i].second);
            sortEvents (events);
        }
        else if (density > 0.5)
        {
            std::set<int> occupied;
            for (auto& e : events)
                for (int k = 0; k < e.hold; ++k) occupied.insert (e.step + k);

            std::vector<std::pair<double, int>> scored;
            for (int s = 0; s < 16; ++s)
                if (! occupied.count (s))
                    scored.push_back ({ stepWeight (s, kick, kickSpace) + drng.next() * 0.6, s });
            std::stable_sort (scored.begin(), scored.end(), [] (auto& a, auto& b) { return a.first > b.first; });

            const int addN = (int) std::lround ((density - 0.5) * 2.0 * std::min (6, (int) scored.size()));
            for (int i = 0; i < addN && i < (int) scored.size(); ++i)
            {
                const int s = scored[(size_t) i].second;
                if (stepWeight (s, kick, kickSpace) < 0.15) continue;
                events.push_back ({ s, 1, false });
            }
            sortEvents (events);
            trimHolds (events);
        }

        // Ghost notes: quiet 16ths right before a main note
        auto grng = rngFor (seed, "ghost", tag);
        std::set<int> starts;
        for (auto& e : events) starts.insert (e.step);
        std::vector<Ev> ghosts;
        for (auto& e : events)
        {
            const int g = e.step - 1;
            if (g >= 0 && ! starts.count (g) && ! contains (kick, g)
                && grng.next() < style.ghost * (0.5 + density))
            {
                int prevEnd = 0;
                for (auto& x : events)
                    if (x.step < g) prevEnd = std::max (prevEnd, x.step + x.hold);
                if (prevEnd <= g)
                {
                    ghosts.push_back ({ g, 1, true });
                    starts.insert (g);
                }
            }
        }
        events.insert (events.end(), ghosts.begin(), ghosts.end());
        sortEvents (events);
        if (events.empty())
            events.push_back ({ 2, 1, false });
        return events;
    }

    std::vector<Ev> addFill (std::vector<Ev> events, int seed, const std::string& tag,
                             const std::vector<int>& kick, double kickSpace)
    {
        auto rng = rngFor (seed, "fill", tag);
        std::vector<Ev> kept;
        for (auto& e : events)
            if (e.step < 12 || rng.next() < 0.5)
                kept.push_back (e);
        events = kept;

        static const std::vector<std::vector<int>> options = { { 13, 15 }, { 12, 14, 15 }, { 14, 15 }, { 13, 14, 15 } };
        const auto& fill = options[(size_t) rng.index ((int) options.size())];
        std::set<int> starts;
        for (auto& e : events) starts.insert (e.step);
        for (int s : fill)
            if (! starts.count (s) && ! (contains (kick, s) && kickSpace > 0.8))
                events.push_back ({ s, 1, false });
        sortEvents (events);
        trimHolds (events);
        return events;
    }

    std::vector<int> assignPitches (const std::vector<Ev>& events, const Style& style,
                                    const std::vector<int>& scale, int seed, const std::string& tag, bool isFill)
    {
        auto rng = rngFor (seed, "pitch", tag);
        const int n = (int) scale.size();
        std::vector<int> degrees;
        int prev = 0;
        for (size_t i = 0; i < events.size(); ++i)
        {
            int d;
            if (i == 0 && rng.next() < 0.85)
            {
                d = 0;
            }
            else if (events[i].ghost)
            {
                d = rng.next() < 0.5 ? prev : 0;
            }
            else
            {
                d = roleToDegree (weightedChoice (rng, style.tones), scale);
                if (std::abs (d - prev) > 4 && rng.next() > style.leap)
                    d = rng.next() < 0.6 ? 0 : prev;
                if (prev == 0)
                {
                    if (rng.next() < style.octavePairs) d = n;
                }
                else if (prev == n)
                {
                    if (rng.next() < style.octavePairs) d = 0;
                }
            }
            degrees.push_back (d);
            prev = d;
        }

        if (isFill && ! degrees.empty())
        {
            const int direction = rng.next() < 0.6 ? 1 : -1;
            int count = 0;
            for (auto& e : events) if (e.step >= 12) ++count;
            const int size = (int) degrees.size();
            const int base = count < size ? degrees[(size_t) (size - count - 1)] : 0;
            int k = 1;
            for (int i = size - count; i < size; ++i)
                degrees[(size_t) i] = base + direction * k++;
        }
        return degrees;
    }
}

//==============================================================================
Pattern generate (const Settings& s)
{
    const auto& style = styles()[(size_t) std::clamp (s.style, 0, (int) styles().size() - 1)];
    const auto& scale = scales()[(size_t) std::clamp (s.scale, 0, (int) scales().size() - 1)];
    const int bars = std::max (1, s.bars);
    const int seed = s.roll;

    std::vector<int> kick;
    switch (s.kickMode)
    {
        case 1:  kick = { 0, 4, 8, 12 }; break;
        case 2:  kick = { 0, 10 }; break;
        case 3:  kick = {}; break;
        case 4:  kick = { 0, 6, 10 }; break;
        default: kick = style.kick; break;
    }
    // The knob sets how much space you want; the style decides how strictly it applies
    // (a style with 0 - Miami Bass - puts the bass on the kick, since its bass IS the 808 kick)
    const double kickSpace = s.kickSpace * std::sqrt (style.kickSpace);

    struct Bar { std::vector<Ev> events; std::string tag; bool fill; };
    std::vector<Bar> phrase;
    const int motifBars = std::min (style.motifBars, bars);
    for (int b = 0; b < bars; ++b)
    {
        std::string tag = "m" + std::to_string (b % motifBars);
        auto events = buildBarRhythm (style, seed, tag, s.density, kick, kickSpace);
        const bool isFill = s.fills && bars >= 2 && (b % 4 == 3 || (bars == 2 && b == 1));
        if (isFill)
        {
            const std::string fillTag = "f" + std::to_string (b / 4);
            events = addFill (events, seed, fillTag, kick, kickSpace);
            tag += fillTag;
        }
        phrase.push_back ({ events, tag, isFill });
    }

    struct Flat { int absStep; int held; bool ghost; int degree; };
    std::vector<Flat> flat;
    for (int b = 0; b < bars; ++b)
    {
        auto& bar = phrase[(size_t) b];
        auto degrees = assignPitches (bar.events, style, scale, seed, bar.tag, bar.fill);
        for (size_t i = 0; i < bar.events.size(); ++i)
            flat.push_back ({ b * 16 + bar.events[i].step, bar.events[i].hold, bar.events[i].ghost, degrees[i] });
    }

    const int rootPitch = lowRoot + (((s.key - lowRoot) % 12) + 12) % 12 + 12 * s.octave;
    constexpr double stepBeats = 0.25;

    Pattern p;
    p.bars = bars;
    p.kickSteps = kick;

    auto srng = rngFor (seed, "slide");
    auto vrng = rngFor (seed, "vel");
    int prevPitch = -1;
    double prevEndStep = -99;

    for (size_t i = 0; i < flat.size(); ++i)
    {
        const auto& f = flat[i];
        const int nextStep = i + 1 < flat.size() ? flat[i + 1].absStep : bars * 16;
        const int gap = nextStep - f.absStep;
        const double baseLen = f.held > 1 ? std::min (f.held, gap) : std::min ((double) gap, style.maxLen);
        double lengthSteps = std::max (0.35, baseLen * (0.25 + 0.75 * s.length));
        if (f.ghost) lengthSteps = std::min (lengthSteps, 0.5);

        int pitch = rootPitch + degreeToSemitone (scale, f.degree);
        while (pitch < 12) pitch += 12;
        while (pitch > 96) pitch -= 12;

        const int stepInBar = f.absStep % 16;
        const double swingOffset = (stepInBar % 2 == 1) ? s.swing * 0.5 * stepBeats : 0.0;

        Note n;
        n.pitch = pitch;
        n.start = f.absStep * stepBeats + swingOffset;
        n.length = lengthSteps * stepBeats;
        n.ghost = f.ghost;

        double vel = f.ghost ? 0.5 : (stepInBar % 4 == 2 ? 0.9 : stepInBar % 4 == 0 ? 0.78 : 0.72);
        vel = vel * (0.6 + 0.4 * s.velocity) + (vrng.next() - 0.5) * 0.06 * s.velocity;
        n.velocity = (float) std::clamp (vel, 0.1, 1.0);

        if (prevPitch >= 0 && pitch != prevPitch && ! f.ghost
            && f.absStep - prevEndStep <= 2.5
            && srng.next() < std::min (1.0, s.slide * style.slide * 1.6))
        {
            n.slide = true;
            if (! p.notes.empty())
            {
                auto& prev = p.notes.back();
                prev.length = std::max (prev.length, n.start - prev.start + stepBeats * 0.25);
            }
        }

        p.notes.push_back (n);
        prevPitch = pitch;
        prevEndStep = f.absStep + lengthSteps;
    }

    // Never run past the loop end
    const double loopLen = bars * 4.0;
    for (auto& n : p.notes)
        n.length = std::max (0.02, std::min (n.length, loopLen - n.start));

    return p;
}

const std::vector<std::string>& styleNames()
{
    static const std::vector<std::string> v = { "Tech House", "Latin Tech House", "Minimal Deep Tech",
                                                "Minimal Bass", "Funk / Disco House", "UK Garage",
                                                "Amapiano", "Afro House", "Miami Bass", "Progressive House" };
    return v;
}

const std::vector<std::string>& styleTempos()
{
    static const std::vector<std::string> v = { "124-128 BPM", "124-127 BPM", "120-125 BPM", "124-128 BPM",
                                                "118-124 BPM", "130-135 BPM", "110-115 BPM", "118-122 BPM",
                                                "128-132 BPM", "122-128 BPM" };
    return v;
}

const std::vector<std::string>& styleSounds()
{
    // Which built-in synth sound suits each style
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

const std::vector<std::string>& keyNames()
{
    static const std::vector<std::string> v = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return v;
}

const std::vector<std::string>& kickModeNames()
{
    static const std::vector<std::string> v = { "Style default", "Four on the floor", "2-step (garage)", "No kick",
                                                "Electro (808)" };
    return v;
}
}
