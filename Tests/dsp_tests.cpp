// Tests del motor DSP de AutoVoxEx (sin JUCE).
#include "DSP/PitchCorrector.h"

#include <cstdio>
#include <cstdlib>

using namespace avx;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FALLO: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

// Frecuencia dominante por autocorrelacion (busca el mejor retardo alrededor de f0 esperada)
static double measureHz (const std::vector<float>& x, double sr, double lo, double hi)
{
    const int n = (int) x.size();
    const int minLag = (int) (sr / hi), maxLag = (int) (sr / lo);
    double best = -1.0; int bestLag = minLag;
    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        double s = 0.0, e1 = 0.0, e2 = 0.0;
        for (int i = 0; i + lag < n; ++i) { s += (double) x[(size_t) i] * x[(size_t) (i + lag)]; e1 += (double) x[(size_t) i] * x[(size_t) i]; e2 += (double) x[(size_t) (i + lag)] * x[(size_t) (i + lag)]; }
        const double c = s / std::sqrt (e1 * e2 + 1e-12);
        if (c > best) { best = c; bestLag = lag; }
    }
    // refinado parabolico
    auto corrAt = [&] (int lag) { double s = 0, e1 = 0, e2 = 0; for (int i = 0; i + lag < n; ++i) { s += (double) x[(size_t) i] * x[(size_t) (i + lag)]; e1 += (double) x[(size_t) i] * x[(size_t) i]; e2 += (double) x[(size_t) (i + lag)] * x[(size_t) (i + lag)]; } return s / std::sqrt (e1 * e2 + 1e-12); };
    const double a = corrAt (bestLag - 1), b = corrAt (bestLag), c = corrAt (bestLag + 1);
    const double den = a - 2 * b + c;
    const double off = std::abs (den) > 1e-12 ? 0.5 * (a - c) / den : 0.0;
    return sr / ((double) bestLag + off);
}

static std::vector<float> voiceLike (double hz, double sr, double seconds, double vib = 0.0)
{
    std::vector<float> v ((size_t) (seconds * sr));
    double ph = 0.0;
    for (size_t i = 0; i < v.size(); ++i)
    {
        const double f = hz * (1.0 + vib * std::sin (2 * kPi * 5.5 * (double) i / sr));
        ph += 2 * kPi * f / sr;
        v[i] = (float) (0.35 * std::sin (ph) + 0.15 * std::sin (2 * ph) + 0.07 * std::sin (3 * ph));
    }
    return v;
}

static std::vector<float> run (PitchCorrector& pc, const std::vector<float>& in)
{
    std::vector<float> l = in, r = in;
    for (size_t pos = 0; pos < l.size(); pos += 256)
    {
        const int n = (int) std::min<size_t> (256, l.size() - pos);
        pc.process (l.data() + pos, r.data() + pos, n);
    }
    return l;
}

static double centsOff (double hz, double ref) { return 1200.0 * std::log2 (hz / ref); }

