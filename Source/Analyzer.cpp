#include "Analyzer.h"
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <numeric>

namespace lowroll
{
bool isAnalyzableFile (const juce::File& f)
{
    return f.hasFileExtension ("mid;midi;wav;aif;aiff;flac;ogg;mp3;m4a;caf");
}

//==============================================================================
// Chord smoothing: Viterbi over each segment's best guesses, favouring fewer changes and
// changes on bar lines, then merging runs and re-scoring each run on its summed energy.
ChordTrack chordsFromSegments (const std::vector<std::array<float, 12>>& seg, const std::vector<int>& segBass,
                               const std::vector<float>& segEnergy, double segBeats)
{
    ChordTrack out;
    const int n = (int) seg.size();
    if (n == 0) return out;
    float maxE = 0; for (float e : segEnergy) maxE = std::max (maxE, e);

    constexpr int K = 5;
    std::vector<std::array<ChordGuess, K>> cand ((size_t) n);
    std::vector<int> nc ((size_t) n, 0);
    std::vector<bool> silent ((size_t) n, false);
    for (int i = 0; i < n; ++i)
    {
        silent[(size_t) i] = maxE <= 0 || segEnergy[(size_t) i] < maxE * 0.02f;
        if (! silent[(size_t) i]) nc[(size_t) i] = detectChord (seg[(size_t) i].data(), segBass[(size_t) i], cand[(size_t) i].data(), K);
        if (nc[(size_t) i] == 0) { silent[(size_t) i] = true; }
    }
    // Viterbi
    const int barSegs = std::max (1, (int) std::lround (4.0 / segBeats));
    std::vector<std::array<float, K>> score ((size_t) n);
    std::vector<std::array<int, K>> back ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const int ki = std::max (1, nc[(size_t) i]);
        for (int a = 0; a < ki; ++a)
        {
            const float own = nc[(size_t) i] ? cand[(size_t) i][(size_t) a].score : 0.0f;
            if (i == 0 || silent[(size_t) i - 1]) { score[(size_t) i][(size_t) a] = own; back[(size_t) i][(size_t) a] = 0; continue; }
            float best = -1e9f; int bi = 0;
            const int kp = std::max (1, nc[(size_t) i - 1]);
            for (int b = 0; b < kp; ++b)
            {
                float s = score[(size_t) i - 1][(size_t) b] + own;
                const bool same = nc[(size_t) i] && nc[(size_t) i - 1] && cand[(size_t) i][(size_t) a].chord == cand[(size_t) i - 1][(size_t) b].chord;
                if (! same) s -= 0.10f + (i % barSegs != 0 ? 0.06f : 0.0f);
                if (s > best) { best = s; bi = b; }
            }
            score[(size_t) i][(size_t) a] = best; back[(size_t) i][(size_t) a] = bi;
        }
    }
    std::vector<int> pick ((size_t) n, 0);
    {
        int bi = 0; float best = -1e9f;
        for (int a = 0; a < std::max (1, nc[(size_t) n - 1]); ++a)
            if (score[(size_t) n - 1][(size_t) a] > best) { best = score[(size_t) n - 1][(size_t) a]; bi = a; }
        for (int i = n - 1; i >= 0; --i)
        {
            pick[(size_t) i] = bi;
            if (i > 0 && ! silent[(size_t) i - 1]) bi = back[(size_t) i][(size_t) bi];
            else if (i > 0) bi = 0;
        }
    }
    // merge runs
    int i = 0;
    while (i < n)
    {
        Chord c; if (! silent[(size_t) i]) c = cand[(size_t) i][(size_t) pick[(size_t) i]].chord;
        int j = i + 1;
        while (j < n)
        {
            Chord d; if (! silent[(size_t) j]) d = cand[(size_t) j][(size_t) pick[(size_t) j]].chord;
            if (d != c) break;
            ++j;
        }
        ChordSpan span;
        span.start = i * segBeats;
        span.length = (j - i) * segBeats;
        if (c.valid())
        {
            // re-score on the whole run for a steadier answer and real alternatives
            std::array<float, 12> sum {}; std::array<int, 12> bassVotes {};
            for (int k = i; k < j; ++k)
            {
                for (int p = 0; p < 12; ++p) sum[(size_t) p] += seg[(size_t) k][(size_t) p];
                if (segBass[(size_t) k] >= 0) bassVotes[(size_t) segBass[(size_t) k]]++;
            }
            int bass = -1, votes = 0;
            for (int p = 0; p < 12; ++p) if (bassVotes[(size_t) p] > votes) { votes = bassVotes[(size_t) p]; bass = p; }
            ChordGuess g[4];
            const int ng = detectChord (sum.data(), bass, g, 4);
            if (ng > 0)
            {
                g[0].chord.quality = simplifyQuality (g[0].chord, sum.data());
                for (int k = 1; k < ng; ++k) g[k].chord.quality = simplifyQuality (g[k].chord, sum.data());
                span.chord = g[0].chord;
                for (int k = 1; k < ng; ++k) span.alternatives.push_back (g[k].chord);
                const float margin = ng > 1 ? g[0].score - g[1].score : 0.3f;
                span.confidence = std::clamp (0.45f + margin * 3.0f + (g[0].score - 0.6f), 0.05f, 0.99f);
            }
            else span.chord = c;
        }
        else span.confidence = 0.0f;
        // join with the previous span if re-scoring made them equal
        if (! out.empty() && out.back().chord == span.chord)
            out.back().length += span.length;
        else
            out.push_back (span);
        i = j;
    }
    return out;
}

