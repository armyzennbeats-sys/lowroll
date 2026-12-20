#pragma once
#include <cmath>
#include <algorithm>

// A small monophonic bass synth: saw / square / saw+sub oscillator, resonant
// lowpass with its own envelope, amp envelope, glide and drive.
class BassSynth
{
public:
    struct Params
    {
        int   wave      = 0;      // 0 saw, 1 square, 2 saw + sub, 3 sine + click, 4 808, 5 log drum
        float cutoff    = 400.f;  // Hz
        float resonance = 0.3f;   // 0..1
        float envAmount = 0.5f;   // 0..1, up to +6 octaves
        float decay     = 0.25f;  // seconds
        float sustain   = 0.6f;   // 0..1
        float glideMs   = 60.f;
        float drive     = 0.2f;   // 0..1
        float gain      = 0.7f;   // linear
    };

    void prepare (double newSampleRate)
    {
        sr = newSampleRate;
        reset();
    }

    void reset()
    {
        phase = subPhase = 0.0;
        ic1 = ic2 = 0.0;
        ampEnv = filtEnv = pitchEnv = 0.0;
        stage = Stage::idle;
        currentNote = -1;
    }

    void noteOn (int note, float velocity, bool glide)
    {
        const double target = std::log2 (440.0 * std::pow (2.0, (note - 69) / 12.0));
        const bool legato = glide && stage != Stage::idle && stage != Stage::release && currentNote >= 0;
        targetLogFreq = target;
        if (! legato)
        {
            logFreq = target;
            filtEnv = 1.0;
            pitchEnv = 1.0;
            stage = Stage::attack;
            vel = velocity;
        }
        gliding = legato;
        currentNote = note;
    }

    void noteOff (int note)
    {
        if (note == currentNote && stage != Stage::idle)
            stage = Stage::release;
    }

    void allNotesOff()
    {
        if (stage != Stage::idle) stage = Stage::release;
        currentNote = -1;
    }

    bool isActive() const { return stage != Stage::idle; }

    void render (float* left, float* right, int numSamples, const Params& p)
    {
        if (stage == Stage::idle) return;

        const double attackInc   = 1.0 / (0.002 * sr);
        const double decayCoef   = std::exp (-1.0 / (std::max (0.01f, p.decay) * 0.35 * sr));
        const double releaseCoef = std::exp (-1.0 / (0.012 * sr));
        const double filtCoef    = decayCoef;
        const double glideCoef   = std::exp (-1.0 / (std::max (1.0f, p.glideMs) * 0.001 * 0.4 * sr));
        const double k = 2.0 - 1.96 * std::clamp ((double) p.resonance, 0.0, 1.0);
        const double driveAmt = 1.0 + p.drive * 8.0;
        const double driveNorm = 1.0 / std::tanh (driveAmt * 0.5);
        const double sustain = std::clamp ((double) p.sustain, 0.0, 1.0);
        const bool is808 = p.wave == 4, isLog = p.wave == 5;
        // 808: boom drops about an octave over ~35 ms. Log drum: short woody snap down ~5 semitones.
        const double pitchDrop = is808 ? 1.0 : isLog ? 0.42 : 0.0;
        const double pitchCoef = std::exp (-1.0 / ((is808 ? 0.035 : 0.012) * sr));

        for (int i = 0; i < numSamples; ++i)
        {
            // envelopes
            switch (stage)
            {
                case Stage::attack:
                    ampEnv += attackInc;
                    if (ampEnv >= 1.0) { ampEnv = 1.0; stage = Stage::decay; }
                    break;
                case Stage::decay:
                    ampEnv = sustain + (ampEnv - sustain) * decayCoef;
                    break;
                case Stage::release:
                    ampEnv *= releaseCoef;
                    if (ampEnv < 1.0e-4) { ampEnv = 0.0; stage = Stage::idle; }
                    break;
                case Stage::idle:
                    break;
            }
            filtEnv *= filtCoef;
            pitchEnv *= pitchCoef;

            if (gliding)
                logFreq = targetLogFreq + (logFreq - targetLogFreq) * glideCoef;
            else
                logFreq = targetLogFreq;

            const double freq = std::pow (2.0, logFreq + pitchDrop * pitchEnv);
            const double dt = std::min (0.45, freq / sr);

            // oscillator
            double osc = 0.0;
            switch (p.wave)
            {
                case 1: // square
                {
                    osc = phase < 0.5 ? 1.0 : -1.0;
                    osc += polyBlep (phase, dt);
                    osc -= polyBlep (std::fmod (phase + 0.5, 1.0), dt);
                    osc *= 0.8;
                    break;
                }
                case 2: // saw + sub
                {
                    osc = (2.0 * phase - 1.0) - polyBlep (phase, dt);
                    osc = osc * 0.6 + std::sin (subPhase * 2.0 * pi) * 0.7;
                    break;
                }
                case 3: // sine + click
                {
                    osc = std::sin (phase * 2.0 * pi) + filtEnv * filtEnv * 0.6 * ((2.0 * phase - 1.0) - polyBlep (phase, dt));
                    break;
                }
                case 4: // 808: sine with a little second harmonic for audibility on small speakers
                {
                    const double ph = phase * 2.0 * pi;
                    osc = std::sin (ph) + 0.12 * std::sin (2.0 * ph);
                    break;
                }
                case 5: // log drum: FM, modulator at 2x with a fast index envelope for the woody attack
                {
                    const double ph = phase * 2.0 * pi;
                    const double index = 0.35 + 2.6 * filtEnv * filtEnv;
                    osc = std::sin (ph + index * std::sin (2.0 * ph)) * 0.9;
                    break;
                }
                default: // saw
                    osc = (2.0 * phase - 1.0) - polyBlep (phase, dt);
                    break;
            }
            phase += dt;
            if (phase >= 1.0) phase -= 1.0;
            subPhase += dt * 0.5;
            if (subPhase >= 1.0) subPhase -= 1.0;

            // filter (TPT state variable lowpass)
            double fc = p.cutoff * std::pow (2.0, filtEnv * p.envAmount * 6.0) * (0.75 + 0.25 * vel);
            if (is808 || isLog) fc = std::max (fc, 2500.0);
            fc = std::clamp (fc, 20.0, sr * 0.45);
            const double g = std::tan (pi * fc / sr);
            const double a1 = 1.0 / (1.0 + g * (g + k));
            const double a2 = g * a1;
            const double a3 = g * a2;
            const double v3 = osc - ic2;
            const double v1 = a1 * ic1 + a2 * v3;
            const double v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0 * v1 - ic1;
            ic2 = 2.0 * v2 - ic2;

            double out = v2 * ampEnv * (0.4 + 0.6 * vel);
            out = std::tanh (out * driveAmt * 0.5) * driveNorm;
            const float s = (float) (out * p.gain * 0.5);
            left[i]  += s;
            right[i] += s;
        }
    }

private:
    enum class Stage { idle, attack, decay, release };

    static double polyBlep (double t, double dt)
    {
        if (t < dt)       { t /= dt; return t + t - t * t - 1.0; }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
        return 0.0;
    }

    static constexpr double pi = 3.14159265358979323846;

    double sr = 44100.0;
    double phase = 0.0, subPhase = 0.0;
    double ic1 = 0.0, ic2 = 0.0;
    double ampEnv = 0.0, filtEnv = 0.0, pitchEnv = 0.0;
    double logFreq = 7.0, targetLogFreq = 7.0;
    float vel = 0.8f;
    bool gliding = false;
    int currentNote = -1;
    Stage stage = Stage::idle;
};