int main()
{
    const double sr = 48000.0;
    const double a3 = 220.0;

    // 1. Voz 30 cents sharp -> debe quedar en la nota exacta (cromatica, retune instantaneo)
    for (double sr2 : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("Test 1: correccion de 30 cents a %.0f Hz\n", sr2);
        PitchCorrector pc;
        pc.prepare (sr2);
        PitchCorrector::Params p; p.scale = 7; p.retuneMs = 0.0f; p.amount = 1.0f;
        pc.setParams (p);

        const double in = a3 * std::pow (2.0, 30.0 / 1200.0);
        auto out = run (pc, voiceLike (in, sr2, 1.5));
        std::vector<float> tail (out.end() - (long) (0.5 * sr2), out.end());
        const double hz = measureHz (tail, sr2, 150.0, 330.0);
        std::printf ("  entrada %.2f Hz -> salida %.2f Hz (%.1f cents de %.0f)\n", in, hz, centsOff (hz, a3), a3);
        CHECK (std::abs (centsOff (hz, a3)) < 6.0, "salida desafinada %.1f cents", centsOff (hz, a3));
    }

    // 2. Escala: C menor, voz en D (2 semitonos sobre C): D esta en la escala -> debe mantenerse
    //    Voz en E (no esta en C menor) -> debe ir a Eb o F
    {
        std::printf ("Test 2: cuantizacion a escala (C menor)\n");
        PitchCorrector pc; pc.prepare (sr);
        PitchCorrector::Params p; p.keyRoot = 0; p.scale = 0; p.retuneMs = 0.0f;
        pc.setParams (p);
        const double e4 = 329.6276;
        auto out = run (pc, voiceLike (e4, sr, 1.5));
        std::vector<float> tail (out.end() - (long) (0.5 * sr), out.end());
        const double hz = measureHz (tail, sr, 200.0, 500.0);
        const double eb = 311.127, f = 349.228;
        const double dEb = std::abs (centsOff (hz, eb)), dF = std::abs (centsOff (hz, f));
        std::printf ("  E4 -> %.2f Hz (Eb %.1f cents, F %.1f cents)\n", hz, centsOff (hz, eb), centsOff (hz, f));
        CHECK (std::min (dEb, dF) < 10.0, "no cae en una nota de la escala");
    }

    // 3. Vibrato: la salida no debe romperse (sin NaN, nivel razonable)
    {
        std::printf ("Test 3: vibrato y estabilidad\n");
        PitchCorrector pc; pc.prepare (sr);
        PitchCorrector::Params p; p.scale = 0; p.retuneMs = 15.0f;
        pc.setParams (p);
        auto out = run (pc, voiceLike (261.63, sr, 2.0, 0.015));
        double peak = 0, sumsq = 0; bool bad = false;
        for (float v : out) { if (! std::isfinite (v)) bad = true; peak = std::max (peak, (double) std::abs (v)); sumsq += (double) v * v; }
        const double rms = std::sqrt (sumsq / (double) out.size());
        std::printf ("  pico %.3f, rms %.3f\n", peak, rms);
        CHECK (! bad, "salida con NaN/inf");
        CHECK (peak < 1.0 && rms > 0.1, "nivel de salida anomalo");
    }

    // 4. Silencio y ruido: sin NaN, sin explosion
    {
        std::printf ("Test 4: silencio y ruido\n");
        PitchCorrector pc; pc.prepare (sr);
        std::vector<float> noise ((size_t) sr);
        std::srand (1);
        for (auto& v : noise) v = 0.2f * ((float) std::rand() / (float) RAND_MAX - 0.5f);
        auto out = run (pc, noise);
        bool bad = false; double peak = 0;
        for (float v : out) { if (! std::isfinite (v)) bad = true; peak = std::max (peak, (double) std::abs (v)); }
        CHECK (! bad && peak < 0.5, "ruido produce salida anomala (pico %.3f)", peak);
        pc.reset();
        std::vector<float> zeros ((size_t) sr, 0.0f);
        auto o2 = run (pc, zeros);
        double m = 0; for (float v : o2) m = std::max (m, (double) std::abs (v));
        CHECK (m < 1e-6, "el silencio no da silencio (%.2g)", m);
    }

    // 5. Latencia declarada = retardo real en la ruta sin correccion (amount = 0)
    {
        std::printf ("Test 5: latencia\n");
        PitchCorrector pc; pc.prepare (sr);
        PitchCorrector::Params p; p.amount = 0.0f; pc.setParams (p);
        std::vector<float> imp ((size_t) sr, 0.0f);
        imp[10000] = 1.0f;
        auto out = run (pc, imp);
        size_t peakAt = 0; float pk = 0;
        for (size_t i = 0; i < out.size(); ++i) if (std::abs (out[i]) > pk) { pk = std::abs (out[i]); peakAt = i; }
        const int measured = (int) peakAt - 10000;
        std::printf ("  declarada %d, medida %d muestras\n", pc.getLatencySamples(), measured);
        CHECK (std::abs (measured - pc.getLatencySamples()) <= 2, "latencia declarada no coincide");
    }

    // 6. Estimacion de tonalidad: escala de La menor
    {
        std::printf ("Test 6: estimacion de tonalidad\n");
        float h[12] = {};
        const int aMinor[] = { 9, 11, 0, 2, 4, 5, 7 };
        const float w[] = { 10, 3, 5, 5, 6, 4, 3 };
        for (int i = 0; i < 7; ++i) h[aMinor[i]] = w[i] * 10.0f;
        int root; bool minor; float conf;
        const bool ok = PitchCorrector::estimateKey (h, root, minor, conf);
        std::printf ("  raiz %d, menor %d, confianza %.2f\n", root, (int) minor, conf);
        CHECK (ok && root == 9 && minor, "tonalidad mal estimada");
    }

    std::printf (failures == 0 ? "\nTODO OK\n" : "\n%d FALLOS\n", failures);
    return failures == 0 ? 0 : 1;
}