//==============================================================================
Analysis analyzeMidiFile (const juce::File& file)
{
    Analysis a;
    a.sourceName = file.getFileName();
    juce::MidiFile mf;
    juce::FileInputStream in (file);
    if (! in.openedOk() || ! mf.readFrom (in)) { a.error = "Couldn't read that MIDI file."; return a; }
    const int tpq = mf.getTimeFormat();
    if (tpq <= 0) { a.error = "This MIDI file uses SMPTE time; export it with bars and beats."; return a; }

    struct N { double on, off; int pitch; float vel; };
    std::vector<N> notes;
    for (int t = 0; t < mf.getNumTracks(); ++t)
    {
        juce::MidiMessageSequence seq (*mf.getTrack (t));
        seq.updateMatchedPairs();
        for (int e = 0; e < seq.getNumEvents(); ++e)
        {
            auto* ev = seq.getEventPointer (e);
            const auto& m = ev->message;
            if (! m.isNoteOn() || m.getChannel() == 10) continue;
            const double on = m.getTimeStamp() / tpq;
            double off = ev->noteOffObject != nullptr ? ev->noteOffObject->message.getTimeStamp() / tpq : on + 0.25;
            if (off <= on) off = on + 0.25;
            notes.push_back ({ on, off, m.getNoteNumber(), m.getFloatVelocity() });
        }
    }
    if (notes.empty()) { a.error = "No notes in that MIDI file."; return a; }
    double first = 1e9, last = 0;
    for (auto& n : notes) { first = std::min (first, n.on); last = std::max (last, n.off); }
    // start at the bar the music starts in
    const double startBar = std::floor (first / 4.0) * 4.0;
    for (auto& n : notes) { n.on -= startBar; n.off -= startBar; }
    last -= startBar;
    int bars = (int) std::ceil (last / 4.0 - 0.05);
    bars = bars <= 1 ? 1 : bars <= 2 ? 2 : bars <= 4 ? 4 : 8;
    a.bars = bars;
    const double loop = bars * 4.0;

    // melody or chords? average number of notes sounding together
    double sounding = 0, covered = 0;
    for (double t = 0; t < loop; t += 0.125)
    {
        int c = 0; for (auto& n : notes) if (n.on <= t && n.off > t) ++c;
        if (c > 0) { sounding += c; covered += 1; }
    }
    a.melodyOnly = covered > 0 && sounding / covered < 1.4;
    const double segBeats = a.melodyOnly ? 4.0 : 2.0;
    const int nSeg = (int) std::lround (loop / segBeats);

    std::vector<std::array<float, 12>> seg ((size_t) nSeg);
    std::vector<int> segBass ((size_t) nSeg, -1);
    std::vector<float> energy ((size_t) nSeg, 0.0f);
    float total[12] {};
    for (int s = 0; s < nSeg; ++s)
    {
        const double s0 = s * segBeats, s1 = s0 + segBeats;
        std::array<float, 12> lowW {};
        for (double t = s0; t < s1; t += 0.0625)
        {   // lowest sounding note, sampled through the segment
            int lowest = 999;
            for (auto& n : notes) if (n.on <= t && n.off > t) lowest = std::min (lowest, n.pitch);
            if (lowest < 999) lowW[(size_t) (lowest % 12)] += 1.0f;
        }
        for (auto& n : notes)
        {
            const double ov = std::min (n.off, s1) - std::max (n.on, s0);
            if (ov <= 0) continue;
            const float w = (float) ov * (0.5f + 0.5f * n.vel) * (n.pitch < 60 ? 1.2f : 1.0f);
            seg[(size_t) s][(size_t) (n.pitch % 12)] += w;
            energy[(size_t) s] += w;
            total[n.pitch % 12] += w;
        }
        int bi = -1; float bw = 0, sum = 0;
        for (int p = 0; p < 12; ++p) { sum += lowW[(size_t) p]; if (lowW[(size_t) p] > bw) { bw = lowW[(size_t) p]; bi = p; } }
        if (! a.melodyOnly && sum > 0 && bw / sum > 0.45f) segBass[(size_t) s] = bi;
    }
    a.chords = chordsFromSegments (seg, segBass, energy, segBeats);
    a.key = keyFromChords (a.chords, total);
    a.ok = ! a.chords.empty();
    if (! a.ok) a.error = "Couldn't find chords in that file.";
    return a;
}

//==============================================================================
namespace
{
    // Tempo from the onset envelope, snapped to a whole number of bars when the file is a loop
    double estimateTempo (const std::vector<float>& flux, double frameRate, double durationSec, double projectBpm, bool& matchesProject)
    {
        matchesProject = false;
        const int n = (int) flux.size();
        double best = 120, bestScore = -1;
        for (double bpm = 70; bpm <= 180; bpm += 0.25)
        {
            const double lag = frameRate * 60.0 / bpm;
            double sc = 0;
            for (int h = 1; h <= 4; ++h)
            {
                const double L = lag * h;
                const int l0 = (int) L; const double fr = L - l0;
                double acc = 0; int cnt = 0;
                for (int i = 0; i + l0 + 1 < n; ++i) { acc += flux[(size_t) i] * (flux[(size_t) (i + l0)] * (1 - fr) + flux[(size_t) (i + l0 + 1)] * fr); ++cnt; }
                if (cnt > 0) sc += acc / cnt / h;
            }
            const double prior = std::exp (-0.5 * std::pow (std::log2 (bpm / 120.0) / 0.6, 2.0));
            sc *= prior;
            if (sc > bestScore) { bestScore = sc; best = bpm; }
        }
        // whole-bar loop check
        auto barsAt = [durationSec] (double bpm) { return durationSec * bpm / 240.0; };
        if (projectBpm > 20)
        {
            const double b = barsAt (projectBpm);
            const double r = std::round (b);
            if (r >= 1 && std::abs (b - r) / r < 0.006)
                for (double m : { 1.0, 0.5, 2.0 })
                    if (std::abs (best * m - projectBpm) / projectBpm < 0.06) { matchesProject = true; return projectBpm; }
        }
        double snapped = best; double bestErr = 1e9;
        for (int bars : { 1, 2, 4, 8, 16 })
        {
            const double bpm = bars * 240.0 / durationSec;
            for (double m : { 1.0, 0.5, 2.0 })
            {
                double err = std::abs (bpm - best * m) / bpm;
                if (err >= 0.05 || bpm < 60 || bpm > 190) continue;
                err += (m != 1.0 ? 0.01 : 0.0) + (bpm < 85 || bpm > 150 ? 0.01 : 0.0);
                if (err < bestErr) { bestErr = err; snapped = bpm; }
            }
        }
        return snapped;
    }
}

Analysis analyzeAudioBuffer (const juce::AudioBuffer<float>& input, double inRate, double projectBpm, const juce::String& name)
{
    Analysis a;
    a.sourceName = name;
    a.fromAudio = true;
    if (input.getNumSamples() < (int) (inRate * 0.5)) { a.error = "That audio is too short."; return a; }

    // mono, lowpassed and resampled to 11025 Hz
    const double sr = 11025.0;
    const int inN = input.getNumSamples();
    std::vector<float> mono ((size_t) inN, 0.0f);
    for (int ch = 0; ch < input.getNumChannels(); ++ch)
    {
        const float* d = input.getReadPointer (ch);
        for (int i = 0; i < inN; ++i) mono[(size_t) i] += d[i] / (float) input.getNumChannels();
    }
    {
        juce::IIRFilter f1, f2;
        const auto c = juce::IIRCoefficients::makeLowPass (inRate, 4500.0);
        f1.setCoefficients (c); f2.setCoefficients (c);
        f1.processSamples (mono.data(), inN); f2.processSamples (mono.data(), inN);
    }
    const double ratio = inRate / sr;
    const int n = (int) (inN / ratio) - 4;
    std::vector<float> x ((size_t) std::max (0, n));
    {
        juce::LagrangeInterpolator interp;
        interp.process (ratio, mono.data(), x.data(), n);
    }
    const double duration = n / sr;

    // onset envelope (spectral flux) for tempo
    const int fftOrderO = 10, NO = 1 << fftOrderO, hopO = 256;
    juce::dsp::FFT fftO (fftOrderO);
    std::vector<float> win ((size_t) NO), buf ((size_t) NO * 2), prevMag ((size_t) NO / 2 + 1, 0.0f);
    for (int i = 0; i < NO; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * i / (NO - 1));
    std::vector<float> flux;
    for (int pos = 0; pos + NO < n; pos += hopO)
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        for (int i = 0; i < NO; ++i) buf[(size_t) i] = x[(size_t) (pos + i)] * win[(size_t) i];
        fftO.performFrequencyOnlyForwardTransform (buf.data());
        float f = 0;
        for (int k = 1; k <= NO / 2; ++k)
        {
            const float m = std::log1p (100.0f * buf[(size_t) k]);
            f += std::max (0.0f, m - prevMag[(size_t) k]);
            prevMag[(size_t) k] = m;
        }
        flux.push_back (f);
    }
    if (flux.size() < 16) { a.error = "That audio is too short."; return a; }
    const float mean = std::accumulate (flux.begin(), flux.end(), 0.0f) / (float) flux.size();
    for (auto& f : flux) f = std::max (0.0f, f - mean);
    a.bpm = estimateTempo (flux, sr / hopO, duration, projectBpm, a.matchesProject);

    // bars in the loop (analyse up to 8)
    const double beatSec = 60.0 / a.bpm;
    int bars = (int) std::lround (duration / (beatSec * 4));
    bars = std::clamp (bars, 1, 8);
    bars = bars <= 1 ? 1 : bars <= 2 ? 2 : bars <= 5 ? 4 : 8;
    a.bars = bars;

    // chroma: FFT 4096 at 11025 Hz, peak-picked, split into upper and bass bands
    const int fftOrder = 12, N = 1 << fftOrder, hop = 512;
    juce::dsp::FFT fft (fftOrder);
    std::vector<float> w ((size_t) N), b2 ((size_t) N * 2);
    for (int i = 0; i < N; ++i) w[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * i / (N - 1));
    const double segBeats = 2.0;
    const int nSeg = (int) std::lround (bars * 4 / segBeats);
    std::vector<std::array<float, 12>> seg ((size_t) nSeg);
    std::vector<std::array<float, 12>> bass ((size_t) nSeg);
    std::vector<float> energy ((size_t) nSeg, 0.0f);
    float total[12] {};
    std::vector<std::pair<int, float>> peaks;
    peaks.reserve (512);
    std::vector<int> binPc ((size_t) N / 2 + 1, -1);
    std::vector<bool> binBass ((size_t) N / 2 + 1, false);
    for (int k = 1; k <= N / 2; ++k)
    {
        const double f = k * sr / N;
        if (f < 38 || f > 2100) continue;
        const int midi = (int) std::lround (69 + 12 * std::log2 (f / 440.0));
        binPc[(size_t) k] = ((midi % 12) + 12) % 12;
        binBass[(size_t) k] = f < 190;
    }
    // magnitude spectrogram (a time-median to drop drum hits was tried, but it also removes chord
    // stabs, which house is full of, so frames are used as they are)
    const int half = N / 2;
    std::vector<float> hm ((size_t) half);
    for (int pos = 0; pos + N <= n; pos += hop)
    {
        const double centreSec = (pos + N * 0.5) / sr;
        const int s = (int) std::floor (centreSec / beatSec / segBeats);
        if (s < 0 || s >= nSeg) continue;
        std::fill (b2.begin(), b2.end(), 0.0f);
        for (int i = 0; i < N; ++i) b2[(size_t) i] = x[(size_t) (pos + i)] * w[(size_t) i];
        fft.performFrequencyOnlyForwardTransform (b2.data());
        std::copy (b2.begin(), b2.begin() + half, hm.begin());
        // spectral peaks, then take out overtones: the 3rd, 5th and 6th harmonics of a lower note
        // would otherwise read as its fifth and major third (and fake 7ths and 9ths on top)
        peaks.clear();
        for (int k = 2; k < half - 1; ++k)
        {
            if (binPc[(size_t) k] < 0) continue;
            const float m = hm[(size_t) k];
            if (m <= 0 || m <= hm[(size_t) k - 1] || m < hm[(size_t) k + 1]) continue;
            peaks.push_back ({ k, m });
        }
        for (auto& pk : peaks)
        {
            float e = std::sqrt (pk.second);
            for (int h : { 3, 5, 6 })
            {
                const double fk = (double) pk.first / h;
                for (auto& lo : peaks)
                {
                    if (lo.first >= pk.first) break;
                    if (std::abs (lo.first - fk) <= std::max (1.0, fk * 0.012))
                    {
                        const float ratio = std::sqrt (lo.second) / std::max (1e-9f, e);
                        e *= std::clamp (1.0f - 0.9f * std::min (1.0f, ratio * 0.6f), 0.15f, 1.0f);
                        break;
                    }
                }
            }
            const int k = pk.first;
            if (binBass[(size_t) k]) bass[(size_t) s][(size_t) binPc[(size_t) k]] += e;
            else { seg[(size_t) s][(size_t) binPc[(size_t) k]] += e; total[binPc[(size_t) k]] += e; }
            energy[(size_t) s] += e;
        }
    }
    std::vector<int> segBass ((size_t) nSeg, -1);
    for (int s = 0; s < nSeg; ++s)
    {
        float sum = 0, best = 0; int bi = -1;
        for (int p = 0; p < 12; ++p) { sum += bass[(size_t) s][(size_t) p]; if (bass[(size_t) s][(size_t) p] > best) { best = bass[(size_t) s][(size_t) p]; bi = p; } }
        if (sum > 0 && best / sum > 0.3f) segBass[(size_t) s] = bi;
        // the bass also counts toward the harmony, a little
        for (int p = 0; p < 12; ++p) seg[(size_t) s][(size_t) p] += 0.35f * bass[(size_t) s][(size_t) p];
    }
    a.chords = chordsFromSegments (seg, segBass, energy, segBeats);
    a.key = keyFromChords (a.chords, total);
    a.ok = ! a.chords.empty();
    if (! a.ok) a.error = "Couldn't hear any chords in that audio.";
    return a;
}

Analysis analyzeAudioFile (const juce::File& file, double projectBpm)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr)
    {
        Analysis a; a.sourceName = file.getFileName();
        a.error = "LowRoll can't read that audio format. Try WAV, AIFF, FLAC or MP3.";
        return a;
    }
    const auto len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 40.0));
    juce::AudioBuffer<float> buf ((int) std::min (2u, reader->numChannels), len);
    reader->read (&buf, 0, len, 0, true, buf.getNumChannels() > 1);
    return analyzeAudioBuffer (buf, reader->sampleRate, projectBpm, file.getFileName());
}
}
